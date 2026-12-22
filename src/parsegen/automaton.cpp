#include "parsegen/lr.h"

#include <stdexcept>
#include <utility>

namespace mc::parsegen {
namespace {

using RuleIndex = std::vector<std::vector<std::size_t>>;

// 闭包：点后是非终结符 B，就把 B 的候选式加入当前状态。
ItemSet closure(const Grammar& g, const RuleIndex& rules, const std::vector<FirstSet>& first, ItemSet items) {
    // 新项也可能需要展开。每个不同的项只排队一次，左递归也能结束。
    std::vector<LRItem> queue(items.begin(), items.end());
    for (std::size_t head = 0; head < queue.size(); ++head) {
        const auto item = queue[head];
        const auto& p = g.productions[item.rule];
        if (item.dot == p.rhs.size())
            continue;
        const SymbolId next = p.rhs[item.dot];
        if (g.symbols[next].terminal)
            continue;

        // [A → α · B β, a] 中，B 后面可能出现的符号来自 FIRST(β a)。
        auto following = first_suffix(first, p, item.dot + 1);
        if (following.nullable)
            following.tokens.insert(item.lookahead);
        for (auto id : rules[next]) {
            for (auto token : following.tokens) {
                const LRItem prediction{id, 0, token};
                if (items.insert(prediction).second)
                    queue.push_back(prediction);
            }
        }
    }
    return items;
}

// 一次按点后符号分好组，每组右移后的项再求闭包就得到 GOTO(I, X)。
std::map<SymbolId, ItemSet> move_dot(const Grammar& g, const ItemSet& items) {
    std::map<SymbolId, ItemSet> groups;
    for (const auto& item : items) {
        const auto& rhs = g.productions[item.rule].rhs;
        if (item.dot < rhs.size())
            groups[rhs[item.dot]].insert({item.rule, item.dot + 1, item.lookahead});
    }
    return groups;
}

}  // namespace

Automaton build_lr1(const AugmentedGrammar& aug, const std::vector<FirstSet>& first) {
    const auto& g = aug.grammar;
    RuleIndex rules(g.symbols.size());
    for (std::size_t i = 0; i < g.productions.size(); ++i)
        rules[g.productions[i].lhs].push_back(i);

    Automaton states;
    std::map<ItemSet, std::size_t> numbers;
    auto add_state = [&](const ItemSet& seeds) {
        auto items = closure(g, rules, first, seeds);
        auto [it, inserted] = numbers.emplace(items, states.size());
        if (inserted)
            states.push_back({std::move(items), {}});
        return it->second;
    };

    add_state({{aug.startRule, 0, aug.eof}});
    for (std::size_t i = 0; i < states.size(); ++i) {
        const auto groups = move_dot(g, states[i].items);
        for (const auto& [symbol, seeds] : groups) {
            const auto target = add_state(seeds);
            // add_state 可能令 vector 扩容，因此重新用下标访问。
            states[i].edges[symbol] = target;
        }
    }
    return states;
}

Automaton merge_lalr(const Automaton& lr1) {
    // 去掉展望符，只比较产生式编号和点的位置。
    using Core = std::set<std::pair<std::size_t, std::size_t>>;
    std::map<Core, std::size_t> numbers;
    std::vector<std::size_t> group;
    Automaton merged;
    for (const auto& state : lr1) {
        Core core;
        for (const auto& item : state.items)
            core.emplace(item.rule, item.dot);
        auto [it, inserted] = numbers.emplace(core, merged.size());
        if (inserted)
            merged.emplace_back();
        group.push_back(it->second);
        // 同心项目的多个展望符仍各留一项，避免归约时漏列。
        merged[it->second].items.insert(state.items.begin(), state.items.end());
    }

    // 先确定全部组号，再重定向边，包括回到自身的边。
    for (std::size_t i = 0; i < lr1.size(); ++i) {
        auto& edges = merged[group[i]].edges;
        for (const auto& [symbol, target] : lr1[i].edges) {
            const auto dest = group.at(target);
            auto [it, inserted] = edges.emplace(symbol, dest);
            if (!inserted && it->second != dest)
                throw std::logic_error("同心项集合并后出现不一致的转移");
        }
    }
    return merged;
}
}  // namespace mc::parsegen
