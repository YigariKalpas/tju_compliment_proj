// GENERATED - DO NOT EDIT
// 由 mc-gen 根据 .lex 声明生成的共享 token 名称/编号查询。
#include "front/token.h"

#include <string_view>

namespace mc {
namespace {

constexpr int kBuiltinTokenCount = 28;

struct TokenInfo {
    const char* grammar;
    const char* display;
};

const TokenInfo kBuiltin[kBuiltinTokenCount] = {
    {"int", "int"},
    {"if", "if"},
    {"else", "else"},
    {"while", "while"},
    {"read", "read"},
    {"write", "write"},
    {"IDENT", "IDENT"},
    {"NUMBER", "NUMBER"},
    {"ASSIGN", "="},
    {"EQ", "=="},
    {"NE", "!="},
    {"LT", "<"},
    {"LE", "<="},
    {"GT", ">"},
    {"GE", ">="},
    {"PLUS", "+"},
    {"MINUS", "-"},
    {"STAR", "*"},
    {"SLASH", "/"},
    {"LAND", "&&"},
    {"LOR", "||"},
    {"LPAREN", "("},
    {"RPAREN", ")"},
    {"LBRACE", "{"},
    {"RBRACE", "}"},
    {"SEMI", ";"},
    {"$", "<eof>"},
    {nullptr, "<非法字符>"},
};

struct DeclaredInfo {
    const char* name;
    int id;
    bool keyword;
};

const DeclaredInfo kDeclared[] = {
    {"int", 0, true},
    {"if", 1, true},
    {"else", 2, true},
    {"while", 3, true},
    {"read", 4, true},
    {"write", 5, true},
    {"IDENT", 6, false},
    {"NUMBER", 7, false},
    {"ASSIGN", 8, false},
    {"EQ", 9, false},
    {"NE", 10, false},
    {"LT", 11, false},
    {"LE", 12, false},
    {"GT", 13, false},
    {"GE", 14, false},
    {"PLUS", 15, false},
    {"MINUS", 16, false},
    {"STAR", 17, false},
    {"SLASH", 18, false},
    {"LAND", 19, false},
    {"LOR", 20, false},
    {"LPAREN", 21, false},
    {"RPAREN", 22, false},
    {"LBRACE", 23, false},
    {"RBRACE", 24, false},
    {"SEMI", 25, false},
};
constexpr int kDeclaredCount = 26;

struct CustomInfo {
    int id;
    const char* grammar;
    const char* display;
};

const CustomInfo kCustom[] = {
    {-1, nullptr, nullptr},
};
constexpr int kCustomCount = 0;

}  // namespace

const char* grammar_name(TokenKind kind) {
    const int id = static_cast<int>(kind);
    if (id >= 0 && id < kBuiltinTokenCount)
        return kBuiltin[id].grammar;
    for (int i = 0; i < kCustomCount; ++i) {
        if (kCustom[i].id == id)
            return kCustom[i].grammar;
    }
    return nullptr;
}

const char* to_string(TokenKind kind) {
    const int id = static_cast<int>(kind);
    if (id >= 0 && id < kBuiltinTokenCount)
        return kBuiltin[id].display;
    for (int i = 0; i < kCustomCount; ++i) {
        if (kCustom[i].id == id)
            return kCustom[i].display;
    }
    return "<?>";
}

std::optional<TokenKind> token_kind_by_name(std::string_view name) {
    if (name == "$")
        return TokenKind::Eof;
    for (int i = 0; i < kDeclaredCount; ++i) {
        if (name == kDeclared[i].name)
            return static_cast<TokenKind>(kDeclared[i].id);
    }
    return std::nullopt;
}

std::optional<TokenKind> keyword_kind(std::string_view text) {
    for (int i = 0; i < kDeclaredCount; ++i) {
        if (kDeclared[i].keyword && text == kDeclared[i].name)
            return static_cast<TokenKind>(kDeclared[i].id);
    }
    return std::nullopt;
}

}  // namespace mc
