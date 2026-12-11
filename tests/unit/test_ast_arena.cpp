#include "tinytest.h"

#include <string>

#include "front/ast_arena.h"

TEST(ast_arena_allocates_stable_nodes) {
    mc::AstArena arena;
    mc::AstNode* program = arena.make(mc::NodeKind::Program, 1, 1);
    mc::AstNode* decl = arena.make(mc::NodeKind::VarDecl, 2, 3, "n");
    CHECK_EQ(arena.size(), static_cast<std::size_t>(2));
    CHECK(program != decl);
    CHECK_EQ(static_cast<int>(decl->kind), static_cast<int>(mc::NodeKind::VarDecl));
    CHECK_EQ(decl->name, std::string("n"));
    CHECK_EQ(decl->line, 2);

    // 批量分配后已有指针仍然有效（deque 不搬动元素）。
    for (int i = 0; i < 1000; ++i) {
        arena.make(mc::NodeKind::IntLit, 1, 1, "1");
    }
    CHECK_EQ(program->line, 1);
    CHECK_EQ(decl->name, std::string("n"));
}

TEST(ast_arena_links_children) {
    mc::AstArena arena;
    mc::AstNode* parent = arena.make(mc::NodeKind::Binary, 1, 1, "+");
    parent->kids.push_back(arena.make(mc::NodeKind::IntLit, 1, 1, "1"));
    parent->kids.push_back(arena.make(mc::NodeKind::IntLit, 1, 5, "2"));

    CHECK_EQ(parent->kids.size(), static_cast<std::size_t>(2));
    CHECK_EQ(parent->kids[1]->name, std::string("2"));
}
