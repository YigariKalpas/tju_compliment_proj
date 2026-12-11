#include "tinytest.h"

#include <cstdio>
#include <vector>

namespace tt {
namespace {

struct Case {
    const char* name;
    Fn fn;
    bool failed = false;
};

std::vector<Case>& cases() {
    static std::vector<Case> storage;
    return storage;
}

bool& currentFailed() {
    static bool failed = false;
    return failed;
}

}  // namespace

void add(const char* name, Fn fn) {
    cases().push_back(Case{name, fn});
}

void recordFailure(const std::string& what, const char* file, int line) {
    currentFailed() = true;
    std::printf("  FAIL %s:%d  %s\n", file, line, what.c_str());
}

int runAll() {
    std::size_t failedCases = 0;
    for (auto& c : cases()) {
        currentFailed() = false;
        std::printf("[ RUN  ] %s\n", c.name);
        try {
            c.fn();
        } catch (const Failure& f) {
            recordFailure("异常: " + f.what, "<case>", 0);
        } catch (const std::exception& e) {
            recordFailure(std::string("未捕获异常: ") + e.what(), "<case>", 0);
        }
        c.failed = currentFailed();
        if (c.failed) {
            ++failedCases;
            std::printf("[ FAIL ] %s\n", c.name);
        } else {
            std::printf("[  OK  ] %s\n", c.name);
        }
    }
    std::printf("\n===== %zu 个用例, %zu 失败 =====\n", cases().size(), failedCases);
    return failedCases == 0 ? 0 : 1;
}

}  // namespace tt

int main() {
    return tt::runAll();
}
