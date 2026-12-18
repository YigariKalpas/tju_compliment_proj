// mc-gen —— 生成器入口（A/B 线产物落地）：specs/ 规则 → gen/ 分析器源码。
// 用法：mc-gen specs/mini-c.lex specs/mini-c.y --out gen
#include <cstdio>
#include <exception>
#include <string>

#include "cli/args.h"
#include "common/diagnostic.h"
#include "lexgen/lexgen.h"
#include "parsegen/parsegen.h"

namespace {

constexpr const char* kVersion = "0.1.0-skeleton";

void printUsage() {
    std::printf("mc-gen %s —— 由规则文件生成分析器源码\n\n"
                "用法:\n"
                "  mc-gen <词法规则> <文法> [--out <目录>]\n"
                "  mc-gen --version | --help\n\n"
                "示例:\n"
                "  mc-gen specs/mini-c.lex specs/mini-c.y --out gen\n\n"
                "约定:\n"
                "  · 生成文件落到 <目录>（默认 gen/）并首行标注 GENERATED - DO NOT EDIT；\n"
                "  · 生成物随仓库提交，但只能由本命令重新生成，禁止手改（README §8.4）。\n",
                kVersion);
}

void printDiags(const mc::DiagnosticSink& diags) {
    for (const mc::Diagnostic& d : diags.all()) {
        std::fprintf(stdout, "%s\n", d.format().c_str());
    }
}

}  // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t** raw) {
#else
int main(int argc, char** raw) {
#endif
    const auto argv = mc::cli::utf8_args(argc, raw);
    if (argc < 2) {
        printUsage();
        return 2;
    }

    const std::string first = argv[1];
    if (first == "--help" || first == "-h") {
        printUsage();
        return 0;
    }
    if (first == "--version" || first == "-v") {
        std::printf("mc-gen %s\n", kVersion);
        return 0;
    }

    std::string lexPath;
    std::string grammarPath;
    std::string outDir = "gen";
    int positional = 0;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--out") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "mc-gen: --out 缺少参数\n");
                return 2;
            }
            outDir = argv[++i];
        } else if (positional == 0) {
            lexPath = arg;
            ++positional;
        } else if (positional == 1) {
            grammarPath = arg;
            ++positional;
        } else {
            std::fprintf(stderr, "mc-gen: 多余参数: %s\n", arg.c_str());
            return 2;
        }
    }
    if (positional < 2) {
        std::fprintf(stderr, "mc-gen: 需要 <词法规则> 与 <文法> 两个参数\n\n");
        printUsage();
        return 2;
    }

    mc::DiagnosticSink diags;
    try {
        const bool ok = mc::lexgen::generate(lexPath, outDir, diags) &&
                        mc::parsegen::generate(grammarPath, outDir, diags);
        printDiags(diags);
        if (!ok || diags.hasErrors()) {
            std::fprintf(stderr, "mc-gen: 生成失败\n");
            return 1;
        }
        std::printf("mc-gen: 生成完成 → %s\n", outDir.c_str());
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "mc-gen: 生成异常 —— %s\n", e.what());
        return 3;
    }
}
