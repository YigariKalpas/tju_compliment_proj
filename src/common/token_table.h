// 生成期共享 token 表（#23）：把 .lex 的声明解析成确定性的编号与名称表。
// 该头只属于生成器进程（mc-gen / lexgen / parsegen）；运行时查询由 gen/token_table.gen.cpp 提供。
#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace mc {

constexpr int kBuiltinTokenCount = 28;

// 内建 0–27 的固定保留名称/编号。name 为文法名（Eof 为 "$"，Error 无文法名），
// display 为 dump/诊断显示文本；declarable 为 false 的 Eof/Error 不允许在 .lex 声明。
struct BuiltinTokenInfo {
    int id;
    const char* name;
    const char* display;
    bool keyword;
    bool declarable;
};

inline const std::array<BuiltinTokenInfo, kBuiltinTokenCount>& builtin_tokens() {
    static const std::array<BuiltinTokenInfo, kBuiltinTokenCount> kTokens = {{
        {0, "int", "int", true, true},      {1, "if", "if", true, true},
        {2, "else", "else", true, true},    {3, "while", "while", true, true},
        {4, "read", "read", true, true},    {5, "write", "write", true, true},
        {6, "IDENT", "IDENT", false, true}, {7, "NUMBER", "NUMBER", false, true},
        {8, "ASSIGN", "=", false, true},    {9, "EQ", "==", false, true},
        {10, "NE", "!=", false, true},      {11, "LT", "<", false, true},
        {12, "LE", "<=", false, true},      {13, "GT", ">", false, true},
        {14, "GE", ">=", false, true},      {15, "PLUS", "+", false, true},
        {16, "MINUS", "-", false, true},    {17, "STAR", "*", false, true},
        {18, "SLASH", "/", false, true},    {19, "LAND", "&&", false, true},
        {20, "LOR", "||", false, true},     {21, "LPAREN", "(", false, true},
        {22, "RPAREN", ")", false, true},   {23, "LBRACE", "{", false, true},
        {24, "RBRACE", "}", false, true},   {25, "SEMI", ";", false, true},
        {26, "$", "<eof>", false, false},   {27, nullptr, "<非法字符>", false, false},
    }};
    return kTokens;
}

inline const BuiltinTokenInfo* builtin_token_by_id(int id) {
    if (id < 0 || id >= kBuiltinTokenCount)
        return nullptr;
    return &builtin_tokens()[static_cast<std::size_t>(id)];
}

inline const BuiltinTokenInfo* builtin_token_by_name(std::string_view name) {
    if (name.empty())
        return nullptr;
    for (const BuiltinTokenInfo& token : builtin_tokens())
        if (token.name != nullptr && name == token.name)
            return &token;
    return nullptr;
}

struct TokenEntry {
    int id = -1;
    std::string name;     // 文法名；自定义普通 token 与关键字都保存声明名/关键字原文
    std::string display;  // 显示文本；内建保留符号文案，自定义普通 token 显示声明名
    bool keyword = false;
    int line = 0;
    int column = 0;
};

// 只包含本次 .lex 实际声明的非 skip 运行时 token；内建名称使用固定编号，自定义从 28 起。
struct TokenTable {
    std::vector<TokenEntry> entries;

    const TokenEntry* find(std::string_view name) const {
        for (const TokenEntry& entry : entries)
            if (entry.name == name)
                return &entry;
        return nullptr;
    }
    const TokenEntry* find_by_id(int id) const {
        for (const TokenEntry& entry : entries)
            if (entry.id == id)
                return &entry;
        return nullptr;
    }
    bool contains(std::string_view name) const { return find(name) != nullptr; }
};

}  // namespace mc
