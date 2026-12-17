// 教学实验使用正式扫描器，将 TokenKind 转为 mini-c.y 终结符名。
// 本工具的显式名称表服务于基线对照，正式共享名称接口见 PR #43。
#include "front/scanner.h"
#include <iostream>
#include <iterator>
#include <map>

int main() {
    using mc::TokenKind;
    const std::map<TokenKind, std::string> operators = {
        {TokenKind::Assign, "ASSIGN"}, {TokenKind::Eq, "EQ"},         {TokenKind::Ne, "NE"},
        {TokenKind::Lt, "LT"},         {TokenKind::Le, "LE"},         {TokenKind::Gt, "GT"},
        {TokenKind::Ge, "GE"},         {TokenKind::Plus, "PLUS"},     {TokenKind::Minus, "MINUS"},
        {TokenKind::Star, "STAR"},     {TokenKind::Slash, "SLASH"},   {TokenKind::Land, "LAND"},
        {TokenKind::Lor, "LOR"},       {TokenKind::Lparen, "LPAREN"}, {TokenKind::Rparen, "RPAREN"},
        {TokenKind::Lbrace, "LBRACE"}, {TokenKind::Rbrace, "RBRACE"}, {TokenKind::Semi, "SEMI"}};
    const std::string source{std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>()};
    mc::DiagnosticSink diags;
    auto scanner = mc::make_scanner(source, diags);
    for (;;) {
        const auto token = scanner->next();
        if (token.kind == TokenKind::Eof)
            break;
        if (token.kind == TokenKind::Error)
            break;
        auto it = operators.find(token.kind);
        if (it == operators.end())
            std::cout << mc::to_string(token.kind);
        else
            std::cout << it->second;
        std::cout << ' ';
    }
    for (const auto& d : diags.all())
        std::cerr << d.format() << "\n";
    return diags.hasErrors() ? 1 : 0;
}
