#include "front/ast.h"

namespace mc {

const char* to_string(NodeKind kind) {
    switch (kind) {
    case NodeKind::Program:
        return "Program";
    case NodeKind::Block:
        return "Block";
    case NodeKind::VarDecl:
        return "VarDecl";
    case NodeKind::Assign:
        return "Assign";
    case NodeKind::If:
        return "If";
    case NodeKind::While:
        return "While";
    case NodeKind::Read:
        return "Read";
    case NodeKind::Write:
        return "Write";
    case NodeKind::Binary:
        return "Binary";
    case NodeKind::Unary:
        return "Unary";
    case NodeKind::Ident:
        return "Ident";
    case NodeKind::IntLit:
        return "IntLit";
    }
    return "<?>";
}

bool has_location(const AstNode& node) {
    return node.line >= 1 && node.col >= 1;
}

namespace {

void dump_impl(const AstNode& node, int indent, std::string& out) {
    out.append(static_cast<std::size_t>(indent), ' ');
    out += to_string(node.kind);
    if (!node.name.empty()) {
        out += ' ';
        out += node.name;
    }
    out += " (" + std::to_string(node.line) + ":" + std::to_string(node.col) + ")\n";
    for (const AstNode* kid : node.kids) {
        if (kid != nullptr)
            dump_impl(*kid, indent + 2, out);
    }
}

}  // namespace

std::string dump(const AstNode& node, int indent) {
    std::string out;
    dump_impl(node, indent, out);
    return out;
}

}  // namespace mc
