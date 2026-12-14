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

std::vector<std::string> split_words(std::string_view text) {
    std::vector<std::string> words;
    std::string_view rest = trim_left(text);
    while (!rest.empty()) {
        std::size_t i = 0;
        while (i < rest.size() && rest[i] != ' ' && rest[i] != '\t')
            ++i;
        words.emplace_back(rest.substr(0, i));
        rest = trim_left(rest.substr(i));
    }
    return words;
}

}  // namespace

bool parse_spec(std::string_view text, LexSpec& spec, DiagnosticSink& diags) {
    std::size_t pos = 0;
    int line_no = 0;
    while (pos < text.size()) {
        ++line_no;
        const std::size_t eol = text.find('\n', pos);
        const std::string_view raw =
            eol == std::string_view::npos ? text.substr(pos) : text.substr(pos, eol - pos);
        pos = eol == std::string_view::npos ? text.size() : eol + 1;

        const std::string_view line = trim(raw);
        if (line.empty() || line[0] == '#')
            continue;

        if (line.substr(0, 8) == "%keyword") {
            for (const std::string& word : split_words(line.substr(8)))
                spec.keywords.push_back(word);
            continue;
        }
        if (line.substr(0, 5) == "%skip") {
            for (const std::string& word : split_words(line.substr(5)))
                spec.skips.push_back(word);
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

    std::vector<std::unique_ptr<ReNode>> regexes;
    regexes.reserve(spec.rules.size());
    for (const LexRule& rule : spec.rules) {
        auto regex = parse_regex(rule.pattern, rule.line, diags);
        if (regex == nullptr)
            return false;
        regexes.push_back(std::move(regex));
    }

    out.spec = std::move(spec);
    out.nfa = build_nfa(regexes);
    out.dfa = subset_construct(out.nfa);
    out.minDfa = minimize(out.dfa);
    return true;
}

bool generate(const std::string& spec_path, const std::string& out_dir, DiagnosticSink& diags) {
    CompiledLex compiled;
    if (!compile_spec(spec_path, diags, compiled))
        return false;

    std::string code;
    if (!emit_scanner(compiled.spec, compiled.minDfa, code, diags))
        return false;

    std::filesystem::path out_path = std::filesystem::u8path(out_dir);
    out_path /= "lexer.gen.cpp";
    const std::string out_display = out_path.u8string();

    std::ofstream output(out_path, std::ios::binary | std::ios::trunc);
    if (!output) {
        diags.error(codes::kGeneratorInput, "无法写入生成文件: " + out_display, 0, 0);
        return false;
    }
    output.write(code.data(), static_cast<std::streamsize>(code.size()));
    if (!output.good()) {
        diags.error(codes::kGeneratorInput, "写出生成文件失败: " + out_display, 0, 0);
        return false;
    }
    return true;
}

}  // namespace mc::lexgen
