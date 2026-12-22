#include "tinytest.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "common/token_table.h"
#include "lexgen/lexgen.h"
#include "lexgen/lexgen_internal.h"

namespace {

std::string read_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    CHECK(input.is_open());
    return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
}

std::string source_path(const std::string& relative) {
    return std::string(MC_SOURCE_DIR) + "/" + relative;
}

std::string build_path(const std::string& relative) {
    return std::string(MC_BUILD_DIR) + "/" + relative;
}

bool build_from_text(const std::string& text, mc::TokenTable& table, mc::DiagnosticSink& diags) {
    mc::lexgen::LexSpec spec;
    if (!mc::lexgen::parse_spec(text, spec, diags))
        return false;
    return mc::lexgen::build_token_table(spec, table, diags);
}

void expect_error(const std::string& text, int line, int column) {
    mc::TokenTable table;
    mc::DiagnosticSink diags;
    CHECK(!build_from_text(text, table, diags));
    CHECK(diags.hasErrors());
    CHECK_EQ(diags.all().front().code, std::string("E9001"));
    CHECK_EQ(diags.all().front().line, line);
    CHECK_EQ(diags.all().front().column, column);
    CHECK(!diags.all().front().message.empty());
}

}  // namespace

TEST(token_table_mini_c_builtin_mapping_is_stable) {
    const std::string text = read_file(std::filesystem::u8path(source_path("specs/mini-c.lex")));
    mc::TokenTable table;
    mc::DiagnosticSink diags;
    CHECK(build_from_text(text, table, diags));
    CHECK(!diags.hasErrors());
    CHECK_EQ(table.entries.size(), static_cast<std::size_t>(26));

    const mc::TokenEntry* plain = table.find("PLUS");
    CHECK(plain != nullptr);
    if (plain != nullptr) {
        CHECK_EQ(plain->id, 15);
        CHECK_EQ(plain->display, std::string("+"));
        CHECK(!plain->keyword);
    }
    const mc::TokenEntry* keyword = table.find("write");
    CHECK(keyword != nullptr);
    if (keyword != nullptr) {
        CHECK_EQ(keyword->id, 5);
        CHECK_EQ(keyword->display, std::string("write"));
        CHECK(keyword->keyword);
    }
    const mc::TokenEntry* semi = table.find("SEMI");
    CHECK(semi != nullptr);
    if (semi != nullptr) {
        CHECK_EQ(semi->id, 25);
        CHECK_EQ(semi->display, std::string(";"));
    }
    CHECK(table.find("WS") == nullptr);
    CHECK(table.find("COMMENT") == nullptr);
    CHECK(table.find("Eof") == nullptr);
    CHECK(table.find("Error") == nullptr);
    CHECK(table.find("$") == nullptr);
    for (int id = 0; id < mc::kBuiltinTokenCount - 2; ++id) {
        const mc::BuiltinTokenInfo* builtin = mc::builtin_token_by_id(id);
        CHECK(builtin != nullptr);
        if (builtin != nullptr) {
            CHECK_EQ(builtin->id, id);
            CHECK(builtin->declarable);
            const mc::TokenEntry* entry = table.find_by_id(id);
            CHECK(entry != nullptr);
            if (entry != nullptr) {
                CHECK_EQ(entry->display, std::string(builtin->display));
                CHECK_EQ(entry->keyword, builtin->keyword);
            }
        }
    }
}

TEST(token_table_custom_ids_follow_source_line_column_order) {
    const std::string percent_first =
        "%keyword int\nIDENT [A-Za-z_][A-Za-z0-9_]*\nPERCENT %\n%keyword times\n";
    mc::TokenTable table;
    mc::DiagnosticSink diags;
    CHECK(build_from_text(percent_first, table, diags));
    CHECK(!diags.hasErrors());
    const mc::TokenEntry* percent = table.find("PERCENT");
    const mc::TokenEntry* times = table.find("times");
    CHECK(percent != nullptr && times != nullptr);
    if (percent != nullptr && times != nullptr) {
        CHECK_EQ(percent->id, 28);
        CHECK_EQ(times->id, 29);
        CHECK(!percent->keyword);
        CHECK(times->keyword);
        CHECK_EQ(percent->display, std::string("PERCENT"));
        CHECK_EQ(times->display, std::string("times"));
    }

    const std::string keyword_first =
        "%keyword int\n%keyword times\nIDENT [A-Za-z_][A-Za-z0-9_]*\nPERCENT %\n";
    mc::TokenTable reversed;
    mc::DiagnosticSink reversed_diags;
    CHECK(build_from_text(keyword_first, reversed, reversed_diags));
    CHECK(!reversed_diags.hasErrors());
    const mc::TokenEntry* reversed_percent = reversed.find("PERCENT");
    const mc::TokenEntry* reversed_times = reversed.find("times");
    CHECK(reversed_percent != nullptr && reversed_times != nullptr);
    if (reversed_percent != nullptr && reversed_times != nullptr) {
        CHECK_EQ(reversed_percent->id, 29);
        CHECK_EQ(reversed_times->id, 28);
    }
}

TEST(token_table_builtin_subset_only_exposes_declared_names) {
    const std::string text = "%keyword int\n%skip WS\nIDENT [a-z]+\nWS [ \\t\\r\\n]+\n";
    mc::TokenTable table;
    mc::DiagnosticSink diags;
    CHECK(build_from_text(text, table, diags));
    CHECK(!diags.hasErrors());
    CHECK_EQ(table.entries.size(), static_cast<std::size_t>(2));
    const mc::TokenEntry* int_token = table.find("int");
    const mc::TokenEntry* ident = table.find("IDENT");
    CHECK(int_token != nullptr && ident != nullptr);
    if (int_token != nullptr && ident != nullptr) {
        CHECK_EQ(int_token->id, 0);
        CHECK_EQ(ident->id, 6);
    }
    CHECK(table.find("PLUS") == nullptr);
    CHECK(table.find("WS") == nullptr);
}

TEST(token_table_reports_declaration_errors_with_locations) {
    expect_error("IDENT [a-z]+\nIDENT [A-Z]+", 2, 1);
    expect_error("%keyword int int", 1, 14);
    expect_error("IDENT [a-z]+\ntimes [0-9]+\n%keyword times", 3, 10);
    expect_error("Eof [a-z]+", 1, 1);
    expect_error("%keyword 1bad", 1, 10);
    expect_error("%skip NOPE\nIDENT [a-z]+", 1, 7);
    expect_error("int [a-z]+", 1, 1);
    expect_error("%keyword int\n%keyword int\n", 2, 10);
}

TEST(token_table_custom_generation_is_deterministic_and_uses_safe_enum_names) {
    const std::filesystem::path root = std::filesystem::u8path(build_path("tmp_custom_tokens"));
    const std::filesystem::path first = root / "first";
    const std::filesystem::path second = root / "second";
    std::filesystem::create_directories(first);
    std::filesystem::create_directories(second);
    const std::filesystem::path lex_path = root / "rules.lex";
    {
        std::ofstream output(lex_path, std::ios::binary);
        output << "%keyword int\n%skip WS\nIDENT [A-Za-z_][A-Za-z0-9_]*\nPERCENT %\n%keyword times\n"
               << "WS [ \\t\\r\\n]+\n";
    }
    mc::DiagnosticSink diags;
    CHECK(mc::lexgen::generate(lex_path.u8string(), first.u8string(), diags));
    CHECK(!diags.hasErrors());
    mc::DiagnosticSink second_diags;
    CHECK(mc::lexgen::generate(lex_path.u8string(), second.u8string(), second_diags));
    CHECK(!second_diags.hasErrors());

    const std::string kinds = read_file(first / "token_kinds.gen.h");
    CHECK(kinds.find("    Custom28,\n") != std::string::npos);
    CHECK(kinds.find("    Custom29,\n") != std::string::npos);
    const std::string table = read_file(first / "token_table.gen.cpp");
    CHECK(table.find("{\"PERCENT\", 28, false}") != std::string::npos);
    CHECK(table.find("{\"times\", 29, true}") != std::string::npos);
    CHECK_EQ(read_file(first / "lexer.gen.cpp"), read_file(second / "lexer.gen.cpp"));
    CHECK_EQ(read_file(first / "token_kinds.gen.h"), read_file(second / "token_kinds.gen.h"));
    CHECK_EQ(read_file(first / "token_table.gen.cpp"), read_file(second / "token_table.gen.cpp"));
}
