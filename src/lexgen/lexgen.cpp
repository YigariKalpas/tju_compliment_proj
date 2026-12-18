#include "lexgen/lexgen.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "lexgen/lexgen_internal.h"

namespace mc::lexgen {
namespace {

std::string_view trim_left(std::string_view text) {
    std::size_t i = 0;
    while (i < text.size() && (text[i] == ' ' || text[i] == '\t'))
        ++i;
    return text.substr(i);
}

std::string_view trim_right(std::string_view text) {
    std::size_t n = text.size();
    while (n > 0 && (text[n - 1] == ' ' || text[n - 1] == '\t' || text[n - 1] == '\r'))
        --n;
    return text.substr(0, n);
}

std::string_view trim(std::string_view text) {
    return trim_right(trim_left(text));
}

void collect_words(std::string_view raw, std::size_t start, int line_no, std::vector<std::string>& words,
                   std::vector<SourceLocation>& locations) {
    std::size_t i = start;
    while (i < raw.size()) {
        while (i < raw.size() && (raw[i] == ' ' || raw[i] == '\t'))
            ++i;
        if (i >= raw.size())
            break;
        const std::size_t begin = i;
        while (i < raw.size() && raw[i] != ' ' && raw[i] != '\t')
            ++i;
        words.emplace_back(raw.substr(begin, i - begin));
        locations.push_back({line_no, static_cast<int>(begin) + 1});
    }
}

bool write_text_file(const std::filesystem::path& path, const std::string& text, DiagnosticSink& diags) {
    const std::string display = path.u8string();
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        diags.error(codes::kGeneratorInput, "无法写入生成文件: " + display, 0, 0);
        return false;
    }
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!output.good()) {
        diags.error(codes::kGeneratorInput, "写出生成文件失败: " + display, 0, 0);
        return false;
    }
    output.close();
    if (!output) {
        diags.error(codes::kGeneratorInput, "写出生成文件失败: " + display, 0, 0);
        return false;
    }
    return true;
}

}  // namespace

bool parse_spec(std::string_view text, LexSpec& spec, DiagnosticSink& diags) {
    std::size_t pos = 0;
    int line_no = 0;
    while (pos < text.size()) {
        ++line_no;
        const std::size_t eol = text.find('\n', pos);
        std::string_view raw = eol == std::string_view::npos ? text.substr(pos) : text.substr(pos, eol - pos);
        pos = eol == std::string_view::npos ? text.size() : eol + 1;
        if (!raw.empty() && raw.back() == '\r')
            raw.remove_suffix(1);

        const std::size_t first = raw.find_first_not_of(" \t");
        if (first == std::string_view::npos || raw[first] == '#')
            continue;
        const std::string_view line = raw.substr(first);

        if (line.substr(0, 8) == "%keyword") {
            collect_words(raw, first + 8, line_no, spec.keywords, spec.keywordLocations);
            continue;
        }
        if (line.substr(0, 5) == "%skip") {
            collect_words(raw, first + 5, line_no, spec.skips, spec.skipLocations);
            continue;
        }

        const std::size_t split = line.find_first_of(" \t");
        if (split == std::string_view::npos) {
            diags.error(codes::kGeneratorInput, "规则行缺少正规式: " + std::string(line), line_no, 0);
            return false;
        }
        LexRule rule;
        rule.token = std::string(line.substr(0, split));
        rule.pattern = std::string(trim(line.substr(split)));
        rule.line = line_no;
        rule.column = static_cast<int>(first) + 1;
        if (rule.pattern.empty()) {
            diags.error(codes::kGeneratorInput, "规则 " + rule.token + " 的正规式为空", line_no, 0);
            return false;
        }
        spec.rules.push_back(std::move(rule));
    }
    return true;
}

bool compile_spec(const std::string& spec_path, DiagnosticSink& diags, CompiledLex& out) {
    // 路径按 UTF-8 解释：Windows 下 std::ifstream(std::string) 会按 ANSI 代码页打开，
    // 中文目录/文件名在非中文 ACP 或调用方直接传 UTF-8 时失败，故统一走 u8path。
    const std::filesystem::path input_path = std::filesystem::u8path(spec_path);
    std::ifstream input(input_path, std::ios::binary);
    if (!input) {
        diags.error(codes::kGeneratorInput, "无法打开规则文件: " + spec_path, 0, 0);
        return false;
    }
    const std::string text((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());

    LexSpec spec;
    if (!parse_spec(text, spec, diags))
        return false;
    if (spec.rules.empty()) {
        diags.error(codes::kGeneratorInput, "规则文件里没有任何规则: " + spec_path, 0, 0);
        return false;
    }
    TokenTable tokens;
    if (!build_token_table(spec, tokens, diags))
        return false;

    std::vector<std::unique_ptr<ReNode>> regexes;
    regexes.reserve(spec.rules.size());
    for (const LexRule& rule : spec.rules) {
        auto regex = parse_regex(rule.pattern, rule.line, diags);
        if (regex == nullptr)
            return false;
        regexes.push_back(std::move(regex));
    }

    out.spec = std::move(spec);
    out.tokens = std::move(tokens);
    out.nfa = build_nfa(regexes);
    out.dfa = subset_construct(out.nfa);
    out.minDfa = minimize(out.dfa);
    return true;
}

bool generate(const std::string& spec_path, const std::string& out_dir, DiagnosticSink& diags) {
    TokenTable tokens;
    return generate(spec_path, out_dir, tokens, diags);
}

bool generate(const std::string& spec_path, const std::string& out_dir, TokenTable& tokens,
              DiagnosticSink& diags) {
    CompiledLex compiled;
    if (!compile_spec(spec_path, diags, compiled))
        return false;

    std::string lexer_code;
    if (!emit_scanner(compiled.spec, compiled.tokens, compiled.minDfa, lexer_code, diags))
        return false;
    const std::string kinds_code = emit_token_kinds(compiled.tokens);
    const std::string table_code = emit_token_table(compiled.tokens);

    const std::filesystem::path out_path = std::filesystem::u8path(out_dir);
    if (!write_text_file(out_path / "lexer.gen.cpp", lexer_code, diags))
        return false;
    if (!write_text_file(out_path / "token_kinds.gen.h", kinds_code, diags))
        return false;
    if (!write_text_file(out_path / "token_table.gen.cpp", table_code, diags))
        return false;
    tokens = compiled.tokens;
    return true;
}

}  // namespace mc::lexgen
