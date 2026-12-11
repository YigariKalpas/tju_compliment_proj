#include "front/ast_arena.h"

#include <utility>

namespace mc {

AstNode* AstArena::make(NodeKind kind, int line, int col, std::string name) {
    nodes_.push_back(AstNode{});
    AstNode& node = nodes_.back();
    node.kind = kind;
    node.line = line;
    node.col = col;
    node.name = std::move(name);
    return &node;
}

}  // namespace mc
