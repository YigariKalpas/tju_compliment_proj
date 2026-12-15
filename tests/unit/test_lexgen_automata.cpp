#include "tinytest.h"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "lexgen/automata.h"
#include "lexgen/lexgen_internal.h"

namespace {

std::string read_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
}

std::string source_path(const std::string& relative) {
    return std::string(MC_SOURCE_DIR) + "/" + relative;
}

std::string build_path(const std::string& relative) {
    return std::string(MC_BUILD_DIR) + "/" + relative;
}

std::size_t count_substring(const std::string& text, const std::string& needle) {
    std::size_t count = 0;
    for (std::size_t pos = 0; (pos = text.find(needle, pos)) != std::string::npos; pos += needle.size())
        ++count;
    return count;
}

// to_dot() 每个节点占一行且带 [label=...]；边行一定含 " -> "，不会误计节点默认样式行。
std::size_t count_node_lines(const std::string& dot) {
    std::size_t count = 0;
    std::size_t start = 0;
    while (start <= dot.size()) {
        const std::size_t end = dot.find('\n', start);
        const std::string line =
            dot.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (line.find("[label=") != std::string::npos && line.find(" -> ") == std::string::npos)
            ++count;
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    return count;
}

struct ExpectedCounts {
    int nfaStates = 0;
    int dfaStates = 0;
    int minStates = 0;
    int nfaAccept = 0;
    int dfaAccept = 0;
    int minAccept = 0;
};

ExpectedCounts compute_expected(const std::string& spec_path) {
    const std::string text = read_file(std::filesystem::u8path(spec_path));
    mc::DiagnosticSink diags;
    mc::lexgen::LexSpec spec;
    CHECK(mc::lexgen::parse_spec(text, spec, diags));

    std::vector<std::unique_ptr<mc::lexgen::ReNode>> regexes;
    regexes.reserve(spec.rules.size());
    for (const mc::lexgen::LexRule& rule : spec.rules) {
        auto regex = mc::lexgen::parse_regex(rule.pattern, rule.line, diags);
        CHECK(regex != nullptr);
        if (regex != nullptr)
            regexes.push_back(std::move(regex));
    }

    const mc::lexgen::Nfa nfa = mc::lexgen::build_nfa(regexes);
    const mc::lexgen::Dfa dfa = mc::lexgen::subset_construct(nfa);
    const mc::lexgen::Dfa min_dfa = mc::lexgen::minimize(dfa);

    ExpectedCounts expected;
    expected.nfaStates = static_cast<int>(nfa.edges.size());
    expected.dfaStates = static_cast<int>(dfa.states.size());
    expected.minStates = static_cast<int>(min_dfa.states.size());
    for (int rule : nfa.acceptRule)
        expected.nfaAccept += rule >= 0 ? 1 : 0;
    for (const mc::lexgen::DfaState& state : dfa.states)
        expected.dfaAccept += state.acceptRule >= 0 ? 1 : 0;
    for (const mc::lexgen::DfaState& state : min_dfa.states)
        expected.minAccept += state.acceptRule >= 0 ? 1 : 0;
    return expected;
}

}  // namespace

TEST(lexgen_automata_graphs_match_compiled_counts) {
    const std::string spec_path = source_path("specs/mini-c.lex");
    mc::DiagnosticSink diags;
    const std::optional<mc::lexgen::AutomataGraphs> graphs =
        mc::lexgen::build_automata_graphs(spec_path, diags);
    CHECK(graphs.has_value());
    CHECK(!diags.hasErrors());
    if (!graphs)
        return;

    const ExpectedCounts expected = compute_expected(spec_path);
    CHECK(graphs->nfaStates > 0);
    CHECK(graphs->dfaStates > 0);
    CHECK(graphs->minStates > 0);
    CHECK(graphs->minStates <= graphs->dfaStates);
    // gen/lexer.gen.cpp 的 kStateCount 必须与最小化 DFA 状态数一致。
    CHECK_EQ(graphs->minStates, 26);
    CHECK_EQ(graphs->nfaStates, expected.nfaStates);
    CHECK_EQ(graphs->dfaStates, expected.dfaStates);
    CHECK_EQ(graphs->minStates, expected.minStates);

    CHECK(graphs->nfaDot.find("digraph \"nfa\" {") != std::string::npos);
    CHECK(graphs->dfaDot.find("digraph \"dfa\" {") != std::string::npos);
    CHECK(graphs->minDot.find("digraph \"min\" {") != std::string::npos);
    CHECK_EQ(count_node_lines(graphs->nfaDot), static_cast<std::size_t>(graphs->nfaStates));
    CHECK_EQ(count_node_lines(graphs->dfaDot), static_cast<std::size_t>(graphs->dfaStates));
    CHECK_EQ(count_node_lines(graphs->minDot), static_cast<std::size_t>(graphs->minStates));
    CHECK_EQ(count_substring(graphs->nfaDot, "shape=doublecircle"),
             static_cast<std::size_t>(expected.nfaAccept));
    CHECK_EQ(count_substring(graphs->dfaDot, "shape=doublecircle"),
             static_cast<std::size_t>(expected.dfaAccept));
    CHECK_EQ(count_substring(graphs->minDot, "shape=doublecircle"),
             static_cast<std::size_t>(expected.minAccept));

    CHECK(graphs->nfaDot.find("（初态）") != std::string::npos);
    CHECK(graphs->dfaDot.find("（初态）") != std::string::npos);
    CHECK(graphs->minDot.find("（初态）") != std::string::npos);
    CHECK(graphs->nfaDot.find("接受: IDENT") != std::string::npos);
    CHECK(graphs->dfaDot.find("接受: IDENT") != std::string::npos);
    CHECK(graphs->minDot.find("接受: NUMBER") != std::string::npos);
    CHECK(graphs->minDot.find("接受: WS（skip）") != std::string::npos);
    CHECK(graphs->nfaDot.find("ε") != std::string::npos);
    CHECK(graphs->nfaDot.find("A-Z") != std::string::npos);
    CHECK(graphs->dfaDot.find("0-9") != std::string::npos);
}

TEST(lexgen_automata_writes_dot_files) {
    const std::string out_dir = build_path("tmp_lexgen_graphs");
    std::filesystem::create_directories(std::filesystem::u8path(out_dir));

    mc::DiagnosticSink diags;
    mc::lexgen::AutomataGraphs graphs;
    CHECK(mc::lexgen::write_automata_graphs(source_path("specs/mini-c.lex"), out_dir, diags, &graphs));
    CHECK(!diags.hasErrors());
    CHECK_EQ(read_file(std::filesystem::u8path(out_dir) / "nfa.dot"), graphs.nfaDot);
    CHECK_EQ(read_file(std::filesystem::u8path(out_dir) / "dfa.dot"), graphs.dfaDot);
    CHECK_EQ(read_file(std::filesystem::u8path(out_dir) / "min.dot"), graphs.minDot);
    CHECK_EQ(count_node_lines(graphs.nfaDot), static_cast<std::size_t>(graphs.nfaStates));
    CHECK_EQ(count_node_lines(graphs.dfaDot), static_cast<std::size_t>(graphs.dfaStates));
    CHECK_EQ(count_node_lines(graphs.minDot), static_cast<std::size_t>(graphs.minStates));
}

TEST(lexgen_automata_distinguishes_literal_hyphen_from_range) {
    const std::string literal_path = build_path("tmp_automata_literal_hyphen.lex");
    const std::string range_path = build_path("tmp_automata_range_hyphen.lex");
    {
        std::ofstream out(std::filesystem::u8path(literal_path), std::ios::binary);
        out << "IDENT [-!0]\n";
    }
    {
        std::ofstream out(std::filesystem::u8path(range_path), std::ios::binary);
        out << "IDENT [!-0]\n";
    }

    mc::DiagnosticSink diags;
    const std::optional<mc::lexgen::AutomataGraphs> literal_graphs =
        mc::lexgen::build_automata_graphs(literal_path, diags);
    const std::optional<mc::lexgen::AutomataGraphs> range_graphs =
        mc::lexgen::build_automata_graphs(range_path, diags);
    CHECK(literal_graphs.has_value());
    CHECK(range_graphs.has_value());
    CHECK(!diags.hasErrors());
    if (!literal_graphs || !range_graphs)
        return;

    CHECK(literal_graphs->nfaDot != range_graphs->nfaDot);
    CHECK(literal_graphs->dfaDot != range_graphs->dfaDot);
    CHECK(literal_graphs->minDot != range_graphs->minDot);
    CHECK(literal_graphs->dfaDot.find("\\\\x2D") != std::string::npos);
    CHECK(range_graphs->dfaDot.find("!-0") != std::string::npos);
    CHECK(literal_graphs->dfaDot.find("!-0") == std::string::npos);

    mc::DiagnosticSink compiled_diags;
    mc::lexgen::CompiledLex literal_compiled;
    mc::lexgen::CompiledLex range_compiled;
    CHECK(mc::lexgen::compile_spec(literal_path, compiled_diags, literal_compiled));
    CHECK(mc::lexgen::compile_spec(range_path, compiled_diags, range_compiled));
    const std::size_t plus = static_cast<unsigned char>('+');
    CHECK_EQ(literal_compiled.dfa.states[0].trans[plus], -1);
    CHECK(range_compiled.dfa.states[0].trans[plus] >= 0);
}

TEST(lexgen_automata_reports_bad_spec) {
    const std::string path = build_path("tmp_bad_graph.lex");
    {
        std::ofstream out(std::filesystem::u8path(path), std::ios::binary);
        out << "IDENT [A-Za-z\n";
    }
    mc::DiagnosticSink diags;
    const std::optional<mc::lexgen::AutomataGraphs> graphs = mc::lexgen::build_automata_graphs(path, diags);
    CHECK(!graphs.has_value());
    CHECK(diags.hasErrors());
    CHECK_EQ(diags.all().front().code, std::string("E9001"));
}

TEST(lexgen_automata_reports_write_failure) {
    const std::filesystem::path missing = std::filesystem::u8path(build_path("tmp_no_such_automata_dir"));
    std::filesystem::remove_all(missing);
    mc::DiagnosticSink diags;
    CHECK(!mc::lexgen::write_automata_graphs(source_path("specs/mini-c.lex"), missing.u8string(), diags));
    CHECK(diags.hasErrors());
    CHECK_EQ(diags.all().front().code, std::string("E9001"));
}
