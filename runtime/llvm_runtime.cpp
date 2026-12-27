#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "ir/arithmetic.h"

namespace {
int location = 0;
const char* operation = "?";
[[noreturn]] void fail(const std::string& message) {
    std::cerr << "运行时错误 (TAC #" << location << ", " << operation << "): " << message << '\n';
    std::exit(1);
}
}  // namespace

extern "C" {
void mc_location(int pc, const char* op) {
#ifdef _WIN32
    if (location == 0)
        _setmode(_fileno(stdout), _O_BINARY);
#endif
    location = pc;
    operation = op;
}
void mc_check_initialized(int initialized, const char* name) {
    if (!initialized)
        fail(std::string("读取未初始化的变量或临时量 '") + name + "'");
}
void mc_check_overflow(int overflow) {
    if (overflow)
        fail("整数运算溢出");
}
int mc_divide(int left, int right) {
    try {
        return mc::arithmetic::compute("/", left, right);
    } catch (const std::exception& error) {
        fail(error.what());
    }
}
int mc_parse_literal(const char* text) {
    try {
        return mc::arithmetic::parseInt(text);
    } catch (const std::exception& error) {
        fail(error.what());
    }
}
int mc_read() {
    std::string text;
    if (!(std::cin >> text))
        fail("read 输入失败，期望一个整数");
    try {
        return mc::arithmetic::parseInt(text);
    } catch (const std::exception& error) {
        fail(error.what());
    }
}
void mc_write(int value) {
    if (!(std::cout << std::to_string(value) << '\n'))
        fail("write 输出失败");
}
}
