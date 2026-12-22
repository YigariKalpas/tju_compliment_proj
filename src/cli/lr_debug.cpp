// 逐步打印语法生成器的真实结果，供调试和手算核对。
#include <iostream>

#include "cli/args.h"
#include "parsegen/table.h"

using namespace mc::parsegen;

#ifdef _WIN32
int wmain(int argc, wchar_t** raw) {
#else
int main(int argc, char** raw) {
#endif
    const auto argv = mc::cli::utf8_args(argc, raw);
    const std::string mode = argc == 3 ? argv[2] : "";
    if (mode != "--first" && mode != "--lr1" && mode != "--lalr" && mode != "verbose" &&
        mode != "--summary") {
        std::cerr << "用法: lr-debug 文件.y --first|--lr1|--lalr|verbose|--summary\n";
        return 1;
    }
    mc::DiagnosticSink diags;
    const auto input = read_grammar_file(argv[1], diags);
    if (!input) {
        for (const auto& d : diags.all())
            std::cerr << d.format() << '\n';
        return 1;
    }

    const auto aug = augment(*input);
    const auto& g = aug.grammar;
    const auto first = compute_first(g);
    if (mode != "--summary") {
        for (SymbolId id = 0; id < input->symbols.size(); ++id)
            if (!g.symbols[id].terminal)
                std::cout << format_first(g, id, first[id]) << '\n';
    }
    if (mode == "--first")
        return 0;

    auto states = build_lr1(aug, first);
    std::cout << "LR1 " << states.size();
    if (mode != "--lr1") {
        states = merge_lalr(states);
        std::cout << " LALR " << states.size();
    }
    std::cout << '\n';
    const bool showTable = mode == "verbose" || mode == "--summary";
    TableResult result;
    if (showTable)
        result = build_table(aug, states);
    if (mode != "--summary") {
        for (std::size_t i = 0; i < states.size(); ++i) {
            std::cout << "I" << i << '\n';
            for (const auto& item : states[i].items)
                std::cout << "  " << format_item(g, item) << '\n';
            if (showTable) {
                const auto& row = result.tables.rows[i];
                for (const auto& [name, action] : row.action)
                    std::cout << "  ACTION " << name << " " << action_text(action) << '\n';
                for (const auto& [name, dest] : row.goTo)
                    std::cout << "  GOTO " << name << " " << dest << '\n';
            } else {
                for (const auto& [id, dest] : states[i].edges)
                    std::cout << "  EDGE " << g.symbols[id].name << " " << dest << '\n';
            }
        }
    }
    if (showTable) {
        for (const auto& conflict : result.conflicts)
            std::cout << conflict_text(conflict) << '\n';
        std::cout << "conflicts " << result.conflicts.size() << '\n';
        if (!result.valid())
            return 2;
    }
    return 0;
}
