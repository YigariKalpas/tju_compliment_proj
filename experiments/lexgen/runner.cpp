// 规则变化实验专用扫描驱动（A 线 #6）。
// 与正式 mc/mc-gen 的关系：生成器仍是 mc-gen，扫描器仍是 front/scanner，
// 这里只负责把某个实验规则生成的表链接进可执行文件并打印 token 与诊断。
// 输出格式：`<format(Token)>  [kind=<枚举名>]`，诊断按 Diagnostic::format() 输出。
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "common/diagnostic.h"
#include "front/scanner.h"

namespace {

const char* kind_name(mc::TokenKind kind) {
    switch (kind) {
    case mc::TokenKind::KwInt:
        return "KwInt";
    case mc::TokenKind::KwIf:
        return "KwIf";
    case mc::TokenKind::KwElse:
        return "KwElse";
    case mc::TokenKind::KwWhile:
        return "KwWhile";
    case mc::TokenKind::KwRead:
        return "KwRead";
    case mc::TokenKind::KwWrite:
        return "KwWrite";
    case mc::TokenKind::Ident:
        return "Ident";
    case mc::TokenKind::Number:
        return "Number";
    case mc::TokenKind::Assign:
        return "Assign";
    case mc::TokenKind::Eq:
        return "Eq";
    case mc::TokenKind::Ne:
        return "Ne";
    case mc::TokenKind::Lt:
        return "Lt";
    case mc::TokenKind::Le:
        return "Le";
    case mc::TokenKind::Gt:
        return "Gt";
    case mc::TokenKind::Ge:
        return "Ge";
    case mc::TokenKind::Plus:
        return "Plus";
    case mc::TokenKind::Minus:
        return "Minus";
    case mc::TokenKind::Star:
        return "Star";
    case mc::TokenKind::Slash:
        return "Slash";
    case mc::TokenKind::Land:
        return "Land";
    case mc::TokenKind::Lor:
        return "Lor";
    case mc::TokenKind::Lparen:
        return "Lparen";
    case mc::TokenKind::Rparen:
        return "Rparen";
    case mc::TokenKind::Lbrace:
        return "Lbrace";
    case mc::TokenKind::Rbrace:
        return "Rbrace";
    case mc::TokenKind::Semi:
        return "Semi";
    case mc::TokenKind::Eof:
        return "Eof";
    case mc::TokenKind::Error:
        return "Error";
    }
    return "?";
}

std::string scan_all(const std::string& source) {
    mc::DiagnosticSink diags;
    const auto scanner = mc::make_scanner(source, diags);
    std::string out;
    for (;;) {
        const mc::Token token = scanner->next();
        out += mc::format(token);
        out += "  [kind=";
        out += kind_name(token.kind);
        out += "]\n";
        if (token.kind == mc::TokenKind::Eof)
            break;
    }
    if (!diags.all().empty()) {
        out += "-- diagnostics --\n";
        for (const mc::Diagnostic& diagnostic : diags.all()) {
            out += diagnostic.format();
            out += '\n';
        }
    }
    return out;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2 || argc > 3) {
        std::fprintf(stderr, "usage: %s <input.mc> [output.txt]\n", argv[0]);
        return 2;
    }
    std::ifstream input(std::filesystem::u8path(argv[1]), std::ios::binary);
    if (!input) {
        std::fprintf(stderr, "cannot open input: %s\n", argv[1]);
        return 2;
    }
    const std::string source((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    const std::string out = scan_all(source);
    if (argc == 3) {
        std::ofstream output(std::filesystem::u8path(argv[2]), std::ios::binary | std::ios::trunc);
        if (!output) {
            std::fprintf(stderr, "cannot open output: %s\n", argv[2]);
            return 2;
        }
        output.write(out.data(), static_cast<std::streamsize>(out.size()));
        return output.good() ? 0 : 2;
    }
    std::fwrite(out.data(), 1, out.size(), stdout);
    return 0;
}
