// 极简测试框架（约 80 行）：不依赖外网，保证离线也能 `ctest` 全绿。
// 若将来 CI 允许拉取 GoogleTest，可整体替换为 gtest_main，测试用例体不用改。
//
//   TEST(bitset_add_and_test) { CHECK_EQ(bs.count(), 2u); }
//
#pragma once

#include <cstddef>
#include <sstream>
#include <string>

namespace tt {

struct Failure {
    std::string what;
};

using Fn = void (*)();

void add(const char* name, Fn fn);
void recordFailure(const std::string& what, const char* file, int line);
int runAll();

template <typename A, typename B>
void checkEq(const A& a, const B& b, const char* expr, const char* file, int line) {
    if (!(a == b)) {
        std::ostringstream os;
        os << expr << "  (实际: " << a << " / 期望: " << b << ')';
        recordFailure(os.str(), file, line);
    }
}

namespace detail {
struct Registrar {
    Registrar(const char* name, Fn fn) { add(name, fn); }
};
}  // namespace detail

}  // namespace tt

#define TT_CONCAT_INNER(a, b) a##b
#define TT_CONCAT(a, b) TT_CONCAT_INNER(a, b)

#define TEST(name)                                                                                           \
    static void TT_CONCAT(tt_case_, name)();                                                                 \
    static ::tt::detail::Registrar TT_CONCAT(tt_reg_, name)(#name, TT_CONCAT(tt_case_, name));               \
    static void TT_CONCAT(tt_case_, name)()

#define CHECK(cond)                                                                                          \
    do {                                                                                                     \
        if (!(cond))                                                                                         \
            ::tt::recordFailure("CHECK(" #cond ")", __FILE__, __LINE__);                                     \
    } while (0)

#define CHECK_EQ(a, b) ::tt::checkEq((a), (b), #a " == " #b, __FILE__, __LINE__)

#define CHECK_THROW(expr, ex)                                                                                \
    do {                                                                                                     \
        bool tt_thrown = false;                                                                              \
        try {                                                                                                \
            (void)(expr);                                                                                    \
        } catch (const ex&) {                                                                                \
            tt_thrown = true;                                                                                \
        } catch (...) {                                                                                      \
        }                                                                                                    \
        if (!tt_thrown)                                                                                      \
            ::tt::recordFailure("CHECK_THROW(" #expr ")", __FILE__, __LINE__);                               \
    } while (0)
