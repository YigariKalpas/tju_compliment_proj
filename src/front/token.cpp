#include "front/token.h"

namespace mc {

const char* to_string(TokenKind kind) {
    switch (kind) {
    case TokenKind::KwInt:
        return "int";
    case TokenKind::KwIf:
        return "if";
    case TokenKind::KwElse:
        return "else";
    case TokenKind::KwWhile:
        return "while";
    case TokenKind::KwRead:
        return "read";
    case TokenKind::KwWrite:
        return "write";
    case TokenKind::Ident:
        return "IDENT";
    case TokenKind::Number:
        return "NUMBER";
    case TokenKind::Assign:
        return "=";
    case TokenKind::Eq:
        return "==";
    case TokenKind::Ne:
        return "!=";
    case TokenKind::Lt:
        return "<";
    case TokenKind::Le:
        return "<=";
    case TokenKind::Gt:
        return ">";
    case TokenKind::Ge:
        return ">=";
    case TokenKind::Plus:
        return "+";
    case TokenKind::Minus:
        return "-";
    case TokenKind::Star:
        return "*";
    case TokenKind::Slash:
        return "/";
    case TokenKind::Land:
        return "&&";
    case TokenKind::Lor:
        return "||";
    case TokenKind::Lparen:
        return "(";
    case TokenKind::Rparen:
        return ")";
    case TokenKind::Lbrace:
        return "{";
    case TokenKind::Rbrace:
        return "}";
    case TokenKind::Semi:
        return ";";
    case TokenKind::Eof:
        return "<eof>";
    case TokenKind::Error:
        return "<非法字符>";
    }
    return "<?>";
}

std::string format(const Token& token) {
    std::string out = std::to_string(token.line) + ":" + std::to_string(token.col) + " ";
    out += to_string(token.kind);
    // 只有标识符/数字/错误带词素；关键字与运算符的 TOKEN 名已是源码拼写，不重复。
    const bool keeps_lexeme =
        token.kind == TokenKind::Ident || token.kind == TokenKind::Number || token.kind == TokenKind::Error;
    if (keeps_lexeme && !token.lexeme.empty()) {
        out += " ";
        out += token.lexeme;
    }
    return out;
}

std::optional<TokenKind> keyword_kind(std::string_view text) {
    // 与 specs/mini-c.lex 的 %keyword 行保持一致；新增关键字时两处同时改。
    if (text == "int")
        return TokenKind::KwInt;
    if (text == "if")
        return TokenKind::KwIf;
    if (text == "else")
        return TokenKind::KwElse;
    if (text == "while")
        return TokenKind::KwWhile;
    if (text == "read")
        return TokenKind::KwRead;
    if (text == "write")
        return TokenKind::KwWrite;
    return std::nullopt;
}

}  // namespace mc
