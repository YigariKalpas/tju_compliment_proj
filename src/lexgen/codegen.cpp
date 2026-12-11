#include "lexgen/lexgen_internal.h"

#include <algorithm>
#include <set>
#include <sstream>
#include <string>

#include "front/token.h"

namespace mc::lexgen {
namespace {

struct KindEntry {
    const char* name;
    int kind;
};

int lookup(const KindEntry* table, std::size_t count, std::string_view name, bool* known) {
    for (std::size_t i = 0; i < count; ++i) {
        if (name == table[i].name) {
            *known = true;
            return table[i].kind;
        }
    }
    *known = false;
    return -1;
}

}  // namespace

int token_kind_of(std::string_view name, bool* known) {
    static const KindEntry kTable[] = {
        {"IDENT", static_cast<int>(TokenKind::Ident)},   {"NUMBER", static_cast<int>(TokenKind::Number)},
        {"ASSIGN", static_cast<int>(TokenKind::Assign)}, {"EQ", static_cast<int>(TokenKind::Eq)},
        {"NE", static_cast<int>(TokenKind::Ne)},         {"LT", static_cast<int>(TokenKind::Lt)},
        {"LE", static_cast<int>(TokenKind::Le)},         {"GT", static_cast<int>(TokenKind::Gt)},
        {"GE", static_cast<int>(TokenKind::Ge)},         {"PLUS", static_cast<int>(TokenKind::Plus)},
        {"MINUS", static_cast<int>(TokenKind::Minus)},   {"STAR", static_cast<int>(TokenKind::Star)},
        {"SLASH", static_cast<int>(TokenKind::Slash)},   {"LAND", static_cast<int>(TokenKind::Land)},
        {"LOR", static_cast<int>(TokenKind::Lor)},       {"LPAREN", static_cast<int>(TokenKind::Lparen)},
        {"RPAREN", static_cast<int>(TokenKind::Rparen)}, {"LBRACE", static_cast<int>(TokenKind::Lbrace)},
        {"RBRACE", static_cast<int>(TokenKind::Rbrace)}, {"SEMI", static_cast<int>(TokenKind::Semi)},
    };
    return lookup(kTable, sizeof(kTable) / sizeof(kTable[0]), name, known);
}

int keyword_kind_of(std::string_view text, bool* known) {
    static const KindEntry kTable[] = {
        {"int", static_cast<int>(TokenKind::KwInt)},   {"if", static_cast<int>(TokenKind::KwIf)},
        {"else", static_cast<int>(TokenKind::KwElse)}, {"while", static_cast<int>(TokenKind::KwWhile)},
        {"read", static_cast<int>(TokenKind::KwRead)}, {"write", static_cast<int>(TokenKind::KwWrite)},
    };
    return lookup(kTable, sizeof(kTable) / sizeof(kTable[0]), text, known);
}

bool emit_scanner(const LexSpec& spec, const Dfa& dfa, std::string& code, DiagnosticSink& diags) {
    const std::set<std::string> skips(spec.skips.begin(), spec.skips.end());
    std::set<std::string> rule_tokens;
    for (const LexRule& rule : spec.rules)
        rule_tokens.insert(rule.token);

    for (const std::string& skip : skips) {
        if (rule_tokens.count(skip) == 0) {
            diags.error(codes::kGeneratorInput, "%skip 引用了未定义的规则: " + skip, 0, 0);
            return false;
        }
    }

    std::vector<int> keyword_kinds;
    for (const std::string& keyword : spec.keywords) {
        bool known = false;
        const int kind = keyword_kind_of(keyword, &known);
        if (!known) {
            diags.error(codes::kGeneratorInput, "%keyword 未映射到 TokenKind: " + keyword, 0, 0);
            return false;
        }
        keyword_kinds.push_back(kind);
    }

    // 每条规则都必须能映射（skip 规则除外），否则生成出来的表会带非法 kind。
    for (const LexRule& rule : spec.rules) {
        if (skips.count(rule.token) != 0)
            continue;
        bool known = false;
        token_kind_of(rule.token, &known);
        if (!known) {
            diags.error(codes::kGeneratorInput, "规则未映射到 TokenKind: " + rule.token, rule.line, 0);
            return false;
        }
    }

    std::vector<int> kind_by_state(dfa.states.size(), kNoAccept);
    for (std::size_t i = 0; i < dfa.states.size(); ++i) {
        const int rule = dfa.states[i].acceptRule;
        if (rule < 0)
            continue;
        const std::string& token = spec.rules[static_cast<std::size_t>(rule)].token;
        if (skips.count(token) != 0) {
            kind_by_state[i] = kSkipState;
            continue;
        }
        bool known = false;
        kind_by_state[i] = token_kind_of(token, &known);
    }

    std::ostringstream out;
    out << "// GENERATED - DO NOT EDIT\n"
        << "// 由 mc-gen 生成：mc-gen specs/mini-c.lex specs/mini-c.y --out gen\n"
        << "#include \"front/lexer_tables.h\"\n\n"
        << "namespace mc::front {\nnamespace {\n\n"
        << "constexpr int kStateCount = " << dfa.states.size() << ";\n"
        << "constexpr int kStartState = " << dfa.start << ";\n\n";

    out << "const int kKindByState[kStateCount] = {";
    for (std::size_t i = 0; i < kind_by_state.size(); ++i) {
        if (i != 0)
            out << ", ";
        out << kind_by_state[i];
    }
    out << "};\n\n";

    out << "const int kTransition[kStateCount][256] = {\n";
    for (const DfaState& state : dfa.states) {
        out << "    {";
        for (std::size_t symbol = 0; symbol < 256; ++symbol) {
            if (symbol != 0)
                out << ", ";
            out << state.trans[symbol];
        }
        out << "},\n";
    }
    out << "};\n\n";

    if (keyword_kinds.empty()) {
        out << "const KeywordEntry* kKeywords = nullptr;\n"
            << "constexpr int kKeywordCount = 0;\n\n";
    } else {
        out << "const KeywordEntry kKeywords[] = {\n";
        for (std::size_t i = 0; i < keyword_kinds.size(); ++i) {
            out << "    {\"" << spec.keywords[i] << "\", " << keyword_kinds[i] << "},\n";
        }
        out << "};\n";
        out << "constexpr int kKeywordCount = " << keyword_kinds.size() << ";\n\n";
    }

    out << "}  // namespace\n\n"
        << "const LexerTables& lexer_tables() {\n"
        << "    static const LexerTables tables = {kStateCount, kStartState, kKindByState,\n"
        << "                                      &kTransition[0][0], kKeywords, kKeywordCount};\n"
        << "    return tables;\n"
        << "}\n\n"
        << "}  // namespace mc::front\n";

    code = out.str();
    return true;
}

}  // namespace mc::lexgen
