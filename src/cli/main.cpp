// mc —— mini-C 编译器生成器驱动（骨架阶段：只提供 --version / --selftest / --help）。
// 后续按设计接入：--dump-tokens / --dump-ast / --dump-nfa / --dump-dfa / --dump-min /
// --dump-lr0 / --dump-table / --dump-tac。
#include <cstdio>
#include <cstring>
#include <string>

#include "common/bitset.h"
#include "common/diagnostic.h"

namespace {

constexpr const char* kName = "mc";
constexpr const char* kVersion = "0.1.0-skeleton";

void printUsage() {
    std::printf("%s %s —— mini-C 编译器生成器\n\n"
                "用法:\n"
                "  %s --version     打印版本与环境信息\n"
                "  %s --selftest    运行内置自检（不读文件、不联网）\n"
                "  %s --help        本帮助\n\n"
                "骨架阶段尚未接入编译流水线；规则文件与文法见 specs/。\n",
                kName, kVersion, kName, kName, kName);
}

// 自检只使用公开接口，且不依赖网络/文件系统 —— CI 与现场演示都能跑。
int runSelfTest() {
    int checks = 0;
    int failed = 0;
    auto expect = [&](bool cond, const char* what) {
        ++checks;
        if (!cond) {
            ++failed;
            std::printf("  FAIL %s\n", what);
        }
    };

    mc::BitSet bs(128);
    bs.add(3);
    bs.add(70);
    expect(bs.count() == 2, "BitSet 计数");
    expect(bs.test(3) && bs.test(70) && !bs.test(4), "BitSet 查询");
    expect(bs.toList().size() == 2, "BitSet 下标列表");
    expect(bs.toHex() == mc::BitSet(bs).toHex(), "BitSet 十六进制稳定");
    expect(!bs.test(10000), "BitSet 越界读返回 false");

    mc::DiagnosticSink sink(2);
    sink.error(mc::codes::kUnexpectedToken, "测试诊断", 1, 2);
    expect(sink.hasErrors(), "诊断计数");
    expect(sink.all().front().format() == std::string("1:2 error E3001: 测试诊断"), "诊断格式");

    std::printf("selftest: %d 项检查, %d 失败\n", checks, failed);
    return failed == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        printUsage();
        return 2;
    }
    const std::string arg = argv[1];
    if (arg == "--version" || arg == "-v") {
        std::printf("%s %s\n", kName, kVersion);
        std::printf("C++ 标准: %ld\n", static_cast<long>(__cplusplus));
        return 0;
    }
    if (arg == "--selftest")
        return runSelfTest();
    if (arg == "--help" || arg == "-h") {
        printUsage();
        return 0;
    }
    std::printf("未知参数: %s\n\n", arg.c_str());
    printUsage();
    return 2;
}
