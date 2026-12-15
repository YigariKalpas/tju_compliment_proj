#include "parsegen/table.h"

namespace mc::parsegen {
using front::Action;
using front::ActionKind;

namespace {
// 仅允许 mini-C 的短 if 归约和长 if 继续读 else 发生冲突。
// 仅凭列名为 else 就移进，会掩盖用户文法中无关的二义性。
bool dangling_else(const Grammar& g, const LRState& state, SymbolId token,
                   const std::vector<Action>& options) {
    if (g.symbols[token].name != "else" || options.size() != 2 || options[0].kind != ActionKind::Shift ||
        options[1].kind != ActionKind::Reduce)
        return false;

    const auto& shortIf = g.productions[options[1].index];
    if (g.symbols[shortIf.lhs].name != "IfStmt")
        return false;
    const std::vector<std::string> pattern{"if", "LPAREN", "Expr", "RPAREN", "Statement"};
    if (shortIf.rhs.size() != pattern.size())
        return false;
    for (std::size_t i = 0; i < pattern.size(); ++i)
        if (g.symbols[shortIf.rhs[i]].name != pattern[i])
            return false;

    auto longRhs = shortIf.rhs;
    longRhs.push_back(token);
    longRhs.push_back(shortIf.rhs.back());
    for (const auto& item : state.items) {
        const auto& rule = g.productions[item.rule];
        if (item.dot == shortIf.rhs.size() && rule.lhs == shortIf.lhs && rule.rhs == longRhs)
            return true;
    }
    return false;
}
}  // namespace

TableResult build_table(const AugmentedGrammar& aug, const Automaton& states) {
    TableResult result;
    const auto& g = aug.grammar;
    for (std::size_t id = 0; id < aug.startRule; ++id) {
        const auto& p = g.productions[id];
        front::ParserRule rule{g.symbols[p.lhs].name, {}};
        for (auto x : p.rhs)
            rule.rhs.push_back(g.symbols[x].name);
        result.tables.rules.push_back(rule);
    }
    result.tables.rows.resize(states.size());
    for (std::size_t i = 0; i < states.size(); ++i) {
        auto& row = result.tables.rows[i];
        // 先收集整行的候选动作，防止后写的归约把移进覆盖。
        std::map<SymbolId, std::vector<Action>> candidates;
        for (const auto& [x, target] : states[i].edges) {
            if (g.symbols[x].terminal)
                candidates[x].push_back({ActionKind::Shift, target});
            else
                row.goTo.emplace(g.symbols[x].name, target);
        }
        for (const auto& item : states[i].items) {
            if (item.dot != g.productions[item.rule].rhs.size())
                continue;
            // 完成项只在自己的展望符这一列归约，增广完成项在 $ 接受。
            if (item.rule == aug.startRule)
                candidates[aug.eof].push_back({ActionKind::Accept, 0});
            else
                candidates[item.lookahead].push_back({ActionKind::Reduce, item.rule});
        }
        for (const auto& [x, choices] : candidates) {
            const auto& token = g.symbols[x].name;
            if (choices.size() > 1) {
                const bool resolve = result.conflicts.empty() && dangling_else(g, states[i], x, choices);
                result.conflicts.push_back({i, token, choices, resolve});
                if (!resolve)
                    continue;
            }
            row.action.emplace(token, choices.front());
        }
    }
    return result;
}

bool TableResult::valid() const {
    return conflicts.empty() || (conflicts.size() == 1 && conflicts.front().shiftElse);
}

std::string action_text(const Action& action) {
    if (action.kind == ActionKind::Accept)
        return "acc";
    std::string text = action.kind == ActionKind::Shift ? "s" : "r";
    text += std::to_string(action.index);
    return text;
}

std::string conflict_text(const Conflict& conflict) {
    std::string text = "conflict I" + std::to_string(conflict.state) + " " + conflict.token;
    for (const auto& action : conflict.choices)
        text += " " + action_text(action);
    return text + (conflict.shiftElse ? " -> shift" : " -> reject");
}
}  // namespace mc::parsegen
