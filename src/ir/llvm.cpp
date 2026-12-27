#include "ir/llvm.h"

#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "ir/arithmetic.h"

namespace mc {
namespace {
bool is_name(const std::string& text) {
    if (text.empty())
        return false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))
            continue;
        if (i == 0 || c < '0' || c > '9')
            return false;
    }
    return true;
}

class Emitter {
    const TacProgram& program_;
    std::map<std::string, std::size_t> slots_, labels_;
    std::vector<std::string> strings_;
    std::ostringstream body_;
    std::size_t next_ = 0;

    std::string reg() { return "%r" + std::to_string(next_++); }
    void line(const std::string& text) { body_ << "  " << text << '\n'; }
    std::string string(const std::string& text) {
        const auto index = strings_.size();
        strings_.push_back(text);
        return "@.str" + std::to_string(index);
    }
    static std::string slot(std::size_t id) { return "%slot" + std::to_string(id); }
    static std::string flag(std::size_t id) { return "%init" + std::to_string(id); }
    void collect(const std::string& text) {
        if (is_name(text) && !slots_.count(text))
            slots_.emplace(text, slots_.size());
    }
    std::string operand(const std::string& text) {
        if (!is_name(text)) {
            try {
                return std::to_string(arithmetic::parseInt(text));
            } catch (const std::runtime_error&) {
                // 与解释器一样，仅在实际执行到该操作数时报告越界。
                auto value = reg();
                line(value + " = call i32 @mc_parse_literal(ptr " + string(text) + ")");
                return value;
            }
        }
        const auto id = slots_.at(text);
        auto initialized = reg();
        line(initialized + " = load i8, ptr " + flag(id));
        auto wide = reg();
        line(wide + " = zext i8 " + initialized + " to i32");
        line("call void @mc_check_initialized(i32 " + wide + ", ptr " + string(text) + ")");
        auto value = reg();
        line(value + " = load i32, ptr " + slot(id));
        return value;
    }
    void store(const std::string& name, const std::string& value) {
        if (!is_name(name))
            throw std::runtime_error("LLVM: 无效目标 " + name);
        const auto id = slots_.at(name);
        line("store i32 " + value + ", ptr " + slot(id));
        line("store i8 1, ptr " + flag(id));
    }
    std::string arithmetic(const Quad& q, const std::string& left) {
        if (q.op == "=")
            return left;
        if (q.op == "/") {
            const auto right = operand(q.a2);
            auto result = reg();
            line(result + " = call i32 @mc_divide(i32 " + left + ", i32 " + right + ")");
            return result;
        }
        if (q.op == "+" || q.op == "-" || q.op == "*" || q.op == "neg") {
            auto a = reg();
            line(a + " = sext i32 " + left + " to i64");
            std::string b = "0";
            if (q.op != "neg") {
                const auto right = operand(q.a2);
                b = reg();
                line(b + " = sext i32 " + right + " to i64");
            }
            const auto op = q.op == "+" ? "add" : q.op == "*" ? "mul" : "sub";
            auto value = reg();
            line(value + " = " + op + " i64 " + (q.op == "neg" ? "0, " + a : a + ", " + b));
            auto lower = reg(), upper = reg(), overflow = reg(), bit = reg();
            line(lower + " = icmp slt i64 " + value + ", -2147483648");
            line(upper + " = icmp sgt i64 " + value + ", 2147483647");
            line(overflow + " = or i1 " + lower + ", " + upper);
            line(bit + " = zext i1 " + overflow + " to i32");
            line("call void @mc_check_overflow(i32 " + bit + ")");
            auto result = reg();
            line(result + " = trunc i64 " + value + " to i32");
            return result;
        }
        static const std::map<std::string, std::string> comparisons = {
            {"<", "slt"}, {"<=", "sle"}, {">", "sgt"}, {">=", "sge"}, {"==", "eq"}, {"!=", "ne"}};
        const auto it = comparisons.find(q.op);
        if (it == comparisons.end())
            throw std::runtime_error("LLVM: 未知操作 " + q.op);
        const auto right = operand(q.a2);
        auto bit = reg(), result = reg();
        line(bit + " = icmp " + it->second + " i32 " + left + ", " + right);
        line(result + " = zext i1 " + bit + " to i32");
        return result;
    }
    std::string target(const Quad& q) const {
        const auto& name = q.op == "goto" ? q.a1 : q.res;
        const auto it = labels_.find(name);
        if (it == labels_.end())
            throw std::runtime_error("LLVM: 未定义标号 " + name);
        return "%q" + std::to_string(it->second);
    }

public:
    explicit Emitter(const TacProgram& program) : program_(program) {}
    std::string run() {
        const auto& code = program_.quads;
        for (std::size_t i = 0; i < code.size(); ++i) {
            const auto& q = code[i];
            if (q.op == "label") {
                const auto& name = q.a1.empty() ? q.res : q.a1;
                if (!labels_.emplace(name, i).second)
                    throw std::runtime_error("LLVM: 重复标号");
            } else if (q.op == "goto") {
                continue;
            } else if (q.op == "if" || q.op == "ifFalse" || q.op == "write") {
                collect(q.a1);
            } else {
                collect(q.a1);
                collect(q.a2);
                collect(q.res);
            }
        }
        body_ << "define i32 @main() {\nentry:\n";
        for (const auto& entry : slots_) {
            line(slot(entry.second) + " = alloca i32");
            line(flag(entry.second) + " = alloca i8");
            line("store i32 0, ptr " + slot(entry.second));
            line("store i8 0, ptr " + flag(entry.second));
        }
        line("br label %q0");
        for (std::size_t i = 0; i < code.size(); ++i) {
            const auto& q = code[i];
            body_ << "q" << i << ":\n";
            line("call void @mc_location(i32 " + std::to_string(i + 1) + ", ptr " + string(q.op) + ")");
            const auto following = "%q" + std::to_string(i + 1);
            if (q.op == "goto") {
                line("br label " + target(q));
                continue;
            }
            if (q.op == "if" || q.op == "ifFalse") {
                const auto value = operand(q.a1);
                auto bit = reg();
                line(bit + " = icmp ne i32 " + value + ", 0");
                const auto jump = target(q);
                line("br i1 " + bit + ", label " + (q.op == "if" ? jump : following) + ", label " +
                     (q.op == "if" ? following : jump));
                continue;
            }
            if (q.op == "read") {
                auto value = reg();
                line(value + " = call i32 @mc_read()");
                store(q.res, value);
            } else if (q.op == "write") {
                const auto value = operand(q.a1);
                line("call void @mc_write(i32 " + value + ")");
            } else if (q.op != "label") {
                const auto value = operand(q.a1);
                store(q.res, arithmetic(q, value));
            }
            line("br label " + following);
        }
        body_ << "q" << code.size() << ":\n  ret i32 0\n}\n";
        std::ostringstream out;
        out << "; Generated from mini-C TAC. Short circuit is represented by branches.\n";
        for (std::size_t i = 0; i < strings_.size(); ++i) {
            out << "@.str" << i << " = private unnamed_addr constant [" << strings_[i].size() + 1
                << " x i8] c\"";
            for (unsigned char c : strings_[i])
                out << '\\' << std::hex << std::setw(2) << std::setfill('0') << static_cast<unsigned>(c);
            out << "\\00\"\n" << std::dec;
        }
        out << "declare void @mc_location(i32, ptr)\n"
               "declare void @mc_check_initialized(i32, ptr)\n"
               "declare void @mc_check_overflow(i32)\n"
               "declare i32 @mc_divide(i32, i32)\n"
               "declare i32 @mc_parse_literal(ptr)\n"
               "declare i32 @mc_read()\n"
               "declare void @mc_write(i32)\n\n";
        return out.str() + body_.str();
    }
};
}  // namespace
std::string emit_llvm(const TacProgram& program) {
    return Emitter(program).run();
}
}  // namespace mc
