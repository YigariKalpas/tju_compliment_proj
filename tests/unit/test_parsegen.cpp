#include "front/scanner.h"
#include "lexgen/lexgen_internal.h"
#include "parsegen/parsegen.h"
#include "parsegen/table.h"
#include "tinytest.h"

#include <filesystem>
#include <fstream>
#include <iterator>

namespace {
using namespace mc::parsegen;
namespace fs = std::filesystem;
using mc::front::ActionKind;
using mc::front::ParserTables;

std::string contents(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    CHECK(stream.is_open());
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

AugmentedGrammar grammar_from(const std::string& text) {
    mc::DiagnosticSink diags;
    return augment(read_grammar(text, diags).value());
}

TableResult make_table(const AugmentedGrammar& aug) {
    auto lr = build_lr1(aug, compute_first(aug.grammar));
    return build_table(aug, merge_lalr(lr));
}

// 用一个只维护状态栈的测试驱动，单独核对表的行为，不依赖 AST 和语义分析。
bool accepts(const ParserTables& table, std::vector<std::string> tokens,
             std::vector<std::size_t>* reductions = nullptr) {
    tokens.push_back("$");
    std::vector<std::size_t> stack{0};
    std::size_t pos = 0;
    for (int step = 0; step < 10000; ++step) {
        const auto& row = table.rows.at(stack.back());
        const auto it = row.action.find(tokens.at(pos));
        if (it == row.action.end())
            return false;
        const auto action = it->second;
        if (action.kind == ActionKind::Accept)
            return pos == tokens.size() - 1;
        if (action.kind == ActionKind::Shift) {
            stack.push_back(action.index);
            ++pos;
            continue;
        }
        const auto& p = table.rules.at(action.index);
        if (reductions)
            reductions->push_back(action.index);
        CHECK(stack.size() > p.rhs.size());
        stack.resize(stack.size() - p.rhs.size());
        stack.push_back(table.rows.at(stack.back()).goTo.at(p.lhs));
    }
    CHECK(false);
    return false;
}

TEST(parsegen_first_stops_at_first_non_nullable_symbol) {
    const auto aug = grammar_from("%start S\n%token a b c d\nS : A B c d ; A : a | ; B : b | ;");
    const auto& g = aug.grammar;
    const auto first = compute_first(g);
    CHECK_EQ(format_first(g, g.start, first[g.start]), "FIRST S' a b c");
    CHECK(!first_suffix(first, g.productions[0], 1).nullable);
    CHECK(first_suffix(first, g.productions[0], 4).nullable);
    const auto cycle = grammar_from("%start S\nS : A ; A : S ;");
    const auto sets = compute_first(cycle.grammar);
    CHECK(sets[0].tokens.empty());
    CHECK(!sets[0].nullable);
}

TEST(parsegen_nullable_changes_acceptance_and_lookahead) {
    auto fixed = make_table(grammar_from("%start S\n%token a b\nS : A b ; A : a | ;"));
    auto optional = make_table(grammar_from("%start S\n%token a b\nS : A B ; A : a | ; B : b | ;"));
    CHECK(fixed.valid());
    CHECK(optional.valid());
    CHECK_EQ(fixed.tables.rows.size(), 5u);
    CHECK_EQ(fixed.tables.rows[0].action.count("$"), 0u);
    CHECK_EQ(action_text(optional.tables.rows[0].action.at("$")), "r2");
    CHECK(!accepts(fixed.tables, {}));
    CHECK(accepts(optional.tables, {}));
    CHECK(!accepts(fixed.tables, {"a"}));
    CHECK(accepts(optional.tables, {"a"}));
    CHECK(accepts(fixed.tables, {"b"}));
    CHECK(accepts(fixed.tables, {"a", "b"}));
    CHECK(!accepts(fixed.tables, {"b", "b"}));
}

TEST(parsegen_merge_can_introduce_reduce_reduce_conflicts) {
    const auto aug =
        grammar_from("%start S\n%token a b c d e\nS : a A d | b A e | a B e | b B d ; A : c ; B : c ;");
    auto lr = build_lr1(aug, compute_first(aug.grammar));
    CHECK_EQ(lr.size(), 14u);
    CHECK(build_table(aug, lr).valid());
    const auto result = build_table(aug, merge_lalr(lr));
    CHECK(!result.valid());
    CHECK_EQ(result.tables.rows.size(), 13u);
    CHECK_EQ(result.conflicts.size(), 2u);
    CHECK_EQ(result.conflicts.at(0).token, "d");
    CHECK_EQ(result.conflicts.at(1).token, "e");
    CHECK(!make_table(grammar_from("%start E\n%token id else\nE : E else E | id ;")).valid());
}

TEST(parsegen_generated_table_matches_spec_and_accepts_demo) {
    const auto root = fs::u8path(MC_SOURCE_DIR);
    const auto dir = fs::u8path(MC_BUILD_DIR) / fs::u8path("语法表 回归");
    fs::create_directories(dir);
    mc::DiagnosticSink diags;
    const auto path = (root / "specs/mini-c.y").u8string();
    CHECK(generate(path, dir.u8string(), diags));
    CHECK(!diags.hasErrors());
    CHECK(contents(dir / "parser.gen.cpp") == contents(root / "gen/parser.gen.cpp"));
    const auto& table = mc::front::parser_tables();
    CHECK_EQ(table.rows.size(), 84u);
    CHECK_EQ(table.rules.size(), 41u);

    // 用词法模块的名称映射核对全部 26 个终结符，包括运算符和关键字。
    const auto grammar = read_grammar_file(path, diags).value();
    std::map<int, std::string> names;
    for (const auto& symbol : grammar.symbols) {
        if (!symbol.terminal)
            continue;
        bool known = false;
        int kind = mc::lexgen::token_kind_of(symbol.name, &known);
        if (!known)
            kind = mc::lexgen::keyword_kind_of(symbol.name, &known);
        CHECK(known);
        CHECK(names.emplace(kind, symbol.name).second);
    }
    CHECK_EQ(names.size(), 26u);
    const auto source = contents(root / "samples/demo.mc");
    auto scanner = mc::make_scanner(source, diags);
    std::vector<std::string> tokens;
    for (auto t = scanner->next(); t.kind != mc::TokenKind::Eof; t = scanner->next())
        tokens.push_back(names.at(static_cast<int>(t.kind)));
    CHECK(!diags.hasErrors());
    CHECK(accepts(table, tokens));
    CHECK(!accepts(table, {"int", "IDENT"}));
    CHECK(!accepts(table, {"IDENT", "ASSIGN", "IDENT", "LT", "NUMBER", "LT", "NUMBER", "SEMI"}));
    std::vector<std::size_t> reductions;
    CHECK(accepts(table,
                  {"if", "LPAREN", "IDENT", "RPAREN", "if", "LPAREN", "IDENT", "RPAREN", "LBRACE", "RBRACE",
                   "else", "LBRACE", "RBRACE"},
                  &reductions));
    std::vector<std::size_t> branches;
    for (auto id : reductions)
        if (table.rules.at(id).lhs == "IfStmt")
            branches.push_back(id);
    CHECK_EQ(branches.size(), 2u);
    CHECK_EQ(branches.at(0), 15u);
    CHECK_EQ(branches.at(1), 14u);
}

TEST(parsegen_table_overload_rejects_tokens_not_declared_in_lex) {
    const auto dir = fs::u8path(MC_BUILD_DIR) / "table_validation";
    fs::create_directories(dir);
    mc::DiagnosticSink diags;
    mc::lexgen::LexSpec spec;
    CHECK(mc::lexgen::parse_spec("%keyword int\nIDENT [a-z]+\n", spec, diags));
    mc::TokenTable tokens;
    CHECK(mc::lexgen::build_token_table(spec, tokens, diags));
    CHECK(!diags.hasErrors());

    const auto bad_grammar = dir / "bad.y";
    {
        std::ofstream out(bad_grammar, std::ios::binary);
        out << "%start S\n%token IDENT NOPE\nS : IDENT ;\n";
    }
    const auto output_path = dir / "parser.gen.cpp";
    {
        std::ofstream out(output_path, std::ios::binary);
        out << "old parser";
    }
    mc::DiagnosticSink bad_diags;
    CHECK(!generate(bad_grammar.u8string(), dir.u8string(), tokens, bad_diags));
    CHECK(bad_diags.hasErrors());
    CHECK_EQ(bad_diags.all().front().code, std::string("E9001"));
    CHECK_EQ(bad_diags.all().front().line, 2);
    CHECK_EQ(bad_diags.all().front().column, 14);
    CHECK_EQ(contents(output_path), std::string("old parser"));

    const auto good_grammar = dir / "good.y";
    {
        std::ofstream out(good_grammar, std::ios::binary);
        out << "%start S\n%token IDENT\nS : IDENT ;\n";
    }
    mc::DiagnosticSink good_diags;
    CHECK(generate(good_grammar.u8string(), dir.u8string(), tokens, good_diags));
    CHECK(!good_diags.hasErrors());
    CHECK(contents(output_path).find("parser_tables") != std::string::npos);
}

TEST(parsegen_conflicts_preserve_existing_output_and_fail_without_diagnostic_space) {
    const auto dir = fs::u8path(MC_BUILD_DIR) / "conflict_test";
    fs::create_directories(dir);
    const auto path = dir / "parser.gen.cpp";
    std::ofstream(path) << "unchanged";
    const auto spec = std::string(MC_SOURCE_DIR) + "/tests/fixtures/lr/shift-conflict.y";
    mc::DiagnosticSink diags;
    CHECK(!generate(spec, dir.u8string(), diags));
    CHECK_EQ(diags.errorCount(), 1u);
    CHECK(diags.all().at(0).message.find("PLUS") != std::string::npos);
    CHECK_EQ(diags.all().at(0).line, 3);
    mc::DiagnosticSink full(0);
    CHECK(!generate(spec, dir.u8string(), full));
    CHECK_EQ(contents(path), "unchanged");
    CHECK(!generate(std::string(MC_SOURCE_DIR) + "/tests/fixtures/lr/nullable.y", path.u8string(), diags));
    CHECK(!generate((dir / "missing.y").u8string(), dir.u8string(), diags));
    CHECK_EQ(diags.errorCount(), 3u);
}
}  // namespace
