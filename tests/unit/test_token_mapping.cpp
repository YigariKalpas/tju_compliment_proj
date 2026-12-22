#include "tinytest.h"
#include <set>
#include <string>

#include "front/parser_tables.h"
#include "front/token.h"
#include "lexgen/lexgen_internal.h"

TEST(token_mapping_covers_every_mini_c_terminal_and_preserves_display) {
    const char* names[] = {"int",    "if",     "else",   "while",  "read",  "write", "IDENT",
                           "NUMBER", "ASSIGN", "EQ",     "NE",     "LT",    "LE",    "GT",
                           "GE",     "PLUS",   "MINUS",  "STAR",   "SLASH", "LAND",  "LOR",
                           "LPAREN", "RPAREN", "LBRACE", "RBRACE", "SEMI"};
    const char* displays[] = {"int", "if", "else", "while", "read", "write", "IDENT", "NUMBER", "=",
                              "==",  "!=", "<",    "<=",    ">",    ">=",    "+",     "-",      "*",
                              "/",   "&&", "||",   "(",     ")",    "{",     "}",     ";"};
    std::set<std::string> columns;
    for (const auto& row : mc::front::parser_tables().rows)
        for (const auto& entry : row.action)
            columns.insert(entry.first);
    CHECK_EQ(columns.size(), 27u);
    for (int i = 0; i < 26; ++i) {
        const auto kind = static_cast<mc::TokenKind>(i);
        CHECK_EQ(std::string(mc::grammar_name(kind)), std::string(names[i]));
        CHECK_EQ(std::string(mc::to_string(kind)), std::string(displays[i]));
        CHECK(mc::token_kind_by_name(names[i]) == kind);
        CHECK(columns.count(names[i]) == 1);
        bool known = false;
        const int actual = i < 6 ? mc::lexgen::keyword_kind_of(names[i], &known)
                                 : mc::lexgen::token_kind_of(names[i], &known);
        CHECK(known);
        CHECK_EQ(actual, i);
    }
}

TEST(token_mapping_eof_error_skip_and_unknown_names) {
    CHECK_EQ(std::string(mc::grammar_name(mc::TokenKind::Eof)), std::string("$"));
    CHECK(mc::token_kind_by_name("$") == mc::TokenKind::Eof);
    CHECK(mc::grammar_name(mc::TokenKind::Error) == nullptr);
    CHECK(mc::grammar_name(static_cast<mc::TokenKind>(999)) == nullptr);
    for (const std::string name : {"WS", "COMMENT", "Error", "Eof", "+", "assign", "PERCENT"})
        CHECK(!mc::token_kind_by_name(name));
    for (const auto& row : mc::front::parser_tables().rows)
        for (const std::string skip : {"WS", "COMMENT", "Error"})
            CHECK(row.action.count(skip) == 0 && row.goTo.count(skip) == 0);
    bool known = true;
    CHECK_EQ(mc::lexgen::token_kind_of("$", &known), -1);
    CHECK(!known);
    CHECK_EQ(mc::lexgen::token_kind_of("int", &known), -1);
    CHECK(!known);
    CHECK_EQ(mc::lexgen::keyword_kind_of("PLUS", &known), -1);
    CHECK(!known);
}

TEST(token_plus_uses_grammar_column_without_changing_dump) {
    mc::Token plus{mc::TokenKind::Plus, "+", 1, 2, 0};
    CHECK_EQ(mc::format(plus), std::string("1:2 +"));
    CHECK_EQ(std::string(mc::grammar_name(plus.kind)), std::string("PLUS"));
    CHECK_EQ(plus.lexeme, std::string("+"));
}
