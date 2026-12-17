#include "front/token.h"

namespace mc {
namespace {
struct TokenInfo {
    TokenKind kind;
    const char* grammar;
    const char* display;
    bool keyword = false;
};
// 文法名用于查表，显示文本用于 dump/诊断。固定编号继续由 TokenKind 保留。
constexpr TokenInfo kTokens[] = {
    {TokenKind::KwInt, "int", "int", true},
    {TokenKind::KwIf, "if", "if", true},
    {TokenKind::KwElse, "else", "else", true},
    {TokenKind::KwWhile, "while", "while", true},
    {TokenKind::KwRead, "read", "read", true},
    {TokenKind::KwWrite, "write", "write", true},
    {TokenKind::Ident, "IDENT", "IDENT"},
    {TokenKind::Number, "NUMBER", "NUMBER"},
    {TokenKind::Assign, "ASSIGN", "="},
    {TokenKind::Eq, "EQ", "=="},
    {TokenKind::Ne, "NE", "!="},
    {TokenKind::Lt, "LT", "<"},
    {TokenKind::Le, "LE", "<="},
    {TokenKind::Gt, "GT", ">"},
    {TokenKind::Ge, "GE", ">="},
    {TokenKind::Plus, "PLUS", "+"},
    {TokenKind::Minus, "MINUS", "-"},
    {TokenKind::Star, "STAR", "*"},
    {TokenKind::Slash, "SLASH", "/"},
    {TokenKind::Land, "LAND", "&&"},
    {TokenKind::Lor, "LOR", "||"},
    {TokenKind::Lparen, "LPAREN", "("},
    {TokenKind::Rparen, "RPAREN", ")"},
    {TokenKind::Lbrace, "LBRACE", "{"},
    {TokenKind::Rbrace, "RBRACE", "}"},
    {TokenKind::Semi, "SEMI", ";"},
    {TokenKind::Eof, "$", "<eof>"},
    {TokenKind::Error, nullptr, "<非法字符>"},
};
}  // namespace

const char* to_string(TokenKind kind) {
    for (const auto& token : kTokens)
        if (token.kind == kind)
            return token.display;
    return "<?>";
}
const char* grammar_name(TokenKind kind) {
    for (const auto& token : kTokens)
        if (token.kind == kind)
            return token.grammar;
    return nullptr;
}
std::optional<TokenKind> token_kind_by_name(std::string_view name) {
    for (const auto& token : kTokens)
        if (token.grammar && name == token.grammar)
            return token.kind;
    return std::nullopt;
}
std::optional<TokenKind> keyword_kind(std::string_view text) {
    for (const auto& token : kTokens)
        if (token.keyword && text == token.grammar)
            return token.kind;
    return std::nullopt;
}

std::string format(const Token& token) {
    std::string out = std::to_string(token.line) + ":" + std::to_string(token.col) + " ";
    out += to_string(token.kind);
    const bool keeps_lexeme =
        token.kind == TokenKind::Ident || token.kind == TokenKind::Number || token.kind == TokenKind::Error;
    if (keeps_lexeme && !token.lexeme.empty()) {
        out += " ";
        out += token.lexeme;
    }
    return out;
}
}  // namespace mc
