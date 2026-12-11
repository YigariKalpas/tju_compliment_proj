#include "tinytest.h"

#include <string>

#include "front/ast.h"
#include "front/ast_arena.h"

TEST(ast_node_kind_names_are_stable) {
    CHECK_EQ(std::string(mc::to_string(mc::NodeKind::Program)), std::string("Program"));
    CHECK_EQ(std::string(mc::to_string(mc::NodeKind::If)), std::string("If"));
    CHECK_EQ(std::string(mc::to_string(mc::NodeKind::Binary)), std::string("Binary"));
}

TEST(ast_location_is_mandatory) {
    // README §6：没有位置信息的节点不允许进树。
    mc::AstNode node;
    node.kind = mc::NodeKind::Assign;
    node.line = 3;
    node.col = 7;
    CHECK(mc::has_location(node));

    node.line = 0;
    CHECK(!mc::has_location(node));
    node.line = 3;
    node.col = 0;
    CHECK(!mc::has_location(node));
}

TEST(ast_node_shape_matches_contract) {
    mc::AstNode parent;
    parent.kind = mc::NodeKind::Binary;
    parent.line = 1;
    parent.col = 1;
    parent.name = "+";

    mc::AstNode left;
    left.kind = mc::NodeKind::IntLit;
    left.line = 1;
    left.col = 1;
    left.name = "1";
    mc::AstNode right;
    right.kind = mc::NodeKind::IntLit;
    right.line = 1;
    right.col = 5;
    right.name = "2";

    parent.kids.push_back(&left);
    parent.kids.push_back(&right);

    CHECK_EQ(parent.kids.size(), static_cast<std::size_t>(2));
    CHECK_EQ(parent.name, std::string("+"));
    CHECK_EQ(parent.kids[1]->name, std::string("2"));
}

TEST(ast_dump_is_indented_tree) {
    mc::AstArena arena;
    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);
    mc::AstNode* binary = arena.make(mc::NodeKind::Binary, 1, 1, "+");
    binary->kids.push_back(arena.make(mc::NodeKind::IntLit, 1, 1, "1"));
    binary->kids.push_back(arena.make(mc::NodeKind::IntLit, 1, 5, "2"));
    program->kids.push_back(binary);

    CHECK_EQ(mc::dump(*program), std::string("Program (1:1)\n"
                                             "  Binary + (1:1)\n"
                                             "    IntLit 1 (1:1)\n"
                                             "    IntLit 2 (1:5)\n"));
}
