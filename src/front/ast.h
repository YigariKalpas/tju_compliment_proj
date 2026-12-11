// AST 契约（README §6）：不含文法变换痕迹（项集/合并产生的辅助结构不得进树）；
// 每个节点必须有 1 基位置，否则不许进树。kids 的所有权归 AstArena（TODO B 实现）。
#pragma once

#include <string>
#include <vector>

namespace mc {

// 只保留语义节点：文法的 OrExpr/AndExpr/RelExpr/AddExpr/Term/Factor 层在构造 AST 时
// 收敛成 Binary（name 记运算符），否则 AST 会带满"中间非终结符"，违反 §6 的纯净要求。
enum class NodeKind {
    Program,  // kids = 源码顺序的语句节点；不建 StatementList 节点
    Block,    // kids = 块内源码顺序的语句节点
    VarDecl,  // name = 变量名；kids 固定 1 项，无初值时 kids[0] = nullptr
    Assign,   // kids[0] = 左值 Ident，kids[1] = 右值
    If,       // kids 固定 3 项：条件、then、else；无 else 时 kids[2] = nullptr
    While,    // kids[0] = 条件，kids[1] = 循环体
    Read,     // kids[0] = Ident
    Write,    // kids[0] = 表达式
    Binary,   // name = "+" "-" "*" "/" "<" ">" "<=" ">=" "==" "!=" "&&" "||"
    Unary,    // name = "-"（一元负号，[扩展]）；kids[0] = 操作数
    Ident,    // name = 标识符
    IntLit,   // name = 十进制原文；ival 落在 name 里由 IR 阶段再解析（TODO B）
};

struct AstNode {
    NodeKind kind = NodeKind::Program;
    int line = 0;  // 1 基
    int col = 0;   // 1 基
    std::vector<AstNode*> kids;
    std::string name;
};

const char* to_string(NodeKind kind);

// 位置缺失的节点不得进树（README §6 硬约束；selftest/单测据此断言）。
bool has_location(const AstNode& node);

// AST dump（黄金文件 .expected.ast 按此比对）：每层缩进 2 空格，行形如 `Binary + (1:1)`。
std::string dump(const AstNode& node, int indent = 0);

}  // namespace mc
