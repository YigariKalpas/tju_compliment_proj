// 图导出（D 线）：NFA / DFA / 最小化 DFA / LR(0) 项集 / AST 都先转成 DotGraph 再统一转文本，
// 避免每个模块各自拼 DOT 字符串（拼错时排查成本高，且中文字体容易漏）。
#pragma once

#include <string>
#include <vector>

namespace mc::viz {

struct DotNode {
    std::string id;
    std::string label;
    bool doubleCircle = false;  // 接受状态：DFA 终态、NFA 接受态
};

struct DotEdge {
    std::string from;
    std::string to;
    std::string label;  // 空 = 不写 label
};

struct DotGraph {
    std::string name = "G";
    std::vector<DotNode> nodes;
    std::vector<DotEdge> edges;
};

// 输出 digraph 文本。约定：一律 fontname="Microsoft YaHei"（否则中文标签可能出方块，
// 见 docs/环境配置与验证.md §4.3）；label 内的 " 与 \ 会被转义，换行写成 \n。
// 生成结果可直接喂 `dot -Tsvg file.dot -o file.svg`。
std::string to_dot(const DotGraph& graph);

}  // namespace mc::viz
