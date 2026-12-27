#include <cstdio>
#include <string>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "cli/args.h"
#include "cli/pipeline.h"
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
                "  mc <源文件> [--run] [--input 文件] [--out 目录]\n"
                "  --dump-tokens / --dump-ast / --dump-tac    导出 token、AST 文本、四元式\n"
                "  --optimize                                优化 TAC 后导出或执行，默认关闭\n"
                "  --emit-llvm                              导出 program.ll，可用 LLVM 生成本机程序\n"
                "  --ast-dot / --ast-svg                     导出 ast.dot，后者再用 dot 生成 ast.svg\n"
                "  --dump-nfa / --dump-dfa / --dump-min      导出自动机 DOT，可单独使用\n"
                "  --lex 文件                                仅指定自动机规则，默认 specs/mini-c.lex\n\n"
                "只给源文件时默认执行，read 使用标准输入或 --input。指定导出项后需加 --run 才执行。\n"
                "文本默认打印，指定 --out 或同时执行时写入目录。图文件默认写入 out/。\n",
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

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
    _setmode(_fileno(stdout), _O_BINARY);
#else
int main(int argc, char** argv) {
#endif
    if (argc < 2) {
        printUsage();
        return 2;
    }
    const auto args = mc::cli::utf8_args(argc, argv);
    const auto& arg = args[1];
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
    return mc::cli::run(args);
}
