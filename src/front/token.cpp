#include "front/token.h"

namespace mc {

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
