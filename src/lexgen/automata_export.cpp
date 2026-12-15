#include "lexgen/automata.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "lexgen/lexgen_internal.h"
#include "viz/dot.h"

namespace mc::lexgen {
namespace {

struct EdgeAggregate {
    EdgeAggregate() : chars(256) {}

    bool epsilon = false;
    BitSet chars;
};

std::string byte_text(std::size_t byte) {
    switch (byte) {
    case '\n':
        return "\\n";
    case '\r':
        return "\\r";
    case '\t':
        return "\\t";
    case '-':
        // 字面量连字符若直接写成 '-'，会和区间分隔符混淆：[-!0] 与 [!-0] 会画成同一条
        // [!-0] 边。用十六进制形式保留字符集含义。
        return "\\x2D";
    case ']':
        return "\\x5D";
    case '^':
        return "\\x5E";
    case '\\':
        return "\\x5C";
    default:
        break;
    }
    if (byte >= 32 && byte <= 126)
        return std::string(1, static_cast<char>(byte));
    char buffer[8];
    std::snprintf(buffer, sizeof(buffer), "\\x%02X", static_cast<unsigned>(byte));
    return std::string(buffer);
}

std::string charset_label(const BitSet& chars) {
    const std::vector<std::size_t> symbols = chars.toList();
    std::string out = "[";
    for (std::size_t i = 0; i < symbols.size();) {
        std::size_t j = i;
        while (j + 1 < symbols.size() && symbols[j + 1] == symbols[j] + 1)
            ++j;
        if (j - i + 1 >= 3) {
            out += byte_text(symbols[i]);
            out += '-';
            out += byte_text(symbols[j]);
        } else {
            for (std::size_t k = i; k <= j; ++k)
                out += byte_text(symbols[k]);
        }
        i = j + 1;
    }
    out += "]";
    return out;
}

std::string accept_label(const LexSpec& spec, const std::set<std::string>& skips, int rule) {
    if (rule < 0 || rule >= static_cast<int>(spec.rules.size()))
        return "";
    const std::string& token = spec.rules[static_cast<std::size_t>(rule)].token;
    return token + (skips.count(token) != 0 ? "（skip）" : "");
}

std::set<std::string> skip_set(const LexSpec& spec) {
    return std::set<std::string>(spec.skips.begin(), spec.skips.end());
}

viz::DotGraph make_nfa_graph(const LexSpec& spec, const Nfa& nfa) {
    const std::set<std::string> skips = skip_set(spec);
    viz::DotGraph graph;
    graph.name = "nfa";

    for (std::size_t i = 0; i < nfa.edges.size(); ++i) {
        const std::string id = "N" + std::to_string(i);
        const std::string accept = accept_label(spec, skips, nfa.acceptRule[i]);
        std::string label = id;
        if (static_cast<int>(i) == nfa.start)
            label += "\n（初态）";
        if (!accept.empty())
            label += "\n接受: " + accept;
        graph.nodes.push_back({id, label, !accept.empty()});
    }

    for (std::size_t from = 0; from < nfa.edges.size(); ++from) {
        std::map<int, EdgeAggregate> targets;
        for (const NfaEdge& edge : nfa.edges[from]) {
            EdgeAggregate& aggregate = targets[edge.to];
            if (edge.epsilon)
                aggregate.epsilon = true;
            else
                aggregate.chars |= edge.chars;
        }
        for (const auto& entry : targets) {
            std::string label;
            if (entry.second.epsilon) {
                label = "ε";
                if (!entry.second.chars.empty())
                    label += " | " + charset_label(entry.second.chars);
            } else {
                label = charset_label(entry.second.chars);
            }
            graph.edges.push_back({"N" + std::to_string(from), "N" + std::to_string(entry.first), label});
        }
    }
    return graph;
}

viz::DotGraph make_dfa_graph(const LexSpec& spec, const Dfa& dfa, const std::string& graph_name,
                             const std::string& prefix) {
    const std::set<std::string> skips = skip_set(spec);
    viz::DotGraph graph;
    graph.name = graph_name;

    for (std::size_t i = 0; i < dfa.states.size(); ++i) {
        const std::string id = prefix + std::to_string(i);
        const std::string accept = accept_label(spec, skips, dfa.states[i].acceptRule);
        std::string label = id;
        if (static_cast<int>(i) == dfa.start)
            label += "\n（初态）";
        if (!accept.empty())
            label += "\n接受: " + accept;
        graph.nodes.push_back({id, label, !accept.empty()});
    }

    for (std::size_t from = 0; from < dfa.states.size(); ++from) {
        std::map<int, BitSet> targets;
        for (std::size_t symbol = 0; symbol < 256; ++symbol) {
            const int target = dfa.states[from].trans[symbol];
            if (target < 0)
                continue;
            auto inserted = targets.try_emplace(target, 256);
            inserted.first->second.add(symbol);
        }
        for (const auto& entry : targets) {
            graph.edges.push_back({prefix + std::to_string(from), prefix + std::to_string(entry.first),
                                   charset_label(entry.second)});
        }
    }
    return graph;
}

bool write_dot_file(const std::filesystem::path& path, const std::string& text, DiagnosticSink& diags) {
    const std::string display = path.u8string();
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        diags.error(codes::kGeneratorInput, "无法写入自动机图: " + display, 0, 0);
        return false;
    }
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!output.good()) {
        diags.error(codes::kGeneratorInput, "写出自动机图失败: " + display, 0, 0);
        return false;
    }
    return true;
}

}  // namespace

std::optional<AutomataGraphs> build_automata_graphs(const std::string& specPath, DiagnosticSink& diags) {
    CompiledLex compiled;
    if (!compile_spec(specPath, diags, compiled))
        return std::nullopt;

    AutomataGraphs graphs;
    graphs.nfaStates = static_cast<int>(compiled.nfa.edges.size());
    graphs.dfaStates = static_cast<int>(compiled.dfa.states.size());
    graphs.minStates = static_cast<int>(compiled.minDfa.states.size());
    graphs.nfaDot = viz::to_dot(make_nfa_graph(compiled.spec, compiled.nfa));
    graphs.dfaDot = viz::to_dot(make_dfa_graph(compiled.spec, compiled.dfa, "dfa", "D"));
    graphs.minDot = viz::to_dot(make_dfa_graph(compiled.spec, compiled.minDfa, "min", "M"));
    return graphs;
}

bool write_automata_graphs(const std::string& specPath, const std::string& outDir, DiagnosticSink& diags,
                           AutomataGraphs* graphs) {
    const std::optional<AutomataGraphs> built = build_automata_graphs(specPath, diags);
    if (!built)
        return false;

    const std::filesystem::path directory = std::filesystem::u8path(outDir);
    if (!write_dot_file(directory / "nfa.dot", built->nfaDot, diags) ||
        !write_dot_file(directory / "dfa.dot", built->dfaDot, diags) ||
        !write_dot_file(directory / "min.dot", built->minDot, diags)) {
        return false;
    }
    if (graphs != nullptr)
        *graphs = *built;
    return true;
}

}  // namespace mc::lexgen
