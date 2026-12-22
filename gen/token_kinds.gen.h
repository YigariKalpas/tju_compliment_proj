// GENERATED - DO NOT EDIT
// 由 mc-gen 根据 .lex 声明与共享 TokenTable 生成；请重新运行 mc-gen 更新。
#pragma once

namespace mc {

// 内建 0-27 保留名称与数值不变；自定义 token 从 28 起按 .lex 声明行列顺序追加。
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

}  // namespace mc
