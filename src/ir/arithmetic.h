#pragma once

#include <string>
#include <string_view>

namespace mc::arithmetic {
// 折叠和执行使用同一套整数范围检查。失败时抛出 runtime_error。
int parseInt(std::string_view text);
int compute(const std::string& op, int left, int right);
}  // namespace mc::arithmetic
