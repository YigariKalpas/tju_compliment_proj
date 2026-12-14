#include "parsegen/grammar.h"
#include "tinytest.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {
void expectError(const std::string& source, int line, int column, const std::string& message) {
    mc::DiagnosticSink diags;
    CHECK(!mc::parsegen::read_grammar(source, diags));
    CHECK_EQ(diags.errorCount(), 1u);
    const auto& error = diags.all().at(0);
    CHECK_EQ(error.code, "E9001");
    CHECK_EQ(error.line, line);
    CHECK_EQ(error.column, column);
    CHECK(error.message.find(message) != std::string::npos);
}

std::vector<std::string> productionText(const mc::parsegen::Grammar& grammar) {
    std::vector<std::string> result;
    for (const auto& p : grammar.productions) {
        std::string text = grammar.symbols.at(p.lhs).name + " ->";
        for (auto id : p.rhs)
            text += " " + grammar.symbols.at(id).name;
        result.push_back(text);
    }
    return result;
}
}  // namespace

TEST(grammar_symbols_productions_and_locations) {
    mc::DiagnosticSink diags;
    const auto grammar = mc::parsegen::read_grammar(
        "%start S\n%token ID PLUS # terminals\nS : Expr ;\nExpr : Expr PLUS ID\n | ID\n | /* empty */ ;",
        diags);
    CHECK(grammar.has_value());
    CHECK(!diags.hasErrors());
    const auto& g = grammar.value();
    CHECK_EQ(g.symbols.size(), 4u);
    CHECK_EQ(g.start, 2u);
    CHECK_EQ(g.symbols[0].name, "ID");
    CHECK_EQ(g.symbols[1].name, "PLUS");
    CHECK_EQ(g.symbols[2].name, "S");
    CHECK_EQ(g.symbols[3].name, "Expr");
    CHECK(g.symbols[0].terminal && g.symbols[1].terminal);
    CHECK(!g.symbols[2].terminal && !g.symbols[3].terminal);
    CHECK_EQ(g.symbols[1].location.line, 2);
    CHECK_EQ(g.symbols[1].location.column, 11);
    CHECK_EQ(g.symbols[3].location.line, 4);
    CHECK_EQ(g.symbols[3].location.column, 1);
    CHECK(productionText(g) ==
          std::vector<std::string>({"S -> Expr", "Expr -> Expr PLUS ID", "Expr -> ID", "Expr ->"}));
    CHECK(g.productions[1].rhs == std::vector<mc::parsegen::SymbolId>({3, 1, 0}));
    CHECK_EQ(g.productions[1].location.line, 4);
    CHECK_EQ(g.productions[1].location.column, 8);
    CHECK_EQ(g.productions[1].rhsLocations[2].column, 18);
    CHECK_EQ(g.productions[3].location.line, 6);
    CHECK_EQ(g.productions[3].location.column, 4);
    CHECK(g.productions[3].rhs.empty());
    CHECK(g.productions[3].rhsLocations.empty());
}

TEST(grammar_forward_references_repeated_lhs_and_multiline) {
    mc::DiagnosticSink diags;
    const auto g = mc::parsegen::read_grammar(
        "# preamble\n%token CUSTOM\n%start Root\nRoot\n : Child\n CUSTOM ; Child : ; Root : CUSTOM;", diags);
    CHECK(g.has_value());
    CHECK_EQ(g.value().symbols.size(), 3u);
    CHECK(productionText(g.value()) ==
          std::vector<std::string>({"Root -> Child CUSTOM", "Child ->", "Root -> CUSTOM"}));
    CHECK_EQ(g.value().productions[0].rhsLocations[0].line, 5);
    CHECK_EQ(g.value().productions[0].rhsLocations[1].line, 6);
}

TEST(grammar_epsilon_and_no_terminals) {
    mc::DiagnosticSink diags;
    const auto g = mc::parsegen::read_grammar("%start S\nS : /* empty */ | ;", diags);
    CHECK(g.has_value());
    CHECK_EQ(g.value().symbols.size(), 1u);
    CHECK_EQ(g.value().start, 0u);
    CHECK_EQ(g.value().productions.size(), 2u);
    CHECK(g.value().productions[0].rhs.empty() && g.value().productions[1].rhs.empty());
}

TEST(grammar_bare_epsilon_locations) {
    mc::DiagnosticSink diags;
    const auto single = mc::parsegen::read_grammar("%start S\nS : ;", diags).value();
    CHECK(single.productions[0].rhs.empty());
    CHECK(single.productions[0].rhsLocations.empty());
    CHECK_EQ(single.productions[0].location.line, 2);
    CHECK_EQ(single.productions[0].location.column, 5);

    const auto alternatives = mc::parsegen::read_grammar("%start S\n%token A\nS : | A | ;", diags).value();
    CHECK_EQ(alternatives.productions.size(), 3u);
    CHECK(alternatives.productions[0].rhs.empty());
    CHECK_EQ(alternatives.productions[0].location.line, 3);
    CHECK_EQ(alternatives.productions[0].location.column, 5);
    CHECK(alternatives.productions[1].rhs == std::vector<mc::parsegen::SymbolId>({0}));
    CHECK_EQ(alternatives.productions[1].location.column, 7);
    CHECK(alternatives.productions[2].rhs.empty());
    CHECK_EQ(alternatives.productions[2].location.line, 3);
    CHECK_EQ(alternatives.productions[2].location.column, 11);
    const auto trailing = mc::parsegen::read_grammar("%start S\n%token A\nS : A | ;", diags).value();
    CHECK(trailing.productions[1].rhs.empty());
    CHECK(trailing.productions[1].rhsLocations.empty());
    CHECK_EQ(trailing.productions[1].location.line, 3);
    CHECK_EQ(trailing.productions[1].location.column, 9);
    CHECK(!diags.hasErrors());
}

TEST(grammar_multiline_empty_marker_locations) {
    mc::DiagnosticSink diags;
    const auto g =
        mc::parsegen::read_grammar("%start S\n%token A\nS : /*\n empty \n*/\n | A ;", diags).value();
    CHECK_EQ(g.productions.size(), 2u);
    CHECK(g.productions[0].rhs.empty());
    CHECK(g.productions[0].rhsLocations.empty());
    CHECK_EQ(g.productions[0].location.line, 3);
    CHECK_EQ(g.productions[0].location.column, 5);
    CHECK_EQ(g.productions[1].location.line, 6);
    CHECK_EQ(g.productions[1].location.column, 4);
    CHECK_EQ(g.productions[1].rhsLocations[0].line, 6);
    CHECK_EQ(g.productions[1].rhsLocations[0].column, 4);
    CHECK(!diags.hasErrors());
    expectError("%start S\nS : /*\n empty \n*/ Missing ;", 4, 4, "空产生式中");
}

TEST(grammar_error_locations_with_tabs_bom_and_cr_only) {
    expectError("%start S\n\tS : @ ;", 2, 6, "不支持的字符");
    expectError("%start S\n\tS : Missing ;", 2, 6, "未定义");
    const std::string bom = "\xEF\xBB\xBF";
    expectError(bom + "%oops S", 1, 1, "不支持的声明");
    expectError(bom + "%start S\nS : @ ;", 2, 5, "不支持的字符");
    expectError(bom + "%start S\nS : Missing ;", 2, 5, "未定义");
    expectError("%start S\r# 注释\rS : @ ;", 3, 5, "不支持的字符");
    expectError("%start S\r# 注释\rS : Missing ;", 3, 5, "未定义");
    expectError("%start S\nS : /* comment", 2, 5, "未闭合的块注释");
}

TEST(grammar_reads_utf8_directory_and_filename) {
    const auto directory = std::filesystem::u8path(MC_BUILD_DIR) / std::filesystem::u8path("文法目录 回归") /
                           std::filesystem::u8path("子目录");
    std::filesystem::create_directories(directory);
    const auto path = directory / std::filesystem::u8path("规则.y");
    {
        std::ofstream output(path, std::ios::binary);
        CHECK(output.good());
        output << "%start S\r\n%token A\r\nS : A | /* empty */ ;";
    }
    mc::DiagnosticSink diags;
    const auto g = mc::parsegen::read_grammar_file(path.u8string(), diags).value();
    CHECK(!diags.hasErrors());
    CHECK_EQ(g.symbols.size(), 2u);
    CHECK_EQ(g.start, 1u);
    CHECK(productionText(g) == std::vector<std::string>({"S -> A", "S ->"}));
    std::filesystem::remove(path);
    CHECK(!mc::parsegen::read_grammar_file(path.u8string(), diags));
    CHECK_EQ(diags.all().at(0).code, "E9001");
    CHECK_EQ(diags.all().at(0).line, 0);
    CHECK_EQ(diags.all().at(0).column, 0);
    CHECK(diags.all().at(0).message.find(path.u8string()) != std::string::npos);
}

TEST(grammar_line_endings_bom_and_final_newline) {
    const std::string lf = "%start S\n%token A\nS : A # comment\n | /* empty */ ;";
    mc::DiagnosticSink baselineDiags;
    const auto baseline = mc::parsegen::read_grammar(lf, baselineDiags);
    CHECK(baseline.has_value());
    std::string crlf;
    std::string cr;
    for (char c : lf) {
        if (c == '\n')
            crlf += '\r';
        crlf += c;
        cr += c == '\n' ? '\r' : c;
    }
    for (const auto& source : {lf + "\n", crlf, crlf + "\r\n", cr, std::string("\xEF\xBB\xBF") + lf}) {
        mc::DiagnosticSink diags;
        const auto g = mc::parsegen::read_grammar(source, diags);
        CHECK(g.has_value());
        CHECK_EQ(g.value().start, baseline.value().start);
        CHECK_EQ(g.value().symbols.size(), baseline.value().symbols.size());
        CHECK_EQ(g.value().productions.size(), baseline.value().productions.size());
        for (std::size_t i = 0; i < g.value().symbols.size(); ++i) {
            CHECK_EQ(g.value().symbols[i].name, baseline.value().symbols[i].name);
            CHECK_EQ(g.value().symbols[i].terminal, baseline.value().symbols[i].terminal);
            CHECK_EQ(g.value().symbols[i].location.line, baseline.value().symbols[i].location.line);
            CHECK_EQ(g.value().symbols[i].location.column, baseline.value().symbols[i].location.column);
        }
        for (std::size_t i = 0; i < g.value().productions.size(); ++i) {
            CHECK_EQ(g.value().productions[i].lhs, baseline.value().productions[i].lhs);
            CHECK(g.value().productions[i].rhs == baseline.value().productions[i].rhs);
            CHECK_EQ(g.value().productions[i].location.line, baseline.value().productions[i].location.line);
            CHECK_EQ(g.value().productions[i].location.column,
                     baseline.value().productions[i].location.column);
        }
    }
}

TEST(grammar_reads_actual_mini_c) {
    mc::DiagnosticSink diags;
    const auto g = mc::parsegen::read_grammar_file(std::string(MC_SOURCE_DIR) + "/specs/mini-c.y", diags);
    CHECK(g.has_value());
    CHECK(!diags.hasErrors());
    CHECK_EQ(g.value().symbols.size(), 43u);  // 26 terminals + 17 nonterminals
    CHECK_EQ(g.value().start, 26u);
    CHECK_EQ(g.value().symbols[g.value().start].name, "Program");
    // 手工列出所有候选式，防止漏读分支或改变源文件顺序。
    const std::vector<std::string> expected = {"Program -> StatementList",
                                               "StatementList -> Statement StatementList",
                                               "StatementList ->",
                                               "Statement -> VarDecl",
                                               "Statement -> AssignStmt",
                                               "Statement -> IfStmt",
                                               "Statement -> WhileStmt",
                                               "Statement -> ReadStmt",
                                               "Statement -> WriteStmt",
                                               "Statement -> CompoundStmt",
                                               "VarDecl -> int IDENT SEMI",
                                               "VarDecl -> int IDENT ASSIGN Expr SEMI",
                                               "AssignStmt -> IDENT ASSIGN Expr SEMI",
                                               "CompoundStmt -> LBRACE StatementList RBRACE",
                                               "IfStmt -> if LPAREN Expr RPAREN Statement",
                                               "IfStmt -> if LPAREN Expr RPAREN Statement else Statement",
                                               "WhileStmt -> while LPAREN Expr RPAREN Statement",
                                               "ReadStmt -> read LPAREN IDENT RPAREN SEMI",
                                               "WriteStmt -> write LPAREN Expr RPAREN SEMI",
                                               "Expr -> OrExpr",
                                               "OrExpr -> OrExpr LOR AndExpr",
                                               "OrExpr -> AndExpr",
                                               "AndExpr -> AndExpr LAND RelExpr",
                                               "AndExpr -> RelExpr",
                                               "RelExpr -> AddExpr LT AddExpr",
                                               "RelExpr -> AddExpr GT AddExpr",
                                               "RelExpr -> AddExpr EQ AddExpr",
                                               "RelExpr -> AddExpr NE AddExpr",
                                               "RelExpr -> AddExpr LE AddExpr",
                                               "RelExpr -> AddExpr GE AddExpr",
                                               "RelExpr -> AddExpr",
                                               "AddExpr -> AddExpr PLUS Term",
                                               "AddExpr -> AddExpr MINUS Term",
                                               "AddExpr -> Term",
                                               "Term -> Term STAR Factor",
                                               "Term -> Term SLASH Factor",
                                               "Term -> Factor",
                                               "Factor -> IDENT",
                                               "Factor -> NUMBER",
                                               "Factor -> LPAREN Expr RPAREN",
                                               "Factor -> MINUS Factor"};
    CHECK_EQ(g.value().productions.size(), 41u);
    CHECK(productionText(g.value()) == expected);
    for (const auto& p : g.value().productions) {
        CHECK(!g.value().symbols.at(p.lhs).terminal);
        CHECK_EQ(p.rhs.size(), p.rhsLocations.size());
    }
}

TEST(grammar_errors_in_declarations) {
    expectError("S : ;", 1, 6, "缺少 %start");
    expectError("%start\nS : ;", 1, 7, "开始符号");
    expectError("%start S extra\nS : ;", 1, 10, "多余内容");
    expectError("%start S\n%start S\nS : ;", 2, 1, "只能声明一次");
    expectError("%start S\n%token\nS : ;", 2, 7, "至少需要一个");
    expectError("%start S\n%left A\nS : ;", 2, 1, "不支持的声明");
    expectError("%start S\nS : ;\n%token A", 3, 1, "声明必须");
    expectError("%start S\n%token A A\nS : A ;", 2, 10, "重复声明");
    expectError("%start S\n%token A\n%token A\nS : A ;", 3, 8, "重复声明");
    expectError("", 1, 1, "缺少 %start");
}

TEST(grammar_errors_in_productions_and_symbols) {
    expectError("%start S\nS A ;", 2, 3, "缺少 ':'");
    expectError("%start S\n%token A\nS : A", 3, 6, "结束分号");
    expectError("%start S\nS : X\nX : ;", 3, 3, "结束分号");
    expectError("%start S\nS : MISSING ;", 2, 5, "未定义");
    expectError("%start S\nOther : ;", 1, 8, "开始符号必须");
    expectError("%start A\n%token A\nS : A ;", 1, 8, "开始符号必须");
    expectError("%start S\n%token A\nA : ;\nS : A ;", 3, 1, "终结符不能");
    expectError("%start S\n;", 2, 1, "产生式左部");
    expectError("%start S\nS : /* empty */ S ;", 2, 17, "空产生式中");
    expectError("%start S\nS : S /* empty */ ;", 2, 7, "单独");
    expectError("%start S\nS : /* empty */ /* empty */ ;", 2, 17, "单独");
}

TEST(grammar_errors_in_lexing_and_crlf_locations) {
    expectError("%start S\nS : @ ;", 2, 5, "不支持的字符");
    expectError("%start S\nS : /* empty", 2, 5, "未闭合");
    expectError("%start S\nS : /* comment */ ;", 2, 5, "注释请使用 #");
    expectError("%start S\r\n# 注释\r\nS : Unknown ;", 3, 5, "未定义");
    expectError("# 中文", 1, 5, "缺少 %start");
}

TEST(grammar_file_io_and_isolated_calls) {
    const auto path = std::filesystem::u8path(MC_BUILD_DIR) / std::filesystem::u8path("文法读取测试.y");
    {
        std::ofstream output(path, std::ios::binary);
        CHECK(output.good());
        output << "%start S\r\nS : /* empty */ ;";
    }
    mc::DiagnosticSink diags;
    const auto g = mc::parsegen::read_grammar_file(path.u8string(), diags);
    std::filesystem::remove(path);
    CHECK(g.has_value());
    CHECK_EQ(g.value().productions.size(), 1u);
    CHECK(!mc::parsegen::read_grammar_file(path.u8string(), diags));
    CHECK_EQ(diags.errorCount(), 1u);
    CHECK_EQ(diags.all()[0].code, "E9001");
    CHECK_EQ(diags.all()[0].line, 0);
    // 已有诊断不会把下一次独立读取的有效结果误判为失败。
    CHECK(mc::parsegen::read_grammar("%start T\nT : ;", diags).has_value());
    mc::DiagnosticSink full(0);
    CHECK(!mc::parsegen::read_grammar("%start T\nT : Missing ;", full));
    CHECK(full.overflowed());
}
