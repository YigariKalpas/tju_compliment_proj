#include "parsegen/lr.h"
#include "tinytest.h"

#include <stdexcept>
#include <string>

namespace {
using namespace mc::parsegen;

Grammar fixture(const std::string& name) {
    mc::DiagnosticSink diags;
    const auto input =
        read_grammar_file(std::string(MC_SOURCE_DIR) + "/tests/fixtures/lr/" + name + ".y", diags);
    CHECK(input.has_value());
    CHECK(!diags.hasErrors());
    return input.value();
}

TEST(lr_augment_keeps_input_numbering_and_locations) {
    const auto source = fixture("nullable");
    const auto result = augment(source);
    const auto& g = result.grammar;
    CHECK_EQ(source.symbols.size(), 4u);
    CHECK_EQ(source.productions.size(), 3u);
    CHECK_EQ(source.start, 2u);
    CHECK_EQ(g.symbols.size(), 6u);
    CHECK_EQ(g.productions.size(), 4u);
    CHECK_EQ(result.eof, 4u);
    CHECK_EQ(g.symbols[result.eof].name, "$");
    CHECK(g.symbols[result.eof].terminal);
    CHECK_EQ(g.start, 5u);
    CHECK(!g.symbols[g.start].terminal);
    CHECK_EQ(g.symbols[g.start].name, "S'");
    CHECK_EQ(result.startRule, 3u);
    const auto& rule = g.productions.at(result.startRule);
    CHECK_EQ(rule.lhs, g.start);
    CHECK_EQ(rule.rhs.size(), 1u);
    CHECK_EQ(rule.rhs.at(0), source.start);
    CHECK_EQ(rule.location.line, 0);
    CHECK_EQ(rule.rhsLocations.at(0).line, source.symbols[source.start].location.line);
    CHECK(g.productions[2].rhs.empty());
    CHECK_EQ(g.productions[2].location.line, 4);
    CHECK_EQ(format_item(g, {result.startRule, 0, result.eof}), "S' -> . S, $");
    CHECK_EQ(format_item(g, {result.startRule, 1, result.eof}), "S' -> S ., $");
}

TEST(lr_real_grammar_uses_its_declared_start) {
    mc::DiagnosticSink diags;
    auto source = read_grammar_file(std::string(MC_SOURCE_DIR) + "/specs/mini-c.y", diags);
    const auto result = augment(source.value());
    CHECK_EQ(result.eof, 43u);
    CHECK_EQ(result.startRule, 41u);
    CHECK_EQ(format_item(result.grammar, {result.startRule, 0, result.eof}), "Program' -> . Program, $");
}

TEST(lr_first_distinguishes_empty_set_empty_word_and_named_token) {
    mc::DiagnosticSink diags;
    const auto source = read_grammar("%start S\n%token epsilon\nS : epsilon | ;", diags);
    const auto& g = source.value();
    CHECK_EQ(format_first(g, g.start, {}), "FIRST S");
    CHECK_EQ(format_first(g, g.start, {{}, true}), "FIRST S ε");
    CHECK_EQ(format_first(g, g.start, {{0}, true}), "FIRST S epsilon ε");
}

TEST(lr_items_keep_distinct_lookaheads_and_dot_positions) {
    const auto result = augment(fixture("suffix"));
    const auto& g = result.grammar;
    // 同一条空产生式在 b 和 EOF 上分别归约，完整 LR(1) 项不能提前合并。
    const ItemSet items{{2, 0, 1}, {2, 0, result.eof}, {2, 0, 1}, {1, 0, 1}, {1, 1, 1}};
    CHECK_EQ(items.size(), 4u);
    CHECK_EQ(format_item(g, {2, 0, 1}), "A -> ., b");
    CHECK_EQ(format_item(g, {2, 0, result.eof}), "A -> ., $");
    CHECK_EQ(format_item(g, {0, 1, result.eof}), "S -> A . B, $");
    CHECK_THROW(format_item(g, {2, 1, result.eof}), std::out_of_range);
    CHECK_THROW(format_item(g, {0, 0, g.start}), std::invalid_argument);
    CHECK_THROW(format_first(g, 2, {{g.start}, false}), std::invalid_argument);
}

TEST(lr_first_initializes_terminals_including_augmented_eof) {
    const auto aug = augment(fixture("nullable"));
    const auto first = initial_first(aug.grammar);
    CHECK_EQ(first.size(), aug.grammar.symbols.size());
    for (SymbolId id = 0; id < first.size(); ++id) {
        CHECK(!first[id].nullable);
        if (aug.grammar.symbols[id].terminal)
            CHECK(first[id].tokens == std::set<SymbolId>{id});
        else
            CHECK(first[id].tokens.empty());
    }
    CHECK_EQ(format_first(aug.grammar, aug.eof, first[aug.eof]), "FIRST $ $");
}

TEST(lr_first_tracks_token_and_nullable_changes_separately) {
    FirstSet first;
    CHECK(!first.include({}));
    CHECK(first.include({{1}, false}));
    CHECK(!first.include({{1}, false}));
    // 只新增 ε 也要触发下一轮；后续的非空候选式不能抹掉它。
    CHECK(first.include({{}, true}));
    CHECK(!first.include({{}, true}));
    CHECK(first.include({{0, 1}, false}));
    CHECK(first.nullable);
    CHECK_EQ(first.tokens.size(), 2u);
    CHECK(!first.include({{0, 1}, true}));
}

TEST(lr_all_hand_examples_are_readable) {
    for (const auto* name : {"nullable", "suffix", "merge", "cycle", "shift-conflict", "reduce-conflict",
                             "prefix", "only-empty", "no-base"}) {
        const auto source = fixture(name);
        const auto result = augment(source);
        CHECK_EQ(result.grammar.productions.at(result.startRule).rhs.at(0), source.start);
    }
}
}  // namespace
