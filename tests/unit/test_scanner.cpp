#include "tinytest.h"

#include <climits>
#include <string>
#include <vector>

#include "front/scanner.h"

namespace {

std::vector<mc::Token> scan_all(const std::string& source, mc::DiagnosticSink& diags) {
    const auto scanner = mc::make_scanner(source, diags);
    std::vector<mc::Token> tokens;
    for (;;) {
        mc::Token token = scanner->next();
        const bool eof = token.kind == mc::TokenKind::Eof;
        tokens.push_back(std::move(token));
        if (eof)
            break;
    }
    return tokens;
}

}  // namespace

TEST(scanner_basic_tokens_and_positions) {
    mc::DiagnosticSink diags;
    const std::vector<mc::Token> tokens = scan_all("int n;\n", diags);
    CHECK_EQ(tokens.size(), static_cast<std::size_t>(4));
    CHECK_EQ(static_cast<int>(tokens[0].kind), static_cast<int>(mc::TokenKind::KwInt));
    CHECK_EQ(tokens[0].line, 1);
    CHECK_EQ(tokens[0].col, 1);
    CHECK_EQ(static_cast<int>(tokens[1].kind), static_cast<int>(mc::TokenKind::Ident));
    CHECK_EQ(tokens[1].lexeme, std::string("n"));
    CHECK_EQ(tokens[1].line, 1);
    CHECK_EQ(tokens[1].col, 5);
    CHECK_EQ(static_cast<int>(tokens[2].kind), static_cast<int>(mc::TokenKind::Semi));
    CHECK_EQ(static_cast<int>(tokens[3].kind), static_cast<int>(mc::TokenKind::Eof));
    CHECK_EQ(tokens[3].line, 2);
    CHECK_EQ(tokens[3].col, 1);
    CHECK(!diags.hasErrors());
}

TEST(scanner_longest_match_wins) {
    mc::DiagnosticSink diags;
    const std::vector<mc::Token> tokens = scan_all("a<=b==c<d=e&&f||g;", diags);
    const std::vector<mc::TokenKind> expected = {
        mc::TokenKind::Ident, mc::TokenKind::Le,   mc::TokenKind::Ident, mc::TokenKind::Eq,
        mc::TokenKind::Ident, mc::TokenKind::Lt,   mc::TokenKind::Ident, mc::TokenKind::Assign,
        mc::TokenKind::Ident, mc::TokenKind::Land, mc::TokenKind::Ident, mc::TokenKind::Lor,
        mc::TokenKind::Ident, mc::TokenKind::Semi, mc::TokenKind::Eof,
    };
    CHECK_EQ(tokens.size(), expected.size());
    for (std::size_t i = 0; i < expected.size() && i < tokens.size(); ++i) {
        CHECK_EQ(static_cast<int>(tokens[i].kind), static_cast<int>(expected[i]));
    }
}

TEST(scanner_skips_comments_and_whitespace) {
    mc::DiagnosticSink diags;
    const std::vector<mc::Token> tokens = scan_all("// 注释\n\tint n;\n", diags);
    CHECK_EQ(static_cast<int>(tokens[0].kind), static_cast<int>(mc::TokenKind::KwInt));
    CHECK_EQ(tokens[0].line, 2);
    CHECK_EQ(tokens[0].col, 2);  // 制表符按一个字符计
    CHECK(!diags.hasErrors());
}

TEST(scanner_remaps_keywords) {
    mc::DiagnosticSink diags;
    const std::vector<mc::Token> tokens = scan_all("if else while read write int", diags);
    CHECK_EQ(static_cast<int>(tokens[0].kind), static_cast<int>(mc::TokenKind::KwIf));
    CHECK_EQ(static_cast<int>(tokens[1].kind), static_cast<int>(mc::TokenKind::KwElse));
    CHECK_EQ(static_cast<int>(tokens[2].kind), static_cast<int>(mc::TokenKind::KwWhile));
    CHECK_EQ(static_cast<int>(tokens[3].kind), static_cast<int>(mc::TokenKind::KwRead));
    CHECK_EQ(static_cast<int>(tokens[4].kind), static_cast<int>(mc::TokenKind::KwWrite));
    CHECK_EQ(static_cast<int>(tokens[5].kind), static_cast<int>(mc::TokenKind::KwInt));
    // 大小写敏感：Int 仍是标识符
    mc::DiagnosticSink diags2;
    const std::vector<mc::Token> other = scan_all("Int", diags2);
    CHECK_EQ(static_cast<int>(other[0].kind), static_cast<int>(mc::TokenKind::Ident));
}

TEST(scanner_reports_illegal_char) {
    mc::DiagnosticSink diags;
    const std::vector<mc::Token> tokens = scan_all("@", diags);
    CHECK_EQ(static_cast<int>(tokens[0].kind), static_cast<int>(mc::TokenKind::Error));
    CHECK_EQ(tokens[0].line, 1);
    CHECK_EQ(tokens[0].col, 1);
    CHECK_EQ(diags.errorCount(), static_cast<std::size_t>(1));
    CHECK_EQ(diags.all().front().code, std::string("E1001"));
}

TEST(scanner_reports_non_ascii_ident) {
    mc::DiagnosticSink diags;
    const std::vector<mc::Token> tokens = scan_all("变量", diags);
    CHECK_EQ(static_cast<int>(tokens[0].kind), static_cast<int>(mc::TokenKind::Error));
    CHECK_EQ(diags.errorCount(), static_cast<std::size_t>(2));
    CHECK_EQ(diags.all().front().code, std::string("E1004"));
    CHECK_EQ(diags.all().front().line, 1);
    CHECK_EQ(diags.all().front().column, 1);  // 列按字符计，不按字节
    CHECK_EQ(diags.all().back().column, 2);
}

TEST(scanner_warns_on_number_overflow) {
    mc::DiagnosticSink diags;
    const std::vector<mc::Token> tokens = scan_all("2147483648;", diags);
    CHECK_EQ(static_cast<int>(tokens[0].kind), static_cast<int>(mc::TokenKind::Number));
    CHECK_EQ(tokens[0].ival, INT_MAX);
    CHECK_EQ(diags.warningCount(), static_cast<std::size_t>(1));
    CHECK_EQ(diags.all().front().code, std::string("W1003"));
}

TEST(scanner_eof_is_repeatable) {
    mc::DiagnosticSink diags;
    const auto scanner = mc::make_scanner("", diags);
    CHECK_EQ(static_cast<int>(scanner->next().kind), static_cast<int>(mc::TokenKind::Eof));
    CHECK_EQ(static_cast<int>(scanner->next().kind), static_cast<int>(mc::TokenKind::Eof));
}

TEST(scanner_dump_does_not_repeat_operator_lexeme) {
    // 关键字/运算符的 to_string 已是源码拼写，dump 不应再拼一遍 lexeme。
    mc::DiagnosticSink diags;
    const auto scanner = mc::make_scanner("int n<=42;@", diags);
    std::vector<std::string> lines;
    for (;;) {
        const mc::Token token = scanner->next();
        lines.push_back(mc::format(token));
        if (token.kind == mc::TokenKind::Eof)
            break;
    }
    CHECK_EQ(lines.size(), static_cast<std::size_t>(7));
    CHECK_EQ(lines[0], std::string("1:1 int"));
    CHECK_EQ(lines[1], std::string("1:5 IDENT n"));
    CHECK_EQ(lines[2], std::string("1:6 <="));
    CHECK_EQ(lines[3], std::string("1:8 NUMBER 42"));
    CHECK_EQ(lines[4], std::string("1:10 ;"));
    CHECK_EQ(lines[5], std::string("1:11 <非法字符> @"));
    CHECK_EQ(lines[6], std::string("1:12 <eof>"));
}

TEST(scanner_dump_keeps_identifier_lexeme_when_name_matches_token_label) {
    // 回归：标识符词素恰好等于 TOKEN 显示名（IDENT）时，format 仍须输出词素。
    mc::DiagnosticSink diags;
    const auto scanner = mc::make_scanner("int IDENT; write(IDENT);", diags);
    std::vector<std::string> lines;
    for (;;) {
        const mc::Token token = scanner->next();
        lines.push_back(mc::format(token));
        if (token.kind == mc::TokenKind::Eof)
            break;
    }
    CHECK_EQ(lines.size(), static_cast<std::size_t>(9));
    CHECK_EQ(lines[0], std::string("1:1 int"));
    CHECK_EQ(lines[1], std::string("1:5 IDENT IDENT"));
    CHECK_EQ(lines[2], std::string("1:10 ;"));
    CHECK_EQ(lines[3], std::string("1:12 write"));
    CHECK_EQ(lines[4], std::string("1:17 ("));
    CHECK_EQ(lines[5], std::string("1:18 IDENT IDENT"));
    CHECK_EQ(lines[6], std::string("1:23 )"));
    CHECK_EQ(lines[7], std::string("1:24 ;"));
    CHECK_EQ(lines[8], std::string("1:25 <eof>"));
}

TEST(scanner_keyword_prefix_is_identifier) {
    // 关键字前缀不是关键字：intx 必须整体识别为 IDENT。
    mc::DiagnosticSink diags;
    const std::vector<mc::Token> tokens = scan_all("intx int x;", diags);
    CHECK_EQ(tokens.size(), static_cast<std::size_t>(5));
    CHECK_EQ(static_cast<int>(tokens[0].kind), static_cast<int>(mc::TokenKind::Ident));
    CHECK_EQ(tokens[0].lexeme, std::string("intx"));
    CHECK_EQ(static_cast<int>(tokens[1].kind), static_cast<int>(mc::TokenKind::KwInt));
    CHECK_EQ(tokens[2].lexeme, std::string("x"));
    CHECK_EQ(static_cast<int>(tokens[3].kind), static_cast<int>(mc::TokenKind::Semi));
    CHECK_EQ(static_cast<int>(tokens[4].kind), static_cast<int>(mc::TokenKind::Eof));
}

TEST(scanner_skips_comment_at_eof_without_newline) {
    // 文件末尾没有换行的行注释：注释吞到 EOF，Eof 位置在注释之后。
    mc::DiagnosticSink diags;
    const std::vector<mc::Token> tokens = scan_all("int x; // tail comment", diags);
    CHECK_EQ(tokens.size(), static_cast<std::size_t>(4));
    CHECK_EQ(static_cast<int>(tokens[0].kind), static_cast<int>(mc::TokenKind::KwInt));
    CHECK_EQ(static_cast<int>(tokens[1].kind), static_cast<int>(mc::TokenKind::Ident));
    CHECK_EQ(static_cast<int>(tokens[2].kind), static_cast<int>(mc::TokenKind::Semi));
    CHECK_EQ(static_cast<int>(tokens[3].kind), static_cast<int>(mc::TokenKind::Eof));
    CHECK_EQ(tokens[3].line, 1);
    CHECK_EQ(tokens[3].col, 23);
    CHECK(!diags.hasErrors());
}
