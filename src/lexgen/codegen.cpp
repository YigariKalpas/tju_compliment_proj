#include "lexgen/lexgen_internal.h"

#include <array>
#include <set>
#include <sstream>
#include <string>

namespace mc::lexgen {
int token_kind_of(std::string_view name, bool* known) {
    const BuiltinTokenInfo* info = builtin_token_by_name(name);
    *known = info != nullptr && info->declarable && !info->keyword;
    return *known ? info->id : -1;
}

int keyword_kind_of(std::string_view text, bool* known) {
    const BuiltinTokenInfo* info = builtin_token_by_name(text);
    *known = info != nullptr && info->declarable && info->keyword;
    return *known ? info->id : -1;
}

bool emit_scanner(const LexSpec& spec, const TokenTable& tokens, const Dfa& dfa, std::string& code,
                  DiagnosticSink& diags) {
    const std::set<std::string> skips(spec.skips.begin(), spec.skips.end());
    std::set<std::string> rule_tokens;
    for (const LexRule& rule : spec.rules)
        rule_tokens.insert(rule.token);

    for (std::size_t i = 0; i < spec.skips.size(); ++i) {
        const std::string& skip = spec.skips[i];
        if (rule_tokens.count(skip) == 0) {
            const SourceLocation loc =
                i < spec.skipLocations.size() ? spec.skipLocations[i] : SourceLocation{};
            diags.error(codes::kGeneratorInput, "%skip 引用了未定义的规则: " + skip, loc.line, loc.column);
            return false;
        }
    }

    std::vector<int> keyword_kinds;
    for (std::size_t i = 0; i < spec.keywords.size(); ++i) {
        const std::string& keyword = spec.keywords[i];
        const TokenEntry* entry = tokens.find(keyword);
        if (entry == nullptr || !entry->keyword) {
            const SourceLocation loc =
                i < spec.keywordLocations.size() ? spec.keywordLocations[i] : SourceLocation{};
            diags.error(codes::kGeneratorInput, "%keyword 未映射到共享 token 表: " + keyword, loc.line,
                        loc.column);
            return false;
        }
        keyword_kinds.push_back(entry->id);
    }

    // 每条规则都必须能映射（skip 规则除外），否则生成出来的表会带非法 kind。
    for (const LexRule& rule : spec.rules) {
        if (skips.count(rule.token) != 0)
            continue;
        const TokenEntry* entry = tokens.find(rule.token);
        if (entry == nullptr || entry->keyword) {
            diags.error(codes::kGeneratorInput, "规则未映射到共享 token 表: " + rule.token, rule.line,
                        rule.column);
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
        const TokenEntry* entry = tokens.find(token);
        kind_by_state[i] = entry != nullptr ? entry->id : kNoAccept;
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

std::string emit_token_kinds(const TokenTable& tokens) {
    static const std::array<const char*, kBuiltinTokenCount> kEnumNames = {
        "KwInt", "KwIf",   "KwElse", "KwWhile", "KwRead", "KwWrite", "Ident", "Number", "Assign", "Eq",
        "Ne",    "Lt",     "Le",     "Gt",      "Ge",     "Plus",    "Minus", "Star",   "Slash",  "Land",
        "Lor",   "Lparen", "Rparen", "Lbrace",  "Rbrace", "Semi",    "Eof",   "Error",
    };
    std::ostringstream out;
    out << "// GENERATED - DO NOT EDIT\n"
        << "// 由 mc-gen 根据 .lex 声明与共享 TokenTable 生成；请重新运行 mc-gen 更新。\n"
        << "#pragma once\n\n"
        << "namespace mc {\n\n"
        << "// 内建 0-27 保留名称与数值不变；自定义 token 从 28 起按 .lex 声明行列顺序追加。\n"
        << "enum class TokenKind {\n";
    for (const char* name : kEnumNames)
        out << "    " << name << ",\n";
    for (const TokenEntry& entry : tokens.entries) {
        if (entry.id >= kBuiltinTokenCount)
            out << "    Custom" << entry.id << ",\n";
    }
    out << "};\n\n"
        << "}  // namespace mc\n";
    return out.str();
}

std::string emit_token_table(const TokenTable& tokens) {
    std::vector<const TokenEntry*> custom;
    for (const TokenEntry& entry : tokens.entries)
        if (entry.id >= kBuiltinTokenCount)
            custom.push_back(&entry);

    std::ostringstream out;
    out << "// GENERATED - DO NOT EDIT\n"
        << "// 由 mc-gen 根据 .lex 声明生成的共享 token 名称/编号查询。\n"
        << "#include \"front/token.h\"\n\n"
        << "#include <string_view>\n\n"
        << "namespace mc {\nnamespace {\n\n"
        << "constexpr int kBuiltinTokenCount = " << kBuiltinTokenCount << ";\n\n"
        << "struct TokenInfo {\n"
        << "    const char* grammar;\n"
        << "    const char* display;\n"
        << "};\n\n"
        << "const TokenInfo kBuiltin[kBuiltinTokenCount] = {\n";
    for (const BuiltinTokenInfo& token : builtin_tokens()) {
        out << "    {";
        if (token.name != nullptr)
            out << "\"" << token.name << "\"";
        else
            out << "nullptr";
        out << ", \"" << token.display << "\"},\n";
    }
    out << "};\n\n"
        << "struct DeclaredInfo {\n"
        << "    const char* name;\n"
        << "    int id;\n"
        << "    bool keyword;\n"
        << "};\n\n"
        << "const DeclaredInfo kDeclared[] = {\n";
    if (tokens.entries.empty()) {
        out << "    {nullptr, -1, false},\n";
    } else {
        for (const TokenEntry& entry : tokens.entries) {
            out << "    {\"" << entry.name << "\", " << entry.id << ", " << (entry.keyword ? "true" : "false")
                << "},\n";
        }
    }
    out << "};\n"
        << "constexpr int kDeclaredCount = " << tokens.entries.size() << ";\n\n"
        << "struct CustomInfo {\n"
        << "    int id;\n"
        << "    const char* grammar;\n"
        << "    const char* display;\n"
        << "};\n\n"
        << "const CustomInfo kCustom[] = {\n";
    if (custom.empty()) {
        out << "    {-1, nullptr, nullptr},\n";
    } else {
        for (const TokenEntry* entry : custom) {
            out << "    {" << entry->id << ", \"" << entry->name << "\", \"" << entry->display << "\"},\n";
        }
    }
    out << "};\n"
        << "constexpr int kCustomCount = " << custom.size() << ";\n\n"
        << "}  // namespace\n\n"
        << "const char* grammar_name(TokenKind kind) {\n"
        << "    const int id = static_cast<int>(kind);\n"
        << "    if (id >= 0 && id < kBuiltinTokenCount)\n"
        << "        return kBuiltin[id].grammar;\n"
        << "    for (int i = 0; i < kCustomCount; ++i) {\n"
        << "        if (kCustom[i].id == id)\n"
        << "            return kCustom[i].grammar;\n"
        << "    }\n"
        << "    return nullptr;\n"
        << "}\n\n"
        << "const char* to_string(TokenKind kind) {\n"
        << "    const int id = static_cast<int>(kind);\n"
        << "    if (id >= 0 && id < kBuiltinTokenCount)\n"
        << "        return kBuiltin[id].display;\n"
        << "    for (int i = 0; i < kCustomCount; ++i) {\n"
        << "        if (kCustom[i].id == id)\n"
        << "            return kCustom[i].display;\n"
        << "    }\n"
        << "    return \"<?>\";\n"
        << "}\n\n"
        << "std::optional<TokenKind> token_kind_by_name(std::string_view name) {\n"
        << "    if (name == \"$\")\n"
        << "        return TokenKind::Eof;\n"
        << "    for (int i = 0; i < kDeclaredCount; ++i) {\n"
        << "        if (name == kDeclared[i].name)\n"
        << "            return static_cast<TokenKind>(kDeclared[i].id);\n"
        << "    }\n"
        << "    return std::nullopt;\n"
        << "}\n\n"
        << "std::optional<TokenKind> keyword_kind(std::string_view text) {\n"
        << "    for (int i = 0; i < kDeclaredCount; ++i) {\n"
        << "        if (kDeclared[i].keyword && text == kDeclared[i].name)\n"
        << "            return static_cast<TokenKind>(kDeclared[i].id);\n"
        << "    }\n"
        << "    return std::nullopt;\n"
        << "}\n\n"
        << "}  // namespace mc\n";
    return out.str();
}

}  // namespace mc::lexgen
