#include "ir/interp.h"

#include <iostream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#include "ir/arithmetic.h"

namespace mc {
namespace {

using Values = std::unordered_map<std::string, int>;

bool isName(const std::string& text) {
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char ch = text[i];
        if (ch == '_' || (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'))
            continue;
        if (i == 0 || ch < '0' || ch > '9')
            return false;
    }
    return !text.empty();
}

int resolve(const std::string& operand, const Values& values) {
    if (operand.empty())
        throw std::runtime_error("缺少操作数");
    if (!isName(operand))
        return arithmetic::parseInt(operand);
    const auto it = values.find(operand);
    if (it == values.end())
        throw std::runtime_error("读取未初始化的变量或临时量 '" + operand + "'");
    return it->second;
}

int evaluate(const Quad& q, const Values& values) {
    const int lhs = resolve(q.a1, values);
    if (q.op == "=")
        return lhs;
    const int rhs = q.op == "neg" ? 0 : resolve(q.a2, values);
    return arithmetic::compute(q.op, lhs, rhs);
}

void execute(const Quad& q, Values& values, std::istream& in, std::ostream& out) {
    if (q.op == "write") {
        if (!q.a2.empty() || !q.res.empty())
            throw std::runtime_error("write 含多余字段");
        if (!(out << std::to_string(resolve(q.a1, values)) << '\n'))
            throw std::runtime_error("write 输出失败");
        return;
    }

    const bool binary = q.op == "+" || q.op == "-" || q.op == "*" || q.op == "/" || q.op == "<" ||
                        q.op == "<=" || q.op == ">" || q.op == ">=" || q.op == "==" || q.op == "!=";
    if (!binary && q.op != "=" && q.op != "neg" && q.op != "read")
        throw std::runtime_error("未知或暂不支持的操作 '" + q.op + "'");
    if (!isName(q.res))
        throw std::runtime_error("无效的目标变量或临时量");
    if ((!binary && !q.a2.empty()) || (q.op == "read" && !q.a1.empty()))
        throw std::runtime_error("四元式含多余操作数");

    if (q.op == "read") {
        std::string token;
        if (!(in >> token))
            throw std::runtime_error("read 输入失败，期望一个整数");
        values[q.res] = arithmetic::parseInt(token);
    } else {
        values[q.res] = evaluate(q, values);
    }
}

bool isConditional(const Quad& q) {
    return q.op == "if" || q.op == "ifFalse";
}

// 与 format(Quad) 一致，兼容只在 res 中填写标号的手写 TAC。
const std::string& labelName(const Quad& q) {
    if (!q.a2.empty() || (!q.a1.empty() && !q.res.empty()))
        throw std::runtime_error("标号含多余字段");
    const auto& name = q.a1.empty() ? q.res : q.a1;
    if (!isName(name))
        throw std::runtime_error("无效的标号 '" + name + "'");
    return name;
}

const std::string& jumpTarget(const Quad& q) {
    if (!q.a2.empty() || (q.op == "goto" && !q.res.empty()))
        throw std::runtime_error("跳转含多余字段");
    if (isConditional(q) && q.a1.empty())
        throw std::runtime_error("缺少跳转条件");
    const auto& target = q.op == "goto" ? q.a1 : q.res;
    if (!isName(target))
        throw std::runtime_error("无效的跳转目标 '" + target + "'");
    return target;
}

}  // namespace

int interpret(const TacProgram& program, std::istream& in, std::ostream& out) {
    const auto& code = program.quads;
    std::size_t pc = 0;
    try {
        // 先收集定义，再解析所有前跳和回跳。标号指向其后一条指令，末尾标号指向出口。
        std::unordered_map<std::string, std::size_t> labels;
        for (pc = 0; pc < code.size(); ++pc) {
            if (code[pc].op != "label")
                continue;
            const auto& name = labelName(code[pc]);
            if (!labels.emplace(name, pc + 1).second)
                throw std::runtime_error("重复定义标号 '" + name + "'");
        }
        std::vector<std::size_t> targets(code.size());
        for (pc = 0; pc < code.size(); ++pc) {
            const Quad& q = code[pc];
            if (q.op != "goto" && !isConditional(q))
                continue;
            const auto& target = jumpTarget(q);
            const auto it = labels.find(target);
            if (it == labels.end())
                throw std::runtime_error("跳转目标未定义 '" + target + "'");
            targets[pc] = it->second;
        }

        Values values;
        pc = 0;
        while (pc < code.size()) {
            const Quad& q = code[pc];
            if (q.op == "goto") {
                pc = targets[pc];
            } else if (isConditional(q)) {
                const bool truth = resolve(q.a1, values) != 0;
                const bool takeJump = q.op == "if" ? truth : !truth;
                pc = takeJump ? targets[pc] : pc + 1;
            } else {
                if (q.op != "label")
                    execute(q, values, in, out);
                ++pc;
            }
        }
    } catch (const std::runtime_error& error) {
        std::cerr << "运行时错误 (TAC #" << pc + 1 << ", " << code[pc].op << "): " << error.what() << '\n';
        return 1;
    }
    return 0;
}

}  // namespace mc
