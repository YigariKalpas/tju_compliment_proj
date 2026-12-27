#include "cli/pipeline.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "cli/graphviz.h"
#include "front/parser.h"
#include "front/scanner.h"
#include "front/sema.h"
#include "ir/interp.h"
#include "ir/llvm.h"
#include "ir/optimize.h"
#include "lexgen/automata.h"
#include "viz/ast_dot.h"

namespace mc::cli {
namespace {
namespace fs = std::filesystem;

struct Options {
    fs::path source, input, out;
    fs::path lex = "specs/mini-c.lex";
    bool optimize = false, tokens = false, ast = false, tac = false, execute = false, llvm = false;
    bool dot = false, svg = false, nfa = false, dfa = false, min = false;

    bool graphs() const { return nfa || dfa || min; }
    bool needsParser() const { return execute || ast || dot || svg || tac || llvm; }
};

Options parse_args(const std::vector<std::string>& args) {
    Options o;
    for (std::size_t i = 1; i < args.size(); ++i) {
        const auto& arg = args[i];
        if (arg == "--run")
            o.execute = true;
        else if (arg == "--optimize")
            o.optimize = true;
        else if (arg == "--dump-tokens")
            o.tokens = true;
        else if (arg == "--dump-ast")
            o.ast = true;
        else if (arg == "--dump-tac")
            o.tac = true;
        else if (arg == "--emit-llvm")
            o.llvm = true;
        else if (arg == "--ast-dot")
            o.dot = true;
        else if (arg == "--ast-svg")
            o.svg = true;
        else if (arg == "--dump-nfa")
            o.nfa = true;
        else if (arg == "--dump-dfa")
            o.dfa = true;
        else if (arg == "--dump-min")
            o.min = true;
        else if (arg == "--input" || arg == "--out" || arg == "--lex") {
            if (++i == args.size() || args[i].empty() || args[i][0] == '-')
                throw std::invalid_argument(arg + " 缺少路径");
            auto& path = arg == "--input" ? o.input : (arg == "--out" ? o.out : o.lex);
            path = fs::u8path(args[i]);
        } else if (arg.empty() || arg[0] == '-' || !o.source.empty()) {
            throw std::invalid_argument("未知或多余参数: " + arg);
        } else {
            o.source = fs::u8path(arg);
        }
    }
    if (!o.tokens && !o.needsParser() && !o.graphs())
        o.execute = true;
    if (o.source.empty() && (o.tokens || o.needsParser()))
        throw std::invalid_argument("缺少源文件");
    if (o.optimize && !o.execute && !o.tac && !o.llvm)
        throw std::invalid_argument("--optimize 需要执行程序或导出 TAC");
    if (!o.execute && !o.input.empty())
        throw std::invalid_argument("--input 需要执行程序，请添加 --run");
    return o;
}

bool failed(DiagnosticSink& sink) {
    for (const auto& d : sink.all())
        std::cerr << d.format() << '\n';
    if (sink.overflowed())
        std::cerr << "mc: 诊断数量超过上限，停止处理\n";
    const bool stop = sink.hasErrors() || sink.overflowed();
    sink.clear();
    return stop;
}

// 输出目录可能与源码目录相同，拒绝覆盖输入文件及其硬链接。
fs::path destination(const Options& o, const char* name) {
    const auto dir = o.out.empty() ? fs::path("out") : o.out;
    fs::create_directories(dir);
    const auto path = dir / name;
    if (fs::exists(path)) {
        for (const auto& input : {o.source, o.input, o.lex}) {
            if (!input.empty() && fs::exists(input) && fs::equivalent(input, path))
                throw std::runtime_error("输出路径与输入冲突: " + path.u8string());
        }
    }
    return path;
}

fs::path save(const Options& o, const char* name, const std::string& text) {
    const auto path = destination(o, name);
    std::ofstream file(path, std::ios::binary);
    file << text;
    file.close();
    if (!file)
        throw std::runtime_error("无法写出: " + path.u8string());
    return path;
}

void dump_text(const Options& o, const char* name, const std::string& text) {
    if (o.execute || !o.out.empty())
        save(o, name, text);
    else if (!(std::cout << text))
        throw std::runtime_error("标准输出写入失败");
}

bool export_automata(const Options& o) {
    DiagnosticSink diags;
    auto graphs = lexgen::build_automata_graphs(o.lex.u8string(), diags);
    if (failed(diags) || !graphs)
        return false;
    if (o.nfa)
        save(o, "nfa.dot", graphs->nfaDot);
    if (o.dfa)
        save(o, "dfa.dot", graphs->dfaDot);
    if (o.min)
        save(o, "min.dot", graphs->minDot);
    std::cerr << "NFA=" << graphs->nfaStates << " DFA=" << graphs->dfaStates << " MIN=" << graphs->minStates
              << '\n';
    return true;
}

bool dump_tokens(const Options& o, const std::string& source) {
    // parse 自行扫描源码。仅在请求 token 文本时额外扫描一次，成功时由 parse 统一报告警告。
    DiagnosticSink diags;
    auto scanner = make_scanner(source, diags);
    std::string text;
    for (;;) {
        const auto token = scanner->next();
        text += format(token) + "\n";
        if (token.kind == TokenKind::Eof || token.kind == TokenKind::Error || diags.overflowed())
            break;
    }
    dump_text(o, "tokens.txt", text);
    if (o.needsParser() && !diags.hasErrors() && !diags.overflowed())
        return true;
    return !failed(diags);
}

int compile(const Options& o) {
    if (o.graphs() && !export_automata(o))
        return 1;
    if (!o.tokens && !o.needsParser())
        return 0;

    std::ifstream file(o.source, std::ios::binary);
    if (!file || !fs::is_regular_file(o.source))
        throw std::runtime_error("无法读取源文件: " + o.source.u8string());
    std::string source{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    if (source.compare(0, 3, "\xEF\xBB\xBF") == 0)
        source.erase(0, 3);
    if (o.tokens && !dump_tokens(o, source))
        return 1;
    if (!o.needsParser())
        return 0;

    DiagnosticSink diags;
    AstArena arena;
    const auto result = parse(source, diags, arena);
    if (failed(diags) || !result.ok || !result.root)
        return 1;
    if (o.ast)
        dump_text(o, "ast.txt", dump(*result.root));
    if (o.dot || o.svg) {
        const auto dot = save(o, "ast.dot", viz::to_dot(viz::ast_graph(*result.root)));
        if (o.svg && !render_svg(dot, destination(o, "ast.svg")))
            throw std::runtime_error("Graphviz dot 生成 SVG 失败，请检查 PATH 和输出目录。已保留 " +
                                     dot.u8string());
    }
    if (!o.tac && !o.execute && !o.llvm)
        return 0;

    check(*result.root, diags);
    if (failed(diags))
        return 1;
    auto tac = lower(*result.root, diags);
    if (failed(diags))
        return 1;
    if (o.optimize) {
        if (o.tac && (o.execute || !o.out.empty()))
            save(o, "tac.original.txt", format(tac));
        tac = optimize(std::move(tac));
    }
    if (o.tac)
        dump_text(o, "tac.txt", format(tac));
    if (o.llvm)
        dump_text(o, "program.ll", emit_llvm(tac));
    if (!o.execute)
        return 0;

    std::ifstream input;
    if (!o.input.empty()) {
        input.open(o.input);
        if (!input || !fs::is_regular_file(o.input))
            throw std::runtime_error("无法读取输入文件: " + o.input.u8string());
    }
    return interpret(tac, o.input.empty() ? std::cin : input, std::cout);
}
}  // namespace

int run(const std::vector<std::string>& args) {
    try {
        return compile(parse_args(args));
    } catch (const std::invalid_argument& e) {
        std::cerr << "mc: " << e.what() << "，用 --help 查看用法\n";
        return 2;
    } catch (const std::exception& e) {
        std::cerr << "mc: " << e.what() << '\n';
        return 1;
    }
}

}  // namespace mc::cli
