#include "parsegen/parsegen.h"

#include <filesystem>
#include <fstream>

#include "parsegen/table.h"

namespace mc::parsegen {
namespace {
const char* action_name(front::ActionKind kind) {
    if (kind == front::ActionKind::Shift)
        return "Shift";
    if (kind == front::ActionKind::Reduce)
        return "Reduce";
    return "Accept";
}

// 符号名由文法读取器限制为 ASCII 标识符。按状态号和列名固定顺序写出。
void emit(std::ostream& out, const front::ParserTables& tables) {
    out << "// GENERATED - DO NOT EDIT\n"
        << "// Project build: mc-gen specs/mini-c.lex specs/mini-c.y --out gen\n"
        << "#include \"front/parser_tables.h\"\n\n"
        << "namespace mc::front {\n"
        << "const ParserTables& parser_tables() {\n"
        << "    static const ParserTables tables = {\n"
        << "        { // productions\n";
    for (const auto& rule : tables.rules) {
        out << "            {\"" << rule.lhs << "\", {";
        for (std::size_t i = 0; i < rule.rhs.size(); ++i)
            out << (i == 0 ? "" : ", ") << "\"" << rule.rhs[i] << "\"";
        out << "}},\n";
    }
    out << "        },\n        { // states\n";
    for (std::size_t i = 0; i < tables.rows.size(); ++i) {
        out << "            { // I" << i << "\n                { // ACTION\n";
        for (const auto& [token, action] : tables.rows[i].action)
            out << "                    {\"" << token << "\", {ActionKind::" << action_name(action.kind)
                << ", " << action.index << "}},\n";
        out << "                },\n                { // GOTO\n";
        for (const auto& [symbol, dest] : tables.rows[i].goTo)
            out << "                    {\"" << symbol << "\", " << dest << "},\n";
        out << "                }\n            },\n";
    }
    out << "        }\n    };\n    return tables;\n}\n}  // namespace mc::front\n";
}
}  // namespace

bool generate_impl(const std::string& grammarPath, const std::string& outDir, const TokenTable* tokens,
                   DiagnosticSink& diags) {
    const auto input = read_grammar_file(grammarPath, diags);
    if (!input)
        return false;
    if (tokens != nullptr) {
        for (const auto& symbol : input->symbols) {
            if (!symbol.terminal)
                continue;
            if (!tokens->contains(symbol.name)) {
                diags.error(codes::kGeneratorInput, "未在词法规则中声明的 token: " + symbol.name,
                            symbol.location.line, symbol.location.column);
                return false;
            }
        }
    }
    const auto aug = augment(*input);
    const auto first = compute_first(aug.grammar);
    const auto lalr = merge_lalr(build_lr1(aug, first));
    const auto result = build_table(aug, lalr);
    for (const auto& conflict : result.conflicts) {
        if (conflict.shiftElse)
            continue;
        std::string message = "分析表冲突 " + conflict_text(conflict);
        GrammarLocation location{0, 0};
        for (const auto& choice : conflict.choices) {
            if (choice.kind == front::ActionKind::Reduce) {
                const auto& rule = input->productions.at(choice.index);
                location = rule.location;
                message += " [" + action_text(choice) + " " + input->symbols[rule.lhs].name + " 第" +
                           std::to_string(location.line) + "行]";
            }
        }
        diags.error(codes::kGeneratorInput, message, location.line, location.column);
    }
    if (!result.valid())
        return false;

    const auto path = std::filesystem::u8path(outDir) / "parser.gen.cpp";
    std::ofstream output(path, std::ios::binary);
    if (!output) {
        diags.error(codes::kGeneratorInput, "无法打开输出文件 " + path.u8string());
        return false;
    }
    emit(output, result.tables);
    output.close();
    if (!output) {
        diags.error(codes::kGeneratorInput, "写入失败 " + path.u8string());
        return false;
    }
    return true;
}

bool generate(const std::string& grammarPath, const std::string& outDir, DiagnosticSink& diags) {
    return generate_impl(grammarPath, outDir, nullptr, diags);
}

bool generate(const std::string& grammarPath, const std::string& outDir, const TokenTable& tokens,
              DiagnosticSink& diags) {
    return generate_impl(grammarPath, outDir, &tokens, diags);
}

}  // namespace mc::parsegen
