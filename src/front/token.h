// 词法契约（README §6）：每个 token 必须带 1 基 line/col；IDENT/NUMBER 保留 lexeme，
// 关键字与运算符只保留 kind。生成的扫描器与手写前端共用本头文件，改这里 = 改契约。
#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace mc {

// 与 specs/mini-c.lex 的 TOKEN 名一一对应（DFA 用内部枚举，导出时再映射成正则表里的名字）。
enum class TokenKind {
    KwInt,
    KwIf,
    KwElse,
    KwWhile,
    KwRead,
    KwWrite,
    Ident,
    Number,
    Assign,
    Eq,
    Ne,
    Lt,
    Le,
    Gt,
    Ge,
    Plus,
    Minus,
    Star,
    Slash,
    Land,
    Lor,
    Lparen,
    Rparen,
    Lbrace,
    Rbrace,
    Semi,
    Eof,
    Error,
};

struct Token {
    TokenKind kind = TokenKind::Eof;
    std::string lexeme;  // Ident/Number 保留原文；其余也保留，报错时能直接引用
    int line = 0;        // 1 基；0 表示未知（不允许出现在正常 token 流里）
    int col = 0;         // 1 基，按字符计
    int ival = 0;        // Number 的整数值；其余 token 忽略
};

// 诊断文案用：关键字返回源码拼写（"int"），运算符返回符号（"<="），其余返回大写 TOKEN 名。
const char* to_string(TokenKind kind);

// 词法 dump 的一行（黄金文件 .expected.tokens 按此比对）：`行:列 TOKEN [词素]`。
std::string format(const Token& token);

// 关键字先按 IDENT 扫描、再查表改判（README §1 流程要求）。大小写敏感。
std::optional<TokenKind> keyword_kind(std::string_view text);

}  // namespace mc
