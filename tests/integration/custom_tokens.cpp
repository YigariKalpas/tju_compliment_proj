// #23 自定义 token/关键字集成验证：生成物中的 Scanner、Token 表与 LALR 表均来自 mc-gen。
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "front/parser_tables.h"
#include "front/scanner.h"
#include "front/token.h"

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition)
        std::cerr << message << '\n';
    return condition;
}

std::vector<mc::Token> scan(const std::string& source, mc::DiagnosticSink& diags) {
    auto scanner = mc::make_scanner(source, diags);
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

bool accepts(const std::string& source) {
    mc::DiagnosticSink diags;
    const std::vector<mc::Token> tokens = scan(source, diags);
    if (diags.hasErrors())
        return false;
    const auto& table = mc::front::parser_tables();
    std::vector<std::size_t> states{0};
    std::size_t pos = 0;
    for (int step = 0; step < 1000; ++step) {
        if (states.back() >= table.rows.size() || pos >= tokens.size())
            return false;
        const char* name = mc::grammar_name(tokens[pos].kind);
        if (name == nullptr)
            return false;
        const auto& row = table.rows[states.back()];
        const auto found = row.action.find(name);
        if (found == row.action.end())
            return false;
        const mc::front::Action action = found->second;
        if (action.kind == mc::front::ActionKind::Accept)
            return pos == tokens.size() - 1;
        if (action.kind == mc::front::ActionKind::Shift) {
            states.push_back(action.index);
            ++pos;
            continue;
        }
        if (action.index >= table.rules.size())
            return false;
        const auto& rule = table.rules[action.index];
        if (rule.rhs.size() >= states.size())
            return false;
        states.resize(states.size() - rule.rhs.size());
        const auto& go = table.rows[states.back()].goTo;
        const auto target = go.find(rule.lhs);
        if (target == go.end() || target->second >= table.rows.size())
            return false;
        states.push_back(target->second);
    }
    return false;
}

}  // namespace

int main() {
    bool ok = true;
    mc::DiagnosticSink diags;

    const auto percent_kind = mc::token_kind_by_name("PERCENT");
    ok = expect(percent_kind.has_value(), "token_kind_by_name(PERCENT) failed") && ok;
    if (percent_kind)
        ok = expect(static_cast<int>(*percent_kind) == 28, "PERCENT id is not 28") && ok;

    const auto times_kind = mc::token_kind_by_name("times");
    ok = expect(times_kind.has_value(), "token_kind_by_name(times) failed") && ok;
    if (times_kind)
        ok = expect(static_cast<int>(*times_kind) == 29, "times id is not 29") && ok;
    const auto keyword = mc::keyword_kind("times");
    ok = expect(keyword.has_value() && keyword == times_kind, "keyword_kind(times) mismatch") && ok;
    ok = expect(!mc::keyword_kind("timesx").has_value(), "timesx must not be a keyword") && ok;

    const std::vector<mc::Token> tokens = scan("5%3", diags);
    ok = expect(!diags.hasErrors(), "scan 5%3 reported errors") && ok;
    ok = expect(tokens.size() == 4, "5%3 token count mismatch") && ok;
    if (tokens.size() == 4 && percent_kind) {
        ok = expect(mc::format(tokens[0]) == "1:1 NUMBER 5", "format NUMBER 5 mismatch") && ok;
        ok = expect(mc::format(tokens[1]) == "1:2 PERCENT", "format PERCENT mismatch") && ok;
        ok = expect(tokens[1].kind == *percent_kind, "PERCENT kind mismatch") && ok;
        ok = expect(tokens[1].lexeme == "%", "PERCENT lexeme must keep source") && ok;
        ok = expect(mc::format(tokens[2]) == "1:3 NUMBER 3", "format NUMBER 3 mismatch") && ok;
        ok = expect(mc::format(tokens[3]) == "1:4 <eof>", "format EOF mismatch") && ok;
        ok =
            expect(std::string(mc::grammar_name(tokens[1].kind)) == "PERCENT", "grammar_name mismatch") && ok;
    }

    mc::DiagnosticSink keyword_diags;
    const std::vector<mc::Token> keyword_tokens = scan("5 times 3", keyword_diags);
    ok = expect(!keyword_diags.hasErrors(), "scan 5 times 3 reported errors") && ok;
    ok = expect(keyword_tokens.size() == 4, "5 times 3 token count mismatch") && ok;
    if (keyword_tokens.size() == 4 && times_kind) {
        ok = expect(keyword_tokens[1].kind == *times_kind, "times kind mismatch") && ok;
        ok = expect(keyword_tokens[1].lexeme == "times", "times lexeme mismatch") && ok;
        ok = expect(mc::format(keyword_tokens[1]) == "1:3 times", "format times mismatch") && ok;
    }

    mc::DiagnosticSink timesx_diags;
    const std::vector<mc::Token> timesx_tokens = scan("timesx", timesx_diags);
    ok = expect(!timesx_diags.hasErrors(), "scan timesx reported errors") && ok;
    ok = expect(timesx_tokens.size() == 2 && timesx_tokens[0].kind == mc::TokenKind::Ident,
                "timesx must scan as IDENT") &&
         ok;

    ok = expect(accepts("5%3"), "grammar did not accept 5%3") && ok;
    ok = expect(accepts("5 times 3"), "grammar did not accept 5 times 3") && ok;
    ok = expect(!accepts("5 times"), "grammar wrongly accepted 5 times") && ok;
    ok = expect(!accepts("5%3%3"), "grammar wrongly accepted 5%3%3") && ok;

    if (!ok)
        return 1;
    std::cout << "custom token/keyword generation, scanning and small grammar accepted\n";
    return 0;
}
