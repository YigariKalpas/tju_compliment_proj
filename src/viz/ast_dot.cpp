#include "viz/ast_dot.h"

namespace mc::viz {

DotGraph ast_graph(const AstNode& root) {
    DotGraph graph;
    graph.name = "ast";
    std::vector<const AstNode*> nodes{&root};
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const auto& node = *nodes[i];
        const auto id = "n" + std::to_string(i);
        std::string label = to_string(node.kind);
        if (!node.name.empty())
            label += " " + node.name;
        label += "\n" + std::to_string(node.line) + ":" + std::to_string(node.col);
        graph.nodes.push_back({id, label});
        for (std::size_t slot = 0; slot < node.kids.size(); ++slot) {
            const auto* child = node.kids[slot];
            if (!child)
                continue;
            graph.edges.push_back({id, "n" + std::to_string(nodes.size()), std::to_string(slot + 1)});
            nodes.push_back(child);
        }
    }
    return graph;
}

}  // namespace mc::viz
