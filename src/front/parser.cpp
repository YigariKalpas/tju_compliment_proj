#include "front/parser.h"

#include <algorithm>
#include <deque>
#include <initializer_list>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "front/parser_tables.h"
#include "front/scanner.h"

namespace mc {
namespace {
using front::ActionKind;
using front::ParserRule;

// 语义栈与状态栈分开。移进保存 Token，归约保存节点或尚未收拢的语句序列。
struct Value {
    Token token;
    AstNode* node = nullptr;
    std::deque<AstNode*> statements;
};
enum class Reduction {
    Program,
    Statements,
    Empty,
    Pass,
    Decl,
    DeclInit,
    Assign,
    Block,
    If,
    IfElse,
    While,
    Read,
    Write,
    Binary,
    Ident,
    Number,
    Group,
    Neg
};

std::string signature(const ParserRule& rule) {
    std::string text = rule.lhs + " :";
    for (const auto& symbol : rule.rhs)
        text += " " + symbol;
    return text;
}

std::optional<Reduction> reduction_for(const ParserRule& rule) {
    // 绑定产生式的内容，避免 .y 调整顺序后沿用错误的语义动作。
    static const std::map<std::string, Reduction> actions = {
        {"Program : StatementList", Reduction::Program},
        {"StatementList : Statement StatementList", Reduction::Statements},
        {"StatementList :", Reduction::Empty},
        {"Statement : VarDecl", Reduction::Pass},
        {"Statement : AssignStmt", Reduction::Pass},
        {"Statement : IfStmt", Reduction::Pass},
        {"Statement : WhileStmt", Reduction::Pass},
        {"Statement : ReadStmt", Reduction::Pass},
        {"Statement : WriteStmt", Reduction::Pass},
        {"Statement : CompoundStmt", Reduction::Pass},
        {"VarDecl : int IDENT SEMI", Reduction::Decl},
        {"VarDecl : int IDENT ASSIGN Expr SEMI", Reduction::DeclInit},
        {"AssignStmt : IDENT ASSIGN Expr SEMI", Reduction::Assign},
        {"CompoundStmt : LBRACE StatementList RBRACE", Reduction::Block},
        {"IfStmt : if LPAREN Expr RPAREN Statement", Reduction::If},
        {"IfStmt : if LPAREN Expr RPAREN Statement else Statement", Reduction::IfElse},
        {"WhileStmt : while LPAREN Expr RPAREN Statement", Reduction::While},
        {"ReadStmt : read LPAREN IDENT RPAREN SEMI", Reduction::Read},
        {"WriteStmt : write LPAREN Expr RPAREN SEMI", Reduction::Write},
        {"Expr : OrExpr", Reduction::Pass},
        {"OrExpr : OrExpr LOR AndExpr", Reduction::Binary},
        {"OrExpr : AndExpr", Reduction::Pass},
        {"AndExpr : AndExpr LAND RelExpr", Reduction::Binary},
        {"AndExpr : RelExpr", Reduction::Pass},
        {"RelExpr : AddExpr LT AddExpr", Reduction::Binary},
        {"RelExpr : AddExpr GT AddExpr", Reduction::Binary},
        {"RelExpr : AddExpr EQ AddExpr", Reduction::Binary},
        {"RelExpr : AddExpr NE AddExpr", Reduction::Binary},
        {"RelExpr : AddExpr LE AddExpr", Reduction::Binary},
        {"RelExpr : AddExpr GE AddExpr", Reduction::Binary},
        {"RelExpr : AddExpr", Reduction::Pass},
        {"AddExpr : AddExpr PLUS Term", Reduction::Binary},
        {"AddExpr : AddExpr MINUS Term", Reduction::Binary},
        {"AddExpr : Term", Reduction::Pass},
        {"Term : Term STAR Factor", Reduction::Binary},
        {"Term : Term SLASH Factor", Reduction::Binary},
        {"Term : Factor", Reduction::Pass},
        {"Factor : IDENT", Reduction::Ident},
        {"Factor : NUMBER", Reduction::Number},
        {"Factor : LPAREN Expr RPAREN", Reduction::Group},
        {"Factor : MINUS Factor", Reduction::Neg},
    };
    const auto it = actions.find(signature(rule));
    if (it == actions.end())
        return std::nullopt;
    return it->second;
}

AstNode* make(AstArena& arena, NodeKind kind, const Token& at, std::initializer_list<AstNode*> kids = {},
              std::string name = {}) {
    auto* node = arena.make(kind, at.line, at.col, std::move(name));
    node->kids = kids;
    return node;
}
AstNode* ident(AstArena& arena, const Token& token) {
    return make(arena, NodeKind::Ident, token, {}, token.lexeme);
}

Value reduce(Reduction action, std::vector<Value>& rhs, const Token& look, AstArena& arena) {
    Value out;
    switch (action) {
    case Reduction::Program: {
        const auto& statements = rhs[0].statements;
        const int line = statements.empty() ? look.line : statements.front()->line;
        const int col = statements.empty() ? look.col : statements.front()->col;
        out.node = arena.make(NodeKind::Program, line, col);
        out.node->kids.assign(statements.begin(), statements.end());
        break;
    }
    case Reduction::Statements:
        out.statements = std::move(rhs[1].statements);
        out.statements.push_front(rhs[0].node);
        break;
    case Reduction::Empty:
        break;
    case Reduction::Pass:
        out.node = rhs[0].node;
        break;
    case Reduction::Decl:
    case Reduction::DeclInit:
        out.node = make(arena, NodeKind::VarDecl, rhs[0].token,
                        {action == Reduction::Decl ? nullptr : rhs[3].node}, rhs[1].token.lexeme);
        break;
    case Reduction::Assign:
        out.node = make(arena, NodeKind::Assign, rhs[0].token, {ident(arena, rhs[0].token), rhs[2].node});
        break;
    case Reduction::Block:
        out.node = make(arena, NodeKind::Block, rhs[0].token);
        out.node->kids.assign(rhs[1].statements.begin(), rhs[1].statements.end());
        break;
    case Reduction::If:
    case Reduction::IfElse:
        out.node = make(arena, NodeKind::If, rhs[0].token,
                        {rhs[2].node, rhs[4].node, action == Reduction::If ? nullptr : rhs[6].node});
        break;
    case Reduction::While:
        out.node = make(arena, NodeKind::While, rhs[0].token, {rhs[2].node, rhs[4].node});
        break;
    case Reduction::Read:
        out.node = make(arena, NodeKind::Read, rhs[0].token, {ident(arena, rhs[2].token)});
        break;
    case Reduction::Write:
        out.node = make(arena, NodeKind::Write, rhs[0].token, {rhs[2].node});
        break;
    case Reduction::Binary:
        // 规则可以改变 token 的拼写；AST 语义仍由识别出的 kind 决定。
        out.node = make(arena, NodeKind::Binary, rhs[1].token, {rhs[0].node, rhs[2].node},
                        to_string(rhs[1].token.kind));
        break;
    case Reduction::Ident:
        out.node = ident(arena, rhs[0].token);
        break;
    case Reduction::Number:
        out.node = make(arena, NodeKind::IntLit, rhs[0].token, {}, rhs[0].token.lexeme);
        break;
    case Reduction::Group:
        out.node = rhs[1].node;
        break;
    case Reduction::Neg:
        out.node = make(arena, NodeKind::Unary, rhs[0].token, {rhs[1].node}, to_string(rhs[0].token.kind));
        break;
    }
    return out;
}

void syntax_error(const front::ParserRow& row, const Token& actual, DiagnosticSink& diags) {
    std::string expected;
    for (const auto& entry : row.action) {
        if (!expected.empty())
            expected += "、";
        const auto kind = token_kind_by_name(entry.first);
        expected += kind ? to_string(*kind) : entry.first;
    }
    const bool eof = actual.kind == TokenKind::Eof;
    const std::string got =
        eof ? "文件结束" : std::string(to_string(actual.kind)) + "（" + actual.lexeme + "）";
    diags.error(eof ? codes::kUnexpectedEof : codes::kUnexpectedToken,
                "期望 " + expected + "，实际得到 " + got, actual.line, actual.col);
}
}  // namespace

ParseResult parse(std::string_view source, DiagnosticSink& diags, AstArena& arena) {
    if (diags.hasErrors() || diags.overflowed())
        return {};

    // 先扫描完毕，发现任何 Error token 就停止，不让非法词素进入语义动作。
    auto scanner = make_scanner(source, diags);
    std::vector<Token> tokens;
    for (;;) {
        auto token = scanner->next();
        if (token.kind == TokenKind::Error || diags.hasErrors() || diags.overflowed())
            return {};
        tokens.push_back(std::move(token));
        if (tokens.back().kind == TokenKind::Eof)
            break;
    }

    const auto& table = front::parser_tables();
    auto bad_table = [&]() -> ParseResult {
        diags.error(codes::kGeneratorInput, "分析表与 mini-C AST 动作不一致，请重新生成并核对文法");
        return {};
    };
    if (table.rows.empty())
        return bad_table();
    std::vector<Reduction> reductions;
    for (const auto& rule : table.rules) {
        const auto action = reduction_for(rule);
        if (!action)
            return bad_table();
        reductions.push_back(*action);
    }

    std::vector<std::size_t> states{0};
    std::vector<Value> values;
    std::size_t pos = 0;
    // 当前 mini-C 文法每个 token 所需步骤远少于此值；异常表也不会无限归约。
    const std::size_t factor = table.rows.size() + table.rules.size() + 1;
    for (std::size_t step = 0; step / factor < tokens.size(); ++step) {
        if (pos >= tokens.size() || states.back() >= table.rows.size())
            return bad_table();
        const auto& look = tokens[pos];
        const auto* name = grammar_name(look.kind);
        if (!name)
            return bad_table();
        const auto& row = table.rows[states.back()];
        const auto found = row.action.find(name);
        if (found == row.action.end()) {
            syntax_error(row, look, diags);
            return {};
        }
        const auto action = found->second;
        if (action.kind == ActionKind::Shift) {
            if (look.kind == TokenKind::Eof || action.index >= table.rows.size())
                return bad_table();
            Value value;
            value.token = look;
            values.push_back(std::move(value));
            states.push_back(action.index);
            ++pos;
        } else if (action.kind == ActionKind::Reduce) {
            if (action.index >= table.rules.size())
                return bad_table();
            const auto& rule = table.rules[action.index];
            const auto count = rule.rhs.size();
            if (count > values.size())
                return bad_table();
            const std::size_t begin = values.size() - count;
            std::vector<Value> rhs;
            for (std::size_t i = begin; i < values.size(); ++i)
                rhs.push_back(std::move(values[i]));
            values.resize(begin);
            states.resize(begin + 1);
            const auto& go = table.rows[states.back()].goTo;
            const auto target = go.find(rule.lhs);
            if (target == go.end() || target->second >= table.rows.size())
                return bad_table();
            values.push_back(reduce(reductions[action.index], rhs, look, arena));
            states.push_back(target->second);
        } else {
            if (look.kind != TokenKind::Eof || values.size() != 1 || !values[0].node ||
                values[0].node->kind != NodeKind::Program)
                return bad_table();
            return {values[0].node, true};
        }
    }
    return bad_table();
}
}  // namespace mc
