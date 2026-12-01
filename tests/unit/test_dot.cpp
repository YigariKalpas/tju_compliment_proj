#include "tinytest.h"

#include <string>

#include "viz/dot.h"

TEST(dot_output_is_valid_digraph) {
    mc::viz::DotGraph graph;
    graph.name = "dfa";
    graph.nodes.push_back({"s0", "起点"});
    graph.nodes.push_back({"s1", "接受", true});
    graph.edges.push_back({"s0", "s1", "a"});

    const std::string dot = mc::viz::to_dot(graph);

    CHECK(dot.find("digraph \"dfa\" {") != std::string::npos);
    CHECK(dot.find("\"s0\" [label=\"起点\"]") != std::string::npos);
    CHECK(dot.find("shape=doublecircle") != std::string::npos);  // 接受状态
    CHECK(dot.find("\"s0\" -> \"s1\" [label=\"a\"]") != std::string::npos);
    CHECK(dot.size() >= 2 && dot[dot.size() - 1] == '\n');
}

TEST(dot_sets_chinese_font_and_escapes) {
    // 中文标签必须指定字体，否则出图可能变方块（docs/环境配置与验证.md §4.3）。
    mc::viz::DotGraph graph;
    graph.name = "g";
    graph.nodes.push_back({"n0", "含 \"引号\" 与 \\ 反斜杠"});

    const std::string dot = mc::viz::to_dot(graph);

    CHECK(dot.find("fontname=\"Microsoft YaHei\"") != std::string::npos);
    CHECK(dot.find("\\\"引号\\\"") != std::string::npos);  // 引号被转义
    CHECK(dot.find("\\\\ 反斜杠") != std::string::npos);   // 反斜杠被转义
}

TEST(dot_empty_label_omits_edge_label) {
    mc::viz::DotGraph graph;
    graph.edges.push_back({"a", "b", ""});
    const std::string dot = mc::viz::to_dot(graph);
    CHECK(dot.find("\"a\" -> \"b\";") != std::string::npos);
}
