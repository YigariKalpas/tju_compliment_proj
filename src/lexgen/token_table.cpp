#include "lexgen/lexgen_internal.h"

#include <algorithm>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mc::lexgen {
namespace {

enum class DeclKind { Keyword, Rule };

struct Declaration {
    std::string name;
    DeclKind kind = DeclKind::Rule;
    bool skip = false;
    int line = 0;
    int column = 0;
};

bool is_identifier(std::string_view name) {
    if (name.empty())
        return false;
    const auto is_start = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
    const auto is_part = [&](char c) { return is_start(c) || (c >= '0' && c <= '9'); };
    if (!is_start(name.front()))
        return false;
    for (char c : name.substr(1))
        if (!is_part(c))
            return false;
    return true;
}

bool reserved_name(std::string_view name) {
    return name == "Eof" || name == "Error";
}

}  // namespace

bool build_token_table(const LexSpec& spec, TokenTable& out, DiagnosticSink& diags) {
    out.entries.clear();

    std::map<std::string, std::size_t> rule_names;
    for (const LexRule& rule : spec.rules)
        rule_names.emplace(rule.token, rule.line);

    for (std::size_t i = 0; i < spec.skips.size(); ++i) {
        const std::string& skip = spec.skips[i];
        if (rule_names.count(skip) == 0) {
            const SourceLocation loc =
                i < spec.skipLocations.size() ? spec.skipLocations[i] : SourceLocation{0, 0};
            diags.error(codes::kGeneratorInput, "%skip 引用了未声明的规则: " + skip, loc.line, loc.column);
            return false;
        }
    }

    const std::vector<std::string> skip_names(spec.skips.begin(), spec.skips.end());
    const auto is_skip = [&](const std::string& name) {
        return std::find(skip_names.begin(), skip_names.end(), name) != skip_names.end();
    };

    std::vector<Declaration> declarations;
    declarations.reserve(spec.keywords.size() + spec.rules.size());
    for (std::size_t i = 0; i < spec.keywords.size(); ++i) {
        const SourceLocation loc =
            i < spec.keywordLocations.size() ? spec.keywordLocations[i] : SourceLocation{1, 0};
        declarations.push_back({spec.keywords[i], DeclKind::Keyword, false, loc.line, loc.column});
    }
    for (const LexRule& rule : spec.rules)
        declarations.push_back({rule.token, DeclKind::Rule, is_skip(rule.token), rule.line, rule.column});

    std::stable_sort(declarations.begin(), declarations.end(),
                     [](const Declaration& a, const Declaration& b) {
                         if (a.line != b.line)
                             return a.line < b.line;
                         return a.column < b.column;
                     });

    struct Seen {
        DeclKind kind = DeclKind::Rule;
    };
    std::map<std::string, Seen> seen;
    int next_custom_id = kBuiltinTokenCount;

    for (const Declaration& decl : declarations) {
        const std::string& name = decl.name;
        if (!is_identifier(name)) {
            diags.error(codes::kGeneratorInput, "非法 token 名称: " + name, decl.line, decl.column);
            return false;
        }
        if (reserved_name(name)) {
            diags.error(codes::kGeneratorInput, "不可声明的保留名称: " + name, decl.line, decl.column);
            return false;
        }

        const auto previous = seen.find(name);
        if (previous != seen.end()) {
            if (previous->second.kind != decl.kind) {
                diags.error(codes::kGeneratorInput, "关键字与规则名冲突: " + name, decl.line, decl.column);
            } else if (decl.kind == DeclKind::Keyword) {
                diags.error(codes::kGeneratorInput, "重复声明关键字: " + name, decl.line, decl.column);
            } else {
                diags.error(codes::kGeneratorInput, "重复声明规则: " + name, decl.line, decl.column);
            }
            return false;
        }

        const BuiltinTokenInfo* builtin = builtin_token_by_name(name);
        if (builtin != nullptr) {
            if (decl.skip) {
                diags.error(codes::kGeneratorInput, "skip 规则不能使用内建 token 名: " + name, decl.line,
                            decl.column);
                return false;
            }
            if (!builtin->declarable) {
                diags.error(codes::kGeneratorInput, "不可声明的保留名称: " + name, decl.line, decl.column);
                return false;
            }
            if (decl.kind == DeclKind::Keyword && !builtin->keyword) {
                diags.error(codes::kGeneratorInput, "关键字不能使用内建规则名: " + name, decl.line,
                            decl.column);
                return false;
            }
            if (decl.kind == DeclKind::Rule && builtin->keyword) {
                diags.error(codes::kGeneratorInput, "规则不能使用内建关键字名: " + name, decl.line,
                            decl.column);
                return false;
            }
            seen.emplace(name, Seen{decl.kind});
            TokenEntry entry;
            entry.id = builtin->id;
            entry.name = builtin->name;
            entry.display = builtin->display;
            entry.keyword = decl.kind == DeclKind::Keyword;
            entry.line = decl.line;
            entry.column = decl.column;
            out.entries.push_back(std::move(entry));
            continue;
        }

        seen.emplace(name, Seen{decl.kind});
        if (decl.skip)
            continue;
        TokenEntry entry;
        entry.id = next_custom_id++;
        entry.name = name;
        entry.display = name;
        entry.keyword = decl.kind == DeclKind::Keyword;
        entry.line = decl.line;
        entry.column = decl.column;
        out.entries.push_back(std::move(entry));
    }

    std::sort(out.entries.begin(), out.entries.end(),
              [](const TokenEntry& a, const TokenEntry& b) { return a.id < b.id; });
    return true;
}

}  // namespace mc::lexgen
