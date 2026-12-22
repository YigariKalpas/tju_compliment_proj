#include "tinytest.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "front/parser.h"
#include "front/parser_tables.h"
#include "front/sema.h"
#include "ir/interp.h"
#include "ir/tac.h"

namespace {
mc::AstNode* parsed(const std::string& source, mc::AstArena& arena) {
    mc::DiagnosticSink diags;
    const auto result = mc::parse(source, diags, arena);
    CHECK(result.ok);
    CHECK(result.root != nullptr);
    CHECK(!diags.hasErrors());
    if (!result.root)
        throw tt::Failure{"parse failed: " + source};
    // 所有实际节点均有位置，跳过约定的可选 nullptr。
    std::vector<const mc::AstNode*> pending{result.root};
    while (!pending.empty()) {
        const auto* node = pending.back();
        pending.pop_back();
        CHECK(mc::has_location(*node));
        for (const auto* kid : node->kids)
            if (kid)
                pending.push_back(kid);
    }
    return result.root;
}
std::string read(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    CHECK(in.is_open());
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
}  // namespace

TEST(parser_empty_program_and_blocks) {
    mc::AstArena arena;
    auto* root = parsed("", arena);
    CHECK(root->kind == mc::NodeKind::Program);
    CHECK(root->kids.empty());
    CHECK_EQ(root->line, 1);
    CHECK_EQ(root->col, 1);
    root = parsed("// comment\n{} { }", arena);
    CHECK_EQ(root->kids.size(), 2u);
    for (auto* child : root->kids) {
        CHECK(child->kind == mc::NodeKind::Block);
        CHECK(child->kids.empty());
    }
}

TEST(parser_ast_dump_and_optional_slots) {
    mc::AstArena arena;
    const auto* root = parsed("int x;\nx = -5;\nif (x) write(x);", arena);
    CHECK_EQ(root->kids[0]->kids.size(), 1u);
    CHECK(root->kids[0]->kids[0] == nullptr);
    CHECK_EQ(root->kids[2]->kids.size(), 3u);
    CHECK(root->kids[2]->kids[2] == nullptr);
    CHECK_EQ(mc::dump(*root), std::string("Program (1:1)\n"
                                          "  VarDecl x (1:1)\n"
                                          "  Assign (2:1)\n"
                                          "    Ident x (2:1)\n"
                                          "    Unary - (2:5)\n"
                                          "      IntLit 5 (2:6)\n"
                                          "  If (3:1)\n"
                                          "    Ident x (3:5)\n"
                                          "    Write (3:8)\n"
                                          "      Ident x (3:14)\n"));
}

TEST(parser_initializers_lists_and_five_statement_forms) {
    mc::AstArena arena;
    auto* root = parsed("int x=1; x=x+1; read(x); write(x); while(x<4){x=x+1;} if(x){}else{}", arena);
    CHECK_EQ(root->kids.size(), 6u);
    CHECK(root->kids[0]->kind == mc::NodeKind::VarDecl);
    CHECK_EQ(root->kids[0]->kids.size(), 1u);
    CHECK_EQ(root->kids[0]->kids[0]->name, std::string("1"));
    CHECK(root->kids[1]->kind == mc::NodeKind::Assign);
    CHECK(root->kids[2]->kind == mc::NodeKind::Read);
    CHECK(root->kids[3]->kind == mc::NodeKind::Write);
    CHECK(root->kids[4]->kind == mc::NodeKind::While);
    CHECK(root->kids[4]->kids[1]->kind == mc::NodeKind::Block);
    CHECK(root->kids[5]->kind == mc::NodeKind::If);
    CHECK(root->kids[5]->kids[2] != nullptr);
}

TEST(parser_precedence_associativity_and_parentheses) {
    mc::AstArena arena;
    const auto expr = [&](const std::string& text) {
        return parsed("write(" + text + ");", arena)->kids[0]->kids[0];
    };
    auto* n = expr("1+2*3");
    CHECK_EQ(n->name, std::string("+"));
    CHECK_EQ(n->kids[1]->name, std::string("*"));
    n = expr("8-3-1");
    CHECK_EQ(n->name, std::string("-"));
    CHECK_EQ(n->kids[0]->name, std::string("-"));
    n = expr("8/2/2");
    CHECK_EQ(n->name, std::string("/"));
    CHECK_EQ(n->kids[0]->name, std::string("/"));
    n = expr("1||2&&3<4+5*6");
    CHECK_EQ(n->name, std::string("||"));
    CHECK_EQ(n->kids[1]->name, std::string("&&"));
    CHECK_EQ(n->kids[1]->kids[1]->name, std::string("<"));
    CHECK_EQ(n->kids[1]->kids[1]->kids[1]->name, std::string("+"));
    n = expr("-(1+2)*3");
    CHECK_EQ(n->name, std::string("*"));
    CHECK(n->kids[0]->kind == mc::NodeKind::Unary);
    CHECK_EQ(n->kids[0]->kids[0]->name, std::string("+"));
}

TEST(parser_all_relational_operators) {
    for (const std::string op : {"<", ">", "<=", ">=", "==", "!="}) {
        mc::AstArena arena;
        auto* n = parsed("write(1" + op + "2);", arena)->kids[0]->kids[0];
        CHECK(n->kind == mc::NodeKind::Binary);
        CHECK_EQ(n->name, op);
    }
}

TEST(parser_else_binds_to_nearest_if) {
    mc::AstArena arena;
    auto* outer = parsed("if(1) if(2) write(3); else write(4);", arena)->kids[0];
    CHECK(outer->kids[2] == nullptr);
    auto* inner = outer->kids[1];
    CHECK(inner->kind == mc::NodeKind::If);
    CHECK(inner->kids[2] != nullptr);
    CHECK_EQ(inner->kids[2]->kids[0]->name, std::string("4"));
    outer = parsed("if(1){if(2)write(3);}else write(4);", arena)->kids[0];
    CHECK(outer->kids[2] != nullptr);
    CHECK(outer->kids[1]->kids[0]->kids[2] == nullptr);
}

TEST(parser_positions_preserve_crlf_tabs_and_unary_shape) {
    mc::AstArena arena;
    auto* root = parsed("int x;\r\n\twrite(-5);", arena);
    auto* write = root->kids[1];
    CHECK_EQ(write->line, 2);
    CHECK_EQ(write->col, 2);
    auto* unary = write->kids[0];
    CHECK(unary->kind == mc::NodeKind::Unary);
    CHECK_EQ(unary->col, 8);
    CHECK_EQ(unary->kids[0]->col, 9);
    CHECK_EQ(unary->kids[0]->name, std::string("5"));
}

TEST(parser_syntax_errors_have_codes_positions_and_no_root) {
    struct Case {
        const char* source;
        const char* code;
        int line;
        int col;
    };
    const Case cases[] = {
        {"int x", "E3002", 1, 6},          {"write(1);\n}", "E3001", 2, 1}, {"write();", "E3001", 1, 7},
        {"if(1){", "E3002", 1, 7},         {"read(1);", "E3001", 1, 6},     {"int x = ;", "E3001", 1, 9},
        {"write(1<2<3);", "E3001", 1, 10},
    };
    for (const auto& c : cases) {
        mc::DiagnosticSink diags;
        mc::AstArena arena;
        const auto result = mc::parse(c.source, diags, arena);
        CHECK(!result.ok);
        CHECK(result.root == nullptr);
        CHECK_EQ(diags.errorCount(), 1u);
        CHECK_EQ(diags.all().front().code, std::string(c.code));
        CHECK_EQ(diags.all().front().line, c.line);
        CHECK_EQ(diags.all().front().column, c.col);
        CHECK(diags.all().front().message.find("期望") != std::string::npos);
    }
}

TEST(parser_lexical_errors_and_full_diagnostic_sink_stop_parsing) {
    for (const std::string source : {"@", "int x;@", "int x; 中文", "write(1); @"}) {
        mc::DiagnosticSink diags;
        mc::AstArena arena;
        const auto result = mc::parse(source, diags, arena);
        CHECK(!result.ok);
        CHECK(result.root == nullptr);
        CHECK(arena.empty());
        CHECK(diags.hasErrors());
        CHECK(diags.all().front().code == "E1001" || diags.all().front().code == "E1004");
    }
    mc::DiagnosticSink disabled(0);
    mc::AstArena arena;
    CHECK(!mc::parse("@", disabled, arena).ok);
    CHECK(disabled.overflowed());
    mc::DiagnosticSink syntax_disabled(0);
    CHECK(!mc::parse("write();", syntax_disabled, arena).ok);
    CHECK(syntax_disabled.overflowed());
}

TEST(parser_keeps_overflow_literal_text_for_sema) {
    mc::DiagnosticSink diags;
    mc::AstArena arena;
    const auto result = mc::parse("write(2147483648);", diags, arena);
    CHECK(result.ok);
    CHECK_EQ(diags.warningCount(), 1u);
    CHECK_EQ(result.root->kids[0]->kids[0]->name, std::string("2147483648"));
}

TEST(parser_calls_are_independent_and_do_not_reset_caller_arena) {
    mc::AstArena arena;
    mc::DiagnosticSink diags;
    auto* old = parsed("int old;", arena);
    CHECK(!mc::parse("int ;", diags, arena).ok);
    diags.clear();
    auto result = mc::parse("int fresh;", diags, arena);
    CHECK(result.ok);
    CHECK_EQ(old->kids[0]->name, std::string("old"));
    CHECK_EQ(result.root->kids[0]->name, std::string("fresh"));
}

TEST(parser_handles_long_statement_sequences_without_recursive_driver) {
    mc::AstArena arena;
    std::string source;
    for (int i = 0; i < 2000; ++i)
        source += "write(" + std::to_string(i) + ");";
    auto* root = parsed(source, arena);
    CHECK_EQ(root->kids.size(), 2000u);
    CHECK_EQ(root->kids.front()->kids[0]->name, std::string("0"));
    CHECK_EQ(root->kids.back()->kids[0]->name, std::string("1999"));
}

TEST(parser_real_source_sema_tac_and_sequential_execution) {
    const std::string source = "int x; read(x); x=x*2+1; write(x);";
    mc::AstArena arena;
    auto* root = parsed(source, arena);
    mc::DiagnosticSink diags;
    mc::check(*root, diags);
    CHECK(!diags.hasErrors());
    auto tac = mc::lower(*root, diags);
    CHECK(!diags.hasErrors());
    CHECK_EQ(mc::format(tac), std::string("read x\nt1 = x * 2\nt2 = t1 + 1\nx = t2\nwrite x\n"));
    std::istringstream in("3");
    std::ostringstream out;
    CHECK_EQ(mc::interpret(tac, in, out), 0);
    CHECK_EQ(out.str(), std::string("7\n"));
}

TEST(parser_demo_connects_to_sema_and_control_flow_tac) {
    mc::AstArena arena;
    auto* root = parsed(read(std::filesystem::u8path(MC_SOURCE_DIR) / "samples/demo.mc"), arena);
    mc::DiagnosticSink diags;
    mc::check(*root, diags);
    CHECK(!diags.hasErrors());
    auto tac = mc::lower(*root, diags);
    CHECK(!diags.hasErrors());
    CHECK(!tac.quads.empty());
}

TEST(parser_source_sema_errors_stay_in_sema_stage) {
    for (const std::string source : {"write(x);", "int x; int x;"}) {
        mc::AstArena arena;
        auto* root = parsed(source, arena);
        mc::DiagnosticSink diags;
        mc::check(*root, diags);
        CHECK(diags.hasErrors());
    }
}
