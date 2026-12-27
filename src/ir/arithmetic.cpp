#include "ir/arithmetic.h"

#include <charconv>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace mc::arithmetic {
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

static int checkedInt(std::int64_t value) {
    // 两个 int 的乘积也必须能由中间类型表示。
    static_assert(std::numeric_limits<int>::digits <= 31);
    if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max())
        throw std::runtime_error("整数运算溢出");
    return static_cast<int>(value);
}

int compute(const std::string& op, int left, int right) {
    // 提升到宽类型后再计算，包括 -INT_MIN 和 INT_MIN / -1。
    const std::int64_t lhs = left, rhs = right;
    if (op == "neg")
        return checkedInt(-lhs);
    if (op == "+")
        return checkedInt(lhs + rhs);
    if (op == "-")
        return checkedInt(lhs - rhs);
    if (op == "*")
        return checkedInt(lhs * rhs);
    if (op == "/") {
        if (rhs == 0)
            throw std::runtime_error("除零");
        return checkedInt(lhs / rhs);
    }
    if (op == "<")
        return lhs < rhs;
    if (op == "<=")
        return lhs <= rhs;
    if (op == ">")
        return lhs > rhs;
    if (op == ">=")
        return lhs >= rhs;
    if (op == "==")
        return lhs == rhs;
    if (op == "!=")
        return lhs != rhs;
    throw std::runtime_error("未知的二元操作");
}

}  // namespace mc::arithmetic
