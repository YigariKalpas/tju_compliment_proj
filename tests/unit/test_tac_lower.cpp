// 顺序语句 AST → TAC 单元测试（Issue #8）：使用 AstArena 手工构造带行列号的 AST，
// 独立于语法生成器验证声明、初始化、赋值、嵌套算术、一元负号、read/write 与错误诊断契约。
#include "tinytest.h"

#include <string>

#include "common/diagnostic.h"
#include "front/ast.h"
#include "front/ast_arena.h"
#include "ir/tac.h"

namespace {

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

TEST(tac_lower_rejects_phase1_out_of_scope_nodes) {
    // 第一阶段范围外的 If、While、关系/逻辑运算符给出明确诊断并返回空程序（不抛异常）。
    mc::AstArena arena;

    {
        mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);
        mc::AstNode* ifNode = arena.make(mc::NodeKind::If, 2, 1);
        ifNode->kids.push_back(arena.make(mc::NodeKind::Ident, 2, 5, "x"));
        ifNode->kids.push_back(arena.make(mc::NodeKind::Block, 2, 8));
        ifNode->kids.push_back(nullptr);
        program->kids.push_back(ifNode);

        mc::DiagnosticSink diags;
        mc::TacProgram tac = mc::lower(*program, diags);
        CHECK(tac.quads.empty());
        CHECK(diags.hasErrors());
        CHECK_EQ(diags.all()[0].code, std::string(mc::codes::kTacLowering));
        CHECK_EQ(diags.all()[0].line, 2);
    }

    {
        mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);
        mc::AstNode* whileNode = arena.make(mc::NodeKind::While, 3, 1);
        whileNode->kids.push_back(arena.make(mc::NodeKind::Ident, 3, 8, "x"));
        whileNode->kids.push_back(arena.make(mc::NodeKind::Block, 3, 11));
        program->kids.push_back(whileNode);

        mc::DiagnosticSink diags;
        mc::TacProgram tac = mc::lower(*program, diags);
        CHECK(tac.quads.empty());
        CHECK(diags.hasErrors());
        CHECK_EQ(diags.all()[0].code, std::string(mc::codes::kTacLowering));
        CHECK_EQ(diags.all()[0].line, 3);
    }

    {
        mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);
        mc::AstNode* writeStmt = arena.make(mc::NodeKind::Write, 4, 1);
        writeStmt->kids.push_back(makeBinary(arena, "&&", arena.make(mc::NodeKind::Ident, 4, 7, "a"),
                                             arena.make(mc::NodeKind::Ident, 4, 12, "b"), 4, 9));
        program->kids.push_back(writeStmt);

        mc::DiagnosticSink diags;
        mc::TacProgram tac = mc::lower(*program, diags);
        CHECK(tac.quads.empty());
        CHECK(diags.hasErrors());
        CHECK_EQ(diags.all()[0].code, std::string(mc::codes::kTacLowering));
        CHECK_EQ(diags.all()[0].line, 4);
    }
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
}
