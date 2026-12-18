// mc-gen —— 生成器入口（A/B 线产物落地）：specs/ 规则 → gen/ 分析器源码。
// 用法：mc-gen specs/mini-c.lex specs/mini-c.y --out gen
#include <chrono>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "cli/args.h"
#include "common/diagnostic.h"
#include "common/token_table.h"
#include "lexgen/lexgen.h"
#include "parsegen/parsegen.h"

namespace {

constexpr const char* kVersion = "0.1.0-skeleton";
constexpr const char* kArtifacts[] = {"lexer.gen.cpp", "parser.gen.cpp", "token_kinds.gen.h",
                                      "token_table.gen.cpp"};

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

void remove_all_quiet(const std::filesystem::path& path) {
    std::error_code error;
    std::filesystem::remove_all(path, error);
}

// 临时目录放在目标目录同级的父目录下，保证与目标文件在同一文件系统，提交可 rename。
bool make_staging_dir(const std::filesystem::path& out, std::filesystem::path& staging,
                      mc::DiagnosticSink& diags) {
    std::error_code error;
    if (!std::filesystem::exists(out, error) || error) {
        diags.error(mc::codes::kGeneratorInput, "输出目录不存在: " + out.u8string(), 0, 0);
        return false;
    }
    if (!std::filesystem::is_directory(out, error) || error) {
        diags.error(mc::codes::kGeneratorInput, "输出路径不是目录: " + out.u8string(), 0, 0);
        return false;
    }
    std::filesystem::path parent = out.parent_path();
    if (parent.empty())
        parent = ".";
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    for (int attempt = 0; attempt < 1000; ++attempt) {
        const std::filesystem::path candidate =
            parent / (".mc-gen-tmp-" + std::to_string(stamp) + "-" + std::to_string(attempt));
        error.clear();
        if (std::filesystem::create_directory(candidate, error)) {
            staging = candidate;
            return true;
        }
        if (error) {
            diags.error(mc::codes::kGeneratorInput, "无法创建临时生成目录: " + candidate.u8string(), 0, 0);
            return false;
        }
    }
    diags.error(mc::codes::kGeneratorInput, "无法创建临时生成目录", 0, 0);
    return false;
}

// 先备份旧产物，再把临时目录中的四份新产物移入目标目录；任何一步失败都恢复旧文件。
bool replace_artifacts(const std::filesystem::path& staging, const std::filesystem::path& out,
                       mc::DiagnosticSink& diags) {
    const std::filesystem::path backup = staging / ".backup";
    std::error_code error;
    if (!std::filesystem::create_directory(backup, error) || error) {
        diags.error(mc::codes::kGeneratorInput, "无法创建生成物备份目录", 0, 0);
        return false;
    }

    std::vector<std::string> backed_up;
    std::vector<std::string> moved_in;
    const auto rollback = [&]() {
        for (const std::string& name : moved_in) {
            std::error_code ignored;
            std::filesystem::remove(out / name, ignored);
        }
        for (auto it = backed_up.rbegin(); it != backed_up.rend(); ++it) {
            std::error_code ignored;
            std::filesystem::rename(backup / *it, out / *it, ignored);
        }
    };

    for (const char* name : kArtifacts) {
        const std::filesystem::path source = staging / name;
        const std::filesystem::path target = out / name;
        error.clear();
        if (!std::filesystem::is_regular_file(source, error) || error) {
            diags.error(mc::codes::kGeneratorInput, "缺少生成产物: " + source.u8string(), 0, 0);
            rollback();
            return false;
        }
        error.clear();
        const bool exists = std::filesystem::exists(target, error);
        if (error) {
            diags.error(mc::codes::kGeneratorInput, "无法检查生成物: " + target.u8string(), 0, 0);
            rollback();
            return false;
        }
        if (!exists)
            continue;
        error.clear();
        if (!std::filesystem::is_regular_file(target, error) || error) {
            diags.error(mc::codes::kGeneratorInput, "生成物目标不是普通文件: " + target.u8string(), 0, 0);
            rollback();
            return false;
        }
        error.clear();
        std::filesystem::rename(target, backup / name, error);
        if (error) {
            diags.error(mc::codes::kGeneratorInput, "无法备份旧生成物: " + target.u8string(), 0, 0);
            rollback();
            return false;
        }
        backed_up.emplace_back(name);
    }

    for (const char* name : kArtifacts) {
        error.clear();
        std::filesystem::rename(staging / name, out / name, error);
        if (error) {
            diags.error(mc::codes::kGeneratorInput, "替换生成物失败: " + (out / name).u8string(), 0, 0);
            rollback();
            return false;
        }
        moved_in.emplace_back(name);
    }

    remove_all_quiet(staging);
    return true;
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
        const std::filesystem::path out = std::filesystem::u8path(outDir);
        std::filesystem::path staging;
        if (!make_staging_dir(out, staging, diags)) {
            printDiags(diags);
            std::fprintf(stderr, "mc-gen: 生成失败\n");
            return 1;
        }

        mc::TokenTable tokens;
        bool ok = mc::lexgen::generate(lexPath, staging.u8string(), tokens, diags);
        if (ok && !diags.hasErrors())
            ok = mc::parsegen::generate(grammarPath, staging.u8string(), tokens, diags);
        if (!ok || diags.hasErrors()) {
            remove_all_quiet(staging);
            printDiags(diags);
            std::fprintf(stderr, "mc-gen: 生成失败\n");
            return 1;
        }
        if (!replace_artifacts(staging, out, diags)) {
            remove_all_quiet(staging);
            printDiags(diags);
            std::fprintf(stderr, "mc-gen: 生成失败\n");
            return 1;
        }
        printDiags(diags);
        std::printf("mc-gen: 生成完成 → %s\n", outDir.c_str());
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "mc-gen: 生成异常 —— %s\n", e.what());
        return 3;
    } catch (...) {
        std::fprintf(stderr, "mc-gen: 生成异常 —— 未知异常\n");
        return 3;
    }
}
