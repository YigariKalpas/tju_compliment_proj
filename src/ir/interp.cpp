#include "ir/interp.h"

#include <charconv>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>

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

int parseInt(std::string_view text) {
    // from_chars 不接受前导 '+'。单独处理它，同时拒绝 "+-1" 之类的双符号。
    if (text.size() > 1 && text.front() == '+' && text[1] >= '0' && text[1] <= '9')
        text.remove_prefix(1);
    int value = 0;
    const char* end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec == std::errc::result_out_of_range)
        throw std::runtime_error("整数超出 int 范围");
    if (result.ec != std::errc{} || result.ptr != end)
        throw std::runtime_error("无效的十进制整数");
    return value;
}

int resolve(const std::string& operand, const Values& values) {
    if (operand.empty())
        throw std::runtime_error("缺少操作数");
    if (!isName(operand))
        return parseInt(operand);
    const auto it = values.find(operand);
    if (it == values.end())
        throw std::runtime_error("读取未初始化的变量或临时量 '" + operand + "'");
    return it->second;
}

int checkedInt(std::int64_t value) {
    // 两个 int 的乘积也必须能由中间类型表示。
    static_assert(std::numeric_limits<int>::digits <= 31);
    if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max())
        throw std::runtime_error("整数运算溢出");
    return static_cast<int>(value);
}

int evaluate(const Quad& q, const Values& values) {
    // 在运算前提升，连 -INT_MIN 和 INT_MIN / -1 也在宽类型中计算。
    const std::int64_t lhs = resolve(q.a1, values);
    if (q.op == "=")
        return static_cast<int>(lhs);
    if (q.op == "neg")
        return checkedInt(-lhs);

    const std::int64_t rhs = resolve(q.a2, values);
    if (q.op == "+")
        return checkedInt(lhs + rhs);
    if (q.op == "-")
        return checkedInt(lhs - rhs);
    if (q.op == "*")
        return checkedInt(lhs * rhs);
    if (q.op == "/") {
        if (rhs == 0)
            throw std::runtime_error("除零");
        return checkedInt(lhs / rhs);
    }
    throw std::runtime_error("未知的算术操作");
}

void execute(const Quad& q, Values& values, std::istream& in, std::ostream& out) {
    if (q.op == "write") {
        if (!q.a2.empty() || !q.res.empty())
            throw std::runtime_error("write 含多余字段");
        if (!(out << std::to_string(resolve(q.a1, values)) << '\n'))
            throw std::runtime_error("write 输出失败");
        return;
    }

    const bool binary = q.op == "+" || q.op == "-" || q.op == "*" || q.op == "/";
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
        values[q.res] = parseInt(token);
    } else {
        values[q.res] = evaluate(q, values);
    }
}

}  // namespace

int interpret(const TacProgram& program, std::istream& in, std::ostream& out) {
    Values values;
    for (std::size_t i = 0; i < program.quads.size(); ++i) {
        const Quad& q = program.quads[i];
        try {
            execute(q, values, in, out);
        } catch (const std::runtime_error& error) {
            std::cerr << "运行时错误 (TAC #" << i + 1 << ", " << q.op << "): " << error.what() << '\n';
            return 1;
        }
    }
    return 0;
}

}  // namespace mc
