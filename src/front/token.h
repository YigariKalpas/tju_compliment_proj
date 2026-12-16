// 词法契约（README §6）：每个 token 必须带 1 基 line/col；所有 token 都保留 lexeme，
// 解析只依赖 kind（lexeme 用于诊断与 dump）。生成的扫描器与手写前端共用本头文件，改这里 = 改契约。
#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace mc {

// 对应 specs/mini-c.lex 的 token 集合：枚举用 CamelCase，规则名（IDENT/NUMBER 等）由 codegen 映射；
// WS/COMMENT 为 skip，不进入枚举。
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
    std::string lexeme;  // 所有 token 保留原文；解析只依赖 kind，lexeme 供诊断与 dump
    int line = 0;        // 1 基；0 表示未知（不允许出现在正常 token 流里）
    int col = 0;         // 1 基，按字符计
    int ival = 0;        // Number 的整数值；其余 token 忽略
};

// 词法错误（kind=Error）：lexeme 为出错的码点原文，line/col 为该码点起点；
// 扫描继续，每个非法码点产生一条诊断（ASCII 走 E1001，非 ASCII 走 E1004）。
// 语法层不得用 Error token 构造 AST，应检查 DiagnosticSink 后中止。

// 诊断文案用：关键字返回源码拼写（"int"），运算符返回符号（"<="），其余返回大写 TOKEN 名。
const char* to_string(TokenKind kind);

// ACTION 列名：PLUS 等普通终结符使用 .y 名称，Eof 使用 "$"。
// Error 和无效 kind 返回 nullptr，不可送入语法分析表。
const char* grammar_name(TokenKind kind);
std::optional<TokenKind> token_kind_by_name(std::string_view name);

// 词法 dump 的一行（黄金文件 .expected.tokens 按此比对）：`行:列 TOKEN [词素]`。
// Ident/Number/Error 保留词素；关键字与运算符不重复源码拼写。
std::string format(const Token& token);

// 关键字先按 IDENT 扫描、再查表改判（README §1 流程要求）。大小写敏感。
std::optional<TokenKind> keyword_kind(std::string_view text);

}  // namespace mc
