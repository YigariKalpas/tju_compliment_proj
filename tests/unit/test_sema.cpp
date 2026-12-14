// 符号表与语义诊断单元测试（Issue #15）：使用 AstArena 按 §6.1 约定手工构造 AST，
// 覆盖 E2001/E2002/E2003、W2001/W2002/W2003 以及语义失败阻止 TAC 生成的调用约定。
#include "tinytest.h"

#include <string>

#include "common/diagnostic.h"
#include "front/ast.h"
#include "front/ast_arena.h"
#include "front/sema.h"

namespace {

mc::AstNode* makeVarDecl(mc::AstArena& arena, const char* name, mc::AstNode* init, int line, int col) {
    mc::AstNode* node = arena.make(mc::NodeKind::VarDecl, line, col, name);
    node->kids.push_back(init);
    return node;
}

mc::AstNode* makeAssign(mc::AstArena& arena, const char* lhs, mc::AstNode* rhs, int line, int col) {
    mc::AstNode* node = arena.make(mc::NodeKind::Assign, line, col);
    node->kids.push_back(arena.make(mc::NodeKind::Ident, line, col, lhs));
    node->kids.push_back(rhs);
    return node;
}

mc::AstNode* makeBinary(mc::AstArena& arena, const char* op, mc::AstNode* lhs, mc::AstNode* rhs, int line,
                        int col) {
    mc::AstNode* node = arena.make(mc::NodeKind::Binary, line, col, op);
    node->kids.push_back(lhs);
    node->kids.push_back(rhs);
    return node;
}

}  // namespace

TEST(sema_accepts_valid_program_without_diagnostics) {
    // int x; int y = 1; read(x); if (x > 0) { y = x + y; } write(y);
    mc::AstArena arena;
    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);

    program->kids.push_back(makeVarDecl(arena, "x", nullptr, 1, 1));
    program->kids.push_back(makeVarDecl(arena, "y", arena.make(mc::NodeKind::IntLit, 2, 9, "1"), 2, 1));

    mc::AstNode* readX = arena.make(mc::NodeKind::Read, 3, 1);
    readX->kids.push_back(arena.make(mc::NodeKind::Ident, 3, 6, "x"));
    program->kids.push_back(readX);

    mc::AstNode* cond = makeBinary(arena, ">", arena.make(mc::NodeKind::Ident, 4, 5, "x"),
                                   arena.make(mc::NodeKind::IntLit, 4, 9, "0"), 4, 7);
    mc::AstNode* block = arena.make(mc::NodeKind::Block, 4, 12);
    block->kids.push_back(makeAssign(arena, "y",
                                     makeBinary(arena, "+", arena.make(mc::NodeKind::Ident, 5, 9, "x"),
                                                arena.make(mc::NodeKind::Ident, 5, 13, "y"), 5, 11),
                                     5, 5));
    mc::AstNode* ifNode = arena.make(mc::NodeKind::If, 4, 1);
    ifNode->kids.push_back(cond);
    ifNode->kids.push_back(block);
    ifNode->kids.push_back(nullptr);
    program->kids.push_back(ifNode);

    mc::AstNode* writeY = arena.make(mc::NodeKind::Write, 7, 1);
    writeY->kids.push_back(arena.make(mc::NodeKind::Ident, 7, 7, "y"));
    program->kids.push_back(writeY);

    mc::DiagnosticSink diags;
    mc::check(*program, diags);
    CHECK(!diags.hasErrors());
    CHECK_EQ(diags.all().size(), static_cast<std::size_t>(0));
}

TEST(sema_reports_redefinition_across_flat_global_scope) {
    // mini-C 不支持块作用域：块内同名声明也必须报 E2001，并附带首次定义位置。
    mc::AstArena arena;
    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);

    program->kids.push_back(makeVarDecl(arena, "a", arena.make(mc::NodeKind::IntLit, 1, 9, "1"), 1, 1));

    mc::AstNode* block = arena.make(mc::NodeKind::Block, 2, 1);
    block->kids.push_back(makeVarDecl(arena, "a", arena.make(mc::NodeKind::IntLit, 3, 13, "2"), 3, 5));
    program->kids.push_back(block);

    mc::AstNode* writeA = arena.make(mc::NodeKind::Write, 5, 1);
    writeA->kids.push_back(arena.make(mc::NodeKind::Ident, 5, 7, "a"));
    program->kids.push_back(writeA);

    mc::DiagnosticSink diags;
    mc::check(*program, diags);
    CHECK(diags.hasErrors());
    CHECK_EQ(diags.errorCount(), static_cast<std::size_t>(1));
    CHECK_EQ(diags.all()[0].code, std::string(mc::codes::kRedefinition));
    CHECK_EQ(diags.all()[0].line, 3);
    CHECK_EQ(diags.all()[0].column, 5);
    CHECK(diags.all()[0].message.find("第 1 行") != std::string::npos);
}

TEST(sema_reports_undeclared_without_cascading_duplicates) {
    // 同一未声明变量 z 在赋值、read、表达式中多次出现，仅在首次出现处报一次 E2002。
    mc::AstArena arena;
    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);

    // int x = x; -> 初值先于登记检查，报一次 E2002
    program->kids.push_back(makeVarDecl(arena, "x", arena.make(mc::NodeKind::Ident, 1, 9, "x"), 1, 1));

    // z = 1;
    program->kids.push_back(makeAssign(arena, "z", arena.make(mc::NodeKind::IntLit, 2, 5, "1"), 2, 1));

    // read(z);
    mc::AstNode* readZ = arena.make(mc::NodeKind::Read, 3, 1);
    readZ->kids.push_back(arena.make(mc::NodeKind::Ident, 3, 6, "z"));
    program->kids.push_back(readZ);

    // write(z + x);
    mc::AstNode* writeStmt = arena.make(mc::NodeKind::Write, 4, 1);
    writeStmt->kids.push_back(makeBinary(arena, "+", arena.make(mc::NodeKind::Ident, 4, 7, "z"),
                                         arena.make(mc::NodeKind::Ident, 4, 11, "x"), 4, 9));
    program->kids.push_back(writeStmt);

    mc::DiagnosticSink diags;
    mc::check(*program, diags);
    CHECK(diags.hasErrors());
    CHECK_EQ(diags.errorCount(), static_cast<std::size_t>(2));
    CHECK_EQ(diags.all()[0].code, std::string(mc::codes::kUndeclared));
    CHECK_EQ(diags.all()[0].line, 1);
    CHECK_EQ(diags.all()[0].column, 9);
    CHECK_EQ(diags.all()[1].code, std::string(mc::codes::kUndeclared));
    CHECK_EQ(diags.all()[1].line, 2);
    CHECK_EQ(diags.all()[1].column, 1);
}

TEST(sema_reports_read_non_ident_and_continues) {
    // read(123); 报 E2003，随后对未声明变量 y 的 write 仍继续检查。
    mc::AstArena arena;
    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);

    mc::AstNode* readBad = arena.make(mc::NodeKind::Read, 2, 1);
    readBad->kids.push_back(arena.make(mc::NodeKind::IntLit, 2, 6, "123"));
    program->kids.push_back(readBad);

    mc::AstNode* writeY = arena.make(mc::NodeKind::Write, 3, 1);
    writeY->kids.push_back(arena.make(mc::NodeKind::Ident, 3, 7, "y"));
    program->kids.push_back(writeY);

    mc::DiagnosticSink diags;
    mc::check(*program, diags);
    CHECK(diags.hasErrors());
    CHECK_EQ(diags.errorCount(), static_cast<std::size_t>(2));
    CHECK_EQ(diags.all()[0].code, std::string(mc::codes::kReadNotIdent));
    CHECK_EQ(diags.all()[0].line, 2);
    CHECK_EQ(diags.all()[0].column, 6);
    CHECK_EQ(diags.all()[1].code, std::string(mc::codes::kUndeclared));
    CHECK_EQ(diags.all()[1].line, 3);
    CHECK_EQ(diags.all()[1].column, 7);
}

TEST(sema_warnings_do_not_block_tac_generation_contract) {
    // 覆盖 W2001（使用前未赋值）、W2002（常量除零）、W2003（未使用变量）：
    // 均为 Warning 级别，diags.hasErrors() 仍为 false，不阻止下游调用 mc::lower。
    mc::AstArena arena;
    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);

    program->kids.push_back(makeVarDecl(arena, "uninit", nullptr, 1, 1));
    program->kids.push_back(makeVarDecl(arena, "unused", nullptr, 2, 1));

    // write(uninit / (2 - 2));
    mc::AstNode* zero = makeBinary(arena, "-", arena.make(mc::NodeKind::IntLit, 3, 17, "2"),
                                   arena.make(mc::NodeKind::IntLit, 3, 21, "2"), 3, 19);
    mc::AstNode* div = makeBinary(arena, "/", arena.make(mc::NodeKind::Ident, 3, 7, "uninit"), zero, 3, 14);
    mc::AstNode* writeStmt = arena.make(mc::NodeKind::Write, 3, 1);
    writeStmt->kids.push_back(div);
    program->kids.push_back(writeStmt);

    mc::DiagnosticSink diags;
    mc::check(*program, diags);

    // 关键调用约定：仅含 Warning 时 hasErrors() 为 false，下游可继续生成 TAC。
    CHECK(!diags.hasErrors());
    CHECK_EQ(diags.warningCount(), static_cast<std::size_t>(3));
    CHECK_EQ(diags.all()[0].code, std::string(mc::codes::kUseBeforeAssign));
    CHECK_EQ(diags.all()[0].line, 3);
    CHECK_EQ(diags.all()[1].code, std::string(mc::codes::kDivideByZero));
    CHECK_EQ(diags.all()[1].line, 3);
    CHECK_EQ(diags.all()[2].code, std::string(mc::codes::kUnusedVariable));
    CHECK_EQ(diags.all()[2].line, 2);
}

TEST(sema_const_eval_overflow_does_not_crash) {
    // 回归测试（PR #27 复查 P1）：常量求值遇到 INT64_MIN / -1、-INT64_MIN、
    // 加减乘溢出时必须安全返回 nullopt，不得触发整数溢出崩溃。
    mc::AstArena arena;
    auto makeUnaryNeg = [&](mc::AstNode* operand, int line, int col) {
        mc::AstNode* node = arena.make(mc::NodeKind::Unary, line, col, "-");
        node->kids.push_back(operand);
        return node;
    };
    auto makeInt64Min = [&](int line) {
        // ((-2147483647 - 1) * 65536 * 65536) == INT64_MIN
        mc::AstNode* negMax = makeUnaryNeg(arena.make(mc::NodeKind::IntLit, line, 1, "2147483647"), line, 1);
        mc::AstNode* min32 =
            makeBinary(arena, "-", negMax, arena.make(mc::NodeKind::IntLit, line, 2, "1"), line, 2);
        mc::AstNode* mul1 =
            makeBinary(arena, "*", min32, arena.make(mc::NodeKind::IntLit, line, 3, "65536"), line, 3);
        return makeBinary(arena, "*", mul1, arena.make(mc::NodeKind::IntLit, line, 4, "65536"), line, 4);
    };

    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);

    // 1. write(1 / (INT64_MIN / -1));
    {
        mc::AstNode* divMin =
            makeBinary(arena, "/", makeInt64Min(1),
                       makeUnaryNeg(arena.make(mc::NodeKind::IntLit, 1, 5, "1"), 1, 5), 1, 5);
        mc::AstNode* outerDiv =
            makeBinary(arena, "/", arena.make(mc::NodeKind::IntLit, 1, 1, "1"), divMin, 1, 1);
        mc::AstNode* w = arena.make(mc::NodeKind::Write, 1, 1);
        w->kids.push_back(outerDiv);
        program->kids.push_back(w);
    }

    // 2. write(1 / (-INT64_MIN));
    {
        mc::AstNode* negMin = makeUnaryNeg(makeInt64Min(2), 2, 1);
        mc::AstNode* outerDiv =
            makeBinary(arena, "/", arena.make(mc::NodeKind::IntLit, 2, 1, "1"), negMin, 2, 1);
        mc::AstNode* w = arena.make(mc::NodeKind::Write, 2, 1);
        w->kids.push_back(outerDiv);
        program->kids.push_back(w);
    }

    // 3. write(1 / (INT64_MIN - 1));
    {
        mc::AstNode* subOverflow =
            makeBinary(arena, "-", makeInt64Min(3), arena.make(mc::NodeKind::IntLit, 3, 5, "1"), 3, 5);
        mc::AstNode* outerDiv =
            makeBinary(arena, "/", arena.make(mc::NodeKind::IntLit, 3, 1, "1"), subOverflow, 3, 1);
        mc::AstNode* w = arena.make(mc::NodeKind::Write, 3, 1);
        w->kids.push_back(outerDiv);
        program->kids.push_back(w);
    }

    // 4. write(1 / (INT64_MIN * 2));
    {
        mc::AstNode* mulOverflow =
            makeBinary(arena, "*", makeInt64Min(4), arena.make(mc::NodeKind::IntLit, 4, 5, "2"), 4, 5);
        mc::AstNode* outerDiv =
            makeBinary(arena, "/", arena.make(mc::NodeKind::IntLit, 4, 1, "1"), mulOverflow, 4, 1);
        mc::AstNode* w = arena.make(mc::NodeKind::Write, 4, 1);
        w->kids.push_back(outerDiv);
        program->kids.push_back(w);
    }

    mc::DiagnosticSink diags;
    mc::check(*program, diags);
    CHECK(!diags.hasErrors());
    CHECK_EQ(diags.warningCount(), static_cast<std::size_t>(0));
}
