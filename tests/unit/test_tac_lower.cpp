// AST → TAC 单元测试（Issue #8 / #16）：使用 AstArena 按 §6.1 约定手工构造带行列号的 AST，
// 独立于语法生成器验证顺序语句、if/else、while、关系运算、&&/|| 短路回填与错误诊断契约。
#include "tinytest.h"

#include <string>
#include <unordered_set>

#include "common/diagnostic.h"
#include "front/ast.h"
#include "front/ast_arena.h"
#include "ir/tac.h"

namespace {

bool allJumpTargetsValid(const mc::TacProgram& tac) {
    std::unordered_set<std::string> labels;
    for (const mc::Quad& q : tac.quads) {
        if (q.op == "label") {
            const std::string& name = q.a1.empty() ? q.res : q.a1;
            if (name.empty() || !labels.insert(name).second)
                return false;
        }
    }
    for (const mc::Quad& q : tac.quads) {
        if (q.op == "goto") {
            if (q.a1.empty() || labels.count(q.a1) == 0)
                return false;
        } else if (q.op == "if" || q.op == "ifFalse") {
            if (q.res.empty() || labels.count(q.res) == 0)
                return false;
        }
    }
    return true;
}

mc::AstNode* makeIf(mc::AstArena& arena, mc::AstNode* cond, mc::AstNode* thenStmt, mc::AstNode* elseStmt,
                    int line, int col) {
    mc::AstNode* node = arena.make(mc::NodeKind::If, line, col);
    node->kids.push_back(cond);
    node->kids.push_back(thenStmt);
    node->kids.push_back(elseStmt);
    return node;
}

mc::AstNode* makeWhile(mc::AstArena& arena, mc::AstNode* cond, mc::AstNode* body, int line, int col) {
    mc::AstNode* node = arena.make(mc::NodeKind::While, line, col);
    node->kids.push_back(cond);
    node->kids.push_back(body);
    return node;
}

mc::AstNode* makeAssign(mc::AstArena& arena, const char* lhs, mc::AstNode* rhs, int line, int col) {
    mc::AstNode* node = arena.make(mc::NodeKind::Assign, line, col);
    node->kids.push_back(arena.make(mc::NodeKind::Ident, line, col, lhs));
    node->kids.push_back(rhs);
    return node;
}

mc::AstNode* makeWrite(mc::AstArena& arena, mc::AstNode* expr, int line, int col) {
    mc::AstNode* node = arena.make(mc::NodeKind::Write, line, col);
    node->kids.push_back(expr);
    return node;
}

mc::AstNode* makeVarDecl(mc::AstArena& arena, const char* name, mc::AstNode* init, int line, int col) {
    mc::AstNode* node = arena.make(mc::NodeKind::VarDecl, line, col, name);
    node->kids.push_back(init);
    return node;
}

mc::AstNode* makeBinary(mc::AstArena& arena, const char* op, mc::AstNode* lhs, mc::AstNode* rhs, int line,
                        int col) {
    mc::AstNode* node = arena.make(mc::NodeKind::Binary, line, col, op);
    node->kids.push_back(lhs);
    node->kids.push_back(rhs);
    return node;
}

mc::AstNode* makeUnary(mc::AstArena& arena, const char* op, mc::AstNode* operand, int line, int col) {
    mc::AstNode* node = arena.make(mc::NodeKind::Unary, line, col, op);
    node->kids.push_back(operand);
    return node;
}

}  // namespace

TEST(tac_lower_read_x_mul_2_plus_1_write) {
    // 验收核心样例（#4 / #8）：
    //   int x;
    //   read(x);
    //   write(x * 2 + 1);
    mc::AstArena arena;
    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);

    mc::AstNode* decl = makeVarDecl(arena, "x", nullptr, 1, 1);
    program->kids.push_back(decl);

    mc::AstNode* readStmt = arena.make(mc::NodeKind::Read, 2, 1);
    readStmt->kids.push_back(arena.make(mc::NodeKind::Ident, 2, 6, "x"));
    program->kids.push_back(readStmt);

    mc::AstNode* mul = makeBinary(arena, "*", arena.make(mc::NodeKind::Ident, 3, 7, "x"),
                                  arena.make(mc::NodeKind::IntLit, 3, 11, "2"), 3, 9);
    mc::AstNode* add = makeBinary(arena, "+", mul, arena.make(mc::NodeKind::IntLit, 3, 15, "1"), 3, 13);
    mc::AstNode* writeStmt = arena.make(mc::NodeKind::Write, 3, 1);
    writeStmt->kids.push_back(add);
    program->kids.push_back(writeStmt);

    mc::DiagnosticSink diags;
    mc::TacProgram tac = mc::lower(*program, diags);

    CHECK(!diags.hasErrors());
    CHECK_EQ(diags.all().size(), static_cast<std::size_t>(0));
    CHECK_EQ(mc::format(tac), std::string("read x\n"
                                          "t1 = x * 2\n"
                                          "t2 = t1 + 1\n"
                                          "write t2\n"));
}

TEST(tac_lower_decl_init_assign_and_block) {
    // 覆盖：无初值声明（不发码）、带初值声明、赋值、直接读写变量/常量、复合语句顺序展开。
    mc::AstArena arena;
    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);

    // int a;
    program->kids.push_back(makeVarDecl(arena, "a", nullptr, 1, 1));

    // int b = 10;
    program->kids.push_back(makeVarDecl(arena, "b", arena.make(mc::NodeKind::IntLit, 2, 9, "10"), 2, 1));

    // { a = b; write(a); write(42); }
    mc::AstNode* block = arena.make(mc::NodeKind::Block, 3, 1);
    mc::AstNode* assign = arena.make(mc::NodeKind::Assign, 4, 5);
    assign->kids.push_back(arena.make(mc::NodeKind::Ident, 4, 5, "a"));
    assign->kids.push_back(arena.make(mc::NodeKind::Ident, 4, 9, "b"));
    block->kids.push_back(assign);

    mc::AstNode* writeA = arena.make(mc::NodeKind::Write, 5, 5);
    writeA->kids.push_back(arena.make(mc::NodeKind::Ident, 5, 11, "a"));
    block->kids.push_back(writeA);

    mc::AstNode* writeConst = arena.make(mc::NodeKind::Write, 6, 5);
    writeConst->kids.push_back(arena.make(mc::NodeKind::IntLit, 6, 11, "42"));
    block->kids.push_back(writeConst);

    program->kids.push_back(block);

    mc::DiagnosticSink diags;
    mc::TacProgram tac = mc::lower(*program, diags);

    CHECK(!diags.hasErrors());
    CHECK_EQ(mc::format(tac), std::string("b = 10\n"
                                          "a = b\n"
                                          "write a\n"
                                          "write 42\n"));
}

TEST(tac_lower_nested_arithmetic_and_unary_neg) {
    // a = -(b + c * d) - e / 2;
    mc::AstArena arena;
    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);

    mc::AstNode* mul = makeBinary(arena, "*", arena.make(mc::NodeKind::Ident, 1, 11, "c"),
                                  arena.make(mc::NodeKind::Ident, 1, 15, "d"), 1, 13);
    mc::AstNode* add = makeBinary(arena, "+", arena.make(mc::NodeKind::Ident, 1, 7, "b"), mul, 1, 9);
    mc::AstNode* neg = makeUnary(arena, "-", add, 1, 5);
    mc::AstNode* div = makeBinary(arena, "/", arena.make(mc::NodeKind::Ident, 1, 20, "e"),
                                  arena.make(mc::NodeKind::IntLit, 1, 24, "2"), 1, 22);
    mc::AstNode* sub = makeBinary(arena, "-", neg, div, 1, 18);

    mc::AstNode* assign = arena.make(mc::NodeKind::Assign, 1, 1);
    assign->kids.push_back(arena.make(mc::NodeKind::Ident, 1, 1, "a"));
    assign->kids.push_back(sub);
    program->kids.push_back(assign);

    mc::DiagnosticSink diags;
    mc::TacProgram tac = mc::lower(*program, diags);

    CHECK(!diags.hasErrors());
    CHECK_EQ(mc::format(tac), std::string("t1 = c * d\n"
                                          "t2 = b + t1\n"
                                          "t3 = -t2\n"
                                          "t4 = e / 2\n"
                                          "t5 = t3 - t4\n"
                                          "a = t5\n"));
}

TEST(tac_lower_temp_and_user_var_namespace_contract) {
    // 合法用户变量（包含 t、temp、t_1、L_end）不应被误判为保留名。
    mc::AstArena arena;
    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);

    program->kids.push_back(makeVarDecl(arena, "t", arena.make(mc::NodeKind::IntLit, 1, 9, "1"), 1, 1));

    program->kids.push_back(makeVarDecl(arena, "t_1",
                                        makeBinary(arena, "+", arena.make(mc::NodeKind::Ident, 2, 11, "t"),
                                                   arena.make(mc::NodeKind::IntLit, 2, 15, "2"), 2, 13),
                                        2, 1));

    mc::DiagnosticSink diags;
    mc::TacProgram tac = mc::lower(*program, diags);
    CHECK(!diags.hasErrors());
    CHECK_EQ(mc::format(tac), std::string("t = 1\n"
                                          "t1 = t + 2\n"
                                          "t_1 = t1\n"));

    // 保留命名空间 t1 / L1 必须被明确拒绝，返回空程序。
    mc::AstNode* badProgram = arena.make(mc::NodeKind::Program, 1, 1);
    badProgram->kids.push_back(makeVarDecl(arena, "t1", nullptr, 3, 5));
    badProgram->kids.push_back(makeVarDecl(arena, "L1", nullptr, 4, 5));

    mc::DiagnosticSink badDiags;
    mc::TacProgram badTac = mc::lower(*badProgram, badDiags);
    CHECK(badTac.quads.empty());
    CHECK_EQ(badDiags.errorCount(), static_cast<std::size_t>(2));
    CHECK_EQ(badDiags.all()[0].code, std::string(mc::codes::kTacLowering));
    CHECK_EQ(badDiags.all()[0].line, 3);
    CHECK_EQ(badDiags.all()[1].code, std::string(mc::codes::kTacLowering));
    CHECK_EQ(badDiags.all()[1].line, 4);
}

TEST(tac_lower_if_else_and_if_without_else) {
    // if (x > 0) { write(x); }
    // if (x > 0) { write(x); } else { write(-x); }
    mc::AstArena arena;
    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);

    mc::AstNode* cond1 = makeBinary(arena, ">", arena.make(mc::NodeKind::Ident, 1, 5, "x"),
                                    arena.make(mc::NodeKind::IntLit, 1, 9, "0"), 1, 7);
    mc::AstNode* then1 = arena.make(mc::NodeKind::Block, 1, 12);
    then1->kids.push_back(makeWrite(arena, arena.make(mc::NodeKind::Ident, 1, 20, "x"), 1, 14));
    program->kids.push_back(makeIf(arena, cond1, then1, nullptr, 1, 1));

    mc::AstNode* cond2 = makeBinary(arena, ">", arena.make(mc::NodeKind::Ident, 2, 5, "x"),
                                    arena.make(mc::NodeKind::IntLit, 2, 9, "0"), 2, 7);
    mc::AstNode* then2 = arena.make(mc::NodeKind::Block, 2, 12);
    then2->kids.push_back(makeWrite(arena, arena.make(mc::NodeKind::Ident, 2, 20, "x"), 2, 14));
    mc::AstNode* else2 = arena.make(mc::NodeKind::Block, 2, 30);
    else2->kids.push_back(
        makeWrite(arena, makeUnary(arena, "-", arena.make(mc::NodeKind::Ident, 2, 39, "x"), 2, 38), 2, 32));
    program->kids.push_back(makeIf(arena, cond2, then2, else2, 2, 1));

    mc::DiagnosticSink diags;
    mc::TacProgram tac = mc::lower(*program, diags);
    CHECK(!diags.hasErrors());
    CHECK(allJumpTargetsValid(tac));
    CHECK_EQ(mc::format(tac), std::string("t1 = x > 0\n"
                                          "ifFalse t1 goto L1\n"
                                          "write x\n"
                                          "L1:\n"
                                          "t2 = x > 0\n"
                                          "ifFalse t2 goto L2\n"
                                          "write x\n"
                                          "goto L3\n"
                                          "L2:\n"
                                          "t3 = -x\n"
                                          "write t3\n"
                                          "L3:\n"));
}

TEST(tac_lower_nested_while_and_if_else) {
    // while (i <= n) { if (i < 5) { sum = sum + i; } else { sum = sum - i; } i = i + 1; }
    mc::AstArena arena;
    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);

    mc::AstNode* loopCond = makeBinary(arena, "<=", arena.make(mc::NodeKind::Ident, 1, 8, "i"),
                                       arena.make(mc::NodeKind::Ident, 1, 13, "n"), 1, 10);
    mc::AstNode* loopBody = arena.make(mc::NodeKind::Block, 1, 16);

    mc::AstNode* ifCond = makeBinary(arena, "<", arena.make(mc::NodeKind::Ident, 2, 9, "i"),
                                     arena.make(mc::NodeKind::IntLit, 2, 13, "5"), 2, 11);
    mc::AstNode* thenBlock = arena.make(mc::NodeKind::Block, 2, 16);
    thenBlock->kids.push_back(makeAssign(arena, "sum",
                                         makeBinary(arena, "+", arena.make(mc::NodeKind::Ident, 3, 15, "sum"),
                                                    arena.make(mc::NodeKind::Ident, 3, 21, "i"), 3, 19),
                                         3, 9));
    mc::AstNode* elseBlock = arena.make(mc::NodeKind::Block, 4, 12);
    elseBlock->kids.push_back(makeAssign(arena, "sum",
                                         makeBinary(arena, "-", arena.make(mc::NodeKind::Ident, 5, 15, "sum"),
                                                    arena.make(mc::NodeKind::Ident, 5, 21, "i"), 5, 19),
                                         5, 9));
    loopBody->kids.push_back(makeIf(arena, ifCond, thenBlock, elseBlock, 2, 5));
    loopBody->kids.push_back(makeAssign(arena, "i",
                                        makeBinary(arena, "+", arena.make(mc::NodeKind::Ident, 6, 9, "i"),
                                                   arena.make(mc::NodeKind::IntLit, 6, 13, "1"), 6, 11),
                                        6, 5));

    program->kids.push_back(makeWhile(arena, loopCond, loopBody, 1, 1));

    mc::DiagnosticSink diags;
    mc::TacProgram tac = mc::lower(*program, diags);
    CHECK(!diags.hasErrors());
    CHECK(allJumpTargetsValid(tac));
    CHECK_EQ(mc::format(tac), std::string("L1:\n"
                                          "t1 = i <= n\n"
                                          "ifFalse t1 goto L4\n"
                                          "t2 = i < 5\n"
                                          "ifFalse t2 goto L2\n"
                                          "t3 = sum + i\n"
                                          "sum = t3\n"
                                          "goto L3\n"
                                          "L2:\n"
                                          "t4 = sum - i\n"
                                          "sum = t4\n"
                                          "L3:\n"
                                          "t5 = i + 1\n"
                                          "i = t5\n"
                                          "goto L1\n"
                                          "L4:\n"));
}

TEST(tac_lower_short_circuit_and_skips_rhs_div_zero) {
    // 1. 条件上下文：if (x != 0 && 10 / x > 1) { write(1); } else { write(0); }
    //    当 x == 0 时，t1 为 0，直接跳转 L3（else 分支），跳过 L1 处的 10 / x。
    mc::AstArena arena;
    {
        mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);
        mc::AstNode* lhs = makeBinary(arena, "!=", arena.make(mc::NodeKind::Ident, 1, 5, "x"),
                                      arena.make(mc::NodeKind::IntLit, 1, 10, "0"), 1, 7);
        mc::AstNode* div = makeBinary(arena, "/", arena.make(mc::NodeKind::IntLit, 1, 15, "10"),
                                      arena.make(mc::NodeKind::Ident, 1, 20, "x"), 1, 18);
        mc::AstNode* rhs = makeBinary(arena, ">", div, arena.make(mc::NodeKind::IntLit, 1, 24, "1"), 1, 22);
        mc::AstNode* cond = makeBinary(arena, "&&", lhs, rhs, 1, 12);

        mc::AstNode* thenStmt = makeWrite(arena, arena.make(mc::NodeKind::IntLit, 2, 11, "1"), 2, 5);
        mc::AstNode* elseStmt = makeWrite(arena, arena.make(mc::NodeKind::IntLit, 3, 11, "0"), 3, 5);
        program->kids.push_back(makeIf(arena, cond, thenStmt, elseStmt, 1, 1));

        mc::DiagnosticSink diags;
        mc::TacProgram tac = mc::lower(*program, diags);
        CHECK(!diags.hasErrors());
        CHECK(allJumpTargetsValid(tac));
        CHECK_EQ(mc::format(tac), std::string("t1 = x != 0\n"
                                              "if t1 goto L1\n"
                                              "goto L3\n"
                                              "L1:\n"
                                              "t2 = 10 / x\n"
                                              "t3 = t2 > 1\n"
                                              "if t3 goto L2\n"
                                              "goto L3\n"
                                              "L2:\n"
                                              "write 1\n"
                                              "goto L4\n"
                                              "L3:\n"
                                              "write 0\n"
                                              "L4:\n"));
    }

    // 2. 值上下文：y = (x != 0) && (10 / x > 1);
    //    同样走短路回填并物化为 0/1，x == 0 时跳过 L1 处的 10 / x。
    {
        mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);
        mc::AstNode* lhs = makeBinary(arena, "!=", arena.make(mc::NodeKind::Ident, 1, 6, "x"),
                                      arena.make(mc::NodeKind::IntLit, 1, 11, "0"), 1, 8);
        mc::AstNode* div = makeBinary(arena, "/", arena.make(mc::NodeKind::IntLit, 1, 18, "10"),
                                      arena.make(mc::NodeKind::Ident, 1, 23, "x"), 1, 21);
        mc::AstNode* rhs = makeBinary(arena, ">", div, arena.make(mc::NodeKind::IntLit, 1, 27, "1"), 1, 25);
        mc::AstNode* expr = makeBinary(arena, "&&", lhs, rhs, 1, 14);
        program->kids.push_back(makeAssign(arena, "y", expr, 1, 1));

        mc::DiagnosticSink diags;
        mc::TacProgram tac = mc::lower(*program, diags);
        CHECK(!diags.hasErrors());
        CHECK(allJumpTargetsValid(tac));
        CHECK_EQ(mc::format(tac), std::string("t1 = x != 0\n"
                                              "if t1 goto L1\n"
                                              "goto L3\n"
                                              "L1:\n"
                                              "t2 = 10 / x\n"
                                              "t3 = t2 > 1\n"
                                              "if t3 goto L2\n"
                                              "goto L3\n"
                                              "L2:\n"
                                              "t4 = 1\n"
                                              "goto L4\n"
                                              "L3:\n"
                                              "t4 = 0\n"
                                              "L4:\n"
                                              "y = t4\n"));
    }
}

TEST(tac_lower_short_circuit_or_skips_rhs_div_zero) {
    // if (x == 0 || 10 / x > 1) { write(1); }
    // 当 x == 0 时，t1 为 1，直接跳转 L2（then 分支），跳过 L1 处的 10 / x。
    mc::AstArena arena;
    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);

    mc::AstNode* lhs = makeBinary(arena, "==", arena.make(mc::NodeKind::Ident, 1, 5, "x"),
                                  arena.make(mc::NodeKind::IntLit, 1, 10, "0"), 1, 7);
    mc::AstNode* div = makeBinary(arena, "/", arena.make(mc::NodeKind::IntLit, 1, 15, "10"),
                                  arena.make(mc::NodeKind::Ident, 1, 20, "x"), 1, 18);
    mc::AstNode* rhs = makeBinary(arena, ">", div, arena.make(mc::NodeKind::IntLit, 1, 24, "1"), 1, 22);
    mc::AstNode* cond = makeBinary(arena, "||", lhs, rhs, 1, 12);

    mc::AstNode* thenStmt = makeWrite(arena, arena.make(mc::NodeKind::IntLit, 2, 11, "1"), 2, 5);
    program->kids.push_back(makeIf(arena, cond, thenStmt, nullptr, 1, 1));

    mc::DiagnosticSink diags;
    mc::TacProgram tac = mc::lower(*program, diags);
    CHECK(!diags.hasErrors());
    CHECK(allJumpTargetsValid(tac));
    CHECK_EQ(mc::format(tac), std::string("t1 = x == 0\n"
                                          "if t1 goto L2\n"
                                          "goto L1\n"
                                          "L1:\n"
                                          "t2 = 10 / x\n"
                                          "t3 = t2 > 1\n"
                                          "if t3 goto L2\n"
                                          "goto L3\n"
                                          "L2:\n"
                                          "write 1\n"
                                          "L3:\n"));
}

TEST(tac_lower_nested_logical_with_unary_neg) {
    // if ((a > 0 && b > 0) || -c > 0) { write(1); }
    mc::AstArena arena;
    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);

    mc::AstNode* gtA = makeBinary(arena, ">", arena.make(mc::NodeKind::Ident, 1, 6, "a"),
                                  arena.make(mc::NodeKind::IntLit, 1, 10, "0"), 1, 8);
    mc::AstNode* gtB = makeBinary(arena, ">", arena.make(mc::NodeKind::Ident, 1, 15, "b"),
                                  arena.make(mc::NodeKind::IntLit, 1, 19, "0"), 1, 17);
    mc::AstNode* land = makeBinary(arena, "&&", gtA, gtB, 1, 12);
    mc::AstNode* negC = makeUnary(arena, "-", arena.make(mc::NodeKind::Ident, 1, 26, "c"), 1, 25);
    mc::AstNode* gtNegC = makeBinary(arena, ">", negC, arena.make(mc::NodeKind::IntLit, 1, 30, "0"), 1, 28);
    mc::AstNode* lor = makeBinary(arena, "||", land, gtNegC, 1, 22);

    mc::AstNode* thenStmt = makeWrite(arena, arena.make(mc::NodeKind::IntLit, 2, 11, "1"), 2, 5);
    program->kids.push_back(makeIf(arena, lor, thenStmt, nullptr, 1, 1));

    mc::DiagnosticSink diags;
    mc::TacProgram tac = mc::lower(*program, diags);
    CHECK(!diags.hasErrors());
    CHECK(allJumpTargetsValid(tac));
    CHECK_EQ(mc::format(tac), std::string("t1 = a > 0\n"
                                          "if t1 goto L1\n"
                                          "goto L2\n"
                                          "L1:\n"
                                          "t2 = b > 0\n"
                                          "if t2 goto L3\n"
                                          "goto L2\n"
                                          "L2:\n"
                                          "t3 = -c\n"
                                          "t4 = t3 > 0\n"
                                          "if t4 goto L3\n"
                                          "goto L4\n"
                                          "L3:\n"
                                          "write 1\n"
                                          "L4:\n"));
}

TEST(tac_lower_rejects_invalid_ast_structures) {
    mc::AstArena arena;

    // 1. 缺少位置信息的根节点
    {
        mc::AstNode badRoot;
        badRoot.kind = mc::NodeKind::Program;
        mc::DiagnosticSink diags;
        mc::TacProgram tac = mc::lower(badRoot, diags);
        CHECK(tac.quads.empty());
        CHECK(diags.hasErrors());
        CHECK_EQ(diags.all()[0].code, std::string(mc::codes::kTacLowering));
    }

    // 2. read 参数非标识符 -> E2003
    {
        mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);
        mc::AstNode* readStmt = arena.make(mc::NodeKind::Read, 2, 1);
        readStmt->kids.push_back(arena.make(mc::NodeKind::IntLit, 2, 6, "123"));
        program->kids.push_back(readStmt);

        mc::DiagnosticSink diags;
        mc::TacProgram tac = mc::lower(*program, diags);
        CHECK(tac.quads.empty());
        CHECK(diags.hasErrors());
        CHECK_EQ(diags.all()[0].code, std::string(mc::codes::kReadNotIdent));
        CHECK_EQ(diags.all()[0].line, 2);
        CHECK_EQ(diags.all()[0].column, 6);
    }

    // 3. Assign 左值不是 Ident -> E2004
    {
        mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);
        mc::AstNode* assign = arena.make(mc::NodeKind::Assign, 5, 1);
        assign->kids.push_back(arena.make(mc::NodeKind::IntLit, 5, 1, "1"));
        assign->kids.push_back(arena.make(mc::NodeKind::IntLit, 5, 5, "2"));
        program->kids.push_back(assign);

        mc::DiagnosticSink diags;
        mc::TacProgram tac = mc::lower(*program, diags);
        CHECK(tac.quads.empty());
        CHECK(diags.hasErrors());
        CHECK_EQ(diags.all()[0].code, std::string(mc::codes::kTacLowering));
        CHECK_EQ(diags.all()[0].line, 5);
    }

    // 4. 非 Program 根节点 -> E2004
    {
        mc::AstNode* expr = arena.make(mc::NodeKind::IntLit, 1, 1, "7");
        mc::DiagnosticSink diags;
        mc::TacProgram tac = mc::lower(*expr, diags);
        CHECK(tac.quads.empty());
        CHECK(diags.hasErrors());
        CHECK_EQ(diags.all()[0].code, std::string(mc::codes::kTacLowering));
    }

    // 5. VarDecl 缺少固定占位槽位（kids 为空）-> E2004
    {
        mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);
        program->kids.push_back(arena.make(mc::NodeKind::VarDecl, 6, 1, "x"));
        mc::DiagnosticSink diags;
        mc::TacProgram tac = mc::lower(*program, diags);
        CHECK(tac.quads.empty());
        CHECK(diags.hasErrors());
        CHECK_EQ(diags.all()[0].code, std::string(mc::codes::kTacLowering));
        CHECK_EQ(diags.all()[0].line, 6);
    }

    // 6. If 缺少固定 3 槽位 -> E2004
    {
        mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);
        mc::AstNode* badIf = arena.make(mc::NodeKind::If, 7, 1);
        badIf->kids.push_back(arena.make(mc::NodeKind::Ident, 7, 5, "x"));
        badIf->kids.push_back(arena.make(mc::NodeKind::Block, 7, 8));
        program->kids.push_back(badIf);
        mc::DiagnosticSink diags;
        mc::TacProgram tac = mc::lower(*program, diags);
        CHECK(tac.quads.empty());
        CHECK(diags.hasErrors());
        CHECK_EQ(diags.all()[0].code, std::string(mc::codes::kTacLowering));
        CHECK_EQ(diags.all()[0].line, 7);
    }

    // 7. 未知二元运算符 -> E2004
    {
        mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);
        program->kids.push_back(makeWrite(arena,
                                          makeBinary(arena, "%", arena.make(mc::NodeKind::Ident, 8, 7, "a"),
                                                     arena.make(mc::NodeKind::IntLit, 8, 11, "2"), 8, 9),
                                          8, 1));
        mc::DiagnosticSink diags;
        mc::TacProgram tac = mc::lower(*program, diags);
        CHECK(tac.quads.empty());
        CHECK(diags.hasErrors());
        CHECK_EQ(diags.all()[0].code, std::string(mc::codes::kTacLowering));
        CHECK_EQ(diags.all()[0].line, 8);
    }
}
