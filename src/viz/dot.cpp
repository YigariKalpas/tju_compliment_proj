#include "viz/dot.h"

#include <string_view>

namespace mc::viz {
namespace {

// DOT 字符串内的转义：反斜杠、双引号、换行（换行必须变字面 \n，否则 DOT 语法错）。
std::string escape(std::string_view text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (char c : text) {
        switch (c) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            break;
        default:
            out += c;
            break;
        }
    }
    return out;
}

}  // namespace

std::string to_dot(const DotGraph& graph) {
    std::string out;
    out += "digraph \"" + escape(graph.name) + "\" {\n";
    out += "  graph [rankdir=LR, fontname=\"Microsoft YaHei\"];\n";
    out += "  node [shape=circle, fontname=\"Microsoft YaHei\"];\n";
    out += "  edge [fontname=\"Microsoft YaHei\"];\n";

    for (const DotNode& node : graph.nodes) {
        out += "  \"" + escape(node.id) + "\" [label=\"" + escape(node.label) + "\"";
        if (node.doubleCircle)
            out += ", shape=doublecircle";
        out += "];\n";
    }
    for (const DotEdge& edge : graph.edges) {
        out += "  \"" + escape(edge.from) + "\" -> \"" + escape(edge.to) + "\"";
        if (!edge.label.empty())
            out += " [label=\"" + escape(edge.label) + "\"]";
        out += ";\n";
    }
    out += "}\n";
    return out;
}

}  // namespace mc::viz
