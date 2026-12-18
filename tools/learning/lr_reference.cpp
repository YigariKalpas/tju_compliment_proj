// 教学对照实现，按步骤打印集合，供手算与正式生成器对照。
// 作为可选可执行程序构建，正式分析器不调用这里的算法。
#include "parsegen/lr.h"
#include <filesystem>
#include <iostream>
#include <map>
#include <set>
#include <tuple>

using namespace mc::parsegen;
using Symbols = std::set<SymbolId>;
using First = FirstSet;
// 从左到右，一旦有符号不能消失，后面的符号就不可能排到最前。
First prefix(const std::vector<First>& first, const Production& p, size_t begin) {
    First answer;
    for (size_t i = begin; i < p.rhs.size(); ++i) {
        const auto& part = first[p.rhs[i]];
        answer.tokens.insert(part.tokens.begin(), part.tokens.end());
        if (!part.nullable)
            return answer;
    }
    answer.nullable = true;
    return answer;
}

std::vector<First> findFirst(const Grammar& g, bool trace) {
    auto first = initial_first(g);
    size_t round = 0;
    bool changed = true;
    while (changed) {
        changed = false;
        ++round;
        if (trace)
            std::cout << "第 " << round << " 轮\n";
        for (size_t index = 0; index < g.productions.size(); ++index) {
            const auto& p = g.productions[index];
            First right = prefix(first, p, 0);
            First& left = first[p.lhs];
            auto before = trace ? format_first(g, p.lhs, left) : "";
            if (!left.include(right))
                continue;
            changed = true;
            if (trace) {
                std::cout << "  [" << index << "] " << g.symbols[p.lhs].name << " →";
                for (auto id : p.rhs)
                    std::cout << " " << g.symbols[id].name;
                if (p.rhs.empty())
                    std::cout << " ε";
                std::cout << "    " << before << "  ⇒  " << format_first(g, p.lhs, left) << "\n";
            }
        }
    }
    if (trace)
        std::cout << "  本轮没有变化，停止。\n\n";
    return first;
}

using Item = LRItem;
using State = ItemSet;
struct Machine {
    std::vector<State> states;
    std::vector<std::map<SymbolId, size_t>> edges;
};

State closure(const Grammar& g, const std::vector<First>& first, State items) {
    std::vector<Item> pending(items.begin(), items.end());
    for (size_t i = 0; i < pending.size(); ++i) {
        Item it = pending[i];
        const auto& p = g.productions[it.rule];
        if (it.dot == p.rhs.size())
            continue;
        auto next = p.rhs[it.dot];
        if (g.symbols[next].terminal)
            continue;
        // [X → α · B β, t] 预测 B 时，先看 β。只有 β 可空才传入 t。
        auto after = prefix(first, p, it.dot + 1);
        if (after.nullable)
            after.tokens.insert(it.lookahead);
        for (size_t j = 0; j < g.productions.size(); ++j) {
            if (g.productions[j].lhs != next)
                continue;
            for (auto token : after.tokens) {
                Item child{j, 0, token};
                if (items.insert(child).second)
                    pending.push_back(child);
            }
        }
    }
    return items;
}

Machine lr1(const Grammar& g, const std::vector<First>& first, SymbolId eof) {
    Machine m;
    State start = closure(g, first, {{g.productions.size() - 1, 0, eof}});
    m.states.push_back(start);
    std::map<State, size_t> ids;
    ids[start] = 0;
    for (size_t i = 0; i < m.states.size(); ++i) {
        m.edges.emplace_back();
        // GOTO：按点后符号分组，各自把点右移，再求闭包。
        std::map<SymbolId, State> moved;
        for (auto it : m.states[i]) {
            const auto& rhs = g.productions[it.rule].rhs;
            if (it.dot < rhs.size())
                moved[rhs[it.dot]].insert({it.rule, it.dot + 1, it.lookahead});
        }
        for (const auto& [x, seed] : moved) {
            State dest = closure(g, first, seed);
            if (!ids.count(dest)) {
                ids[dest] = m.states.size();
                m.states.push_back(dest);
            }
            m.edges[i][x] = ids.at(dest);
        }
    }
    return m;
}

Machine merge(const Machine& lr) {
    using Core = std::set<std::pair<size_t, size_t>>;
    std::map<Core, size_t> ids;
    std::vector<size_t> group;
    Machine m;
    for (const auto& state : lr.states) {
        Core core;
        for (auto it : state)
            core.insert({it.rule, it.dot});
        if (!ids.count(core)) {
            ids[core] = m.states.size();
            m.states.emplace_back();
            m.edges.emplace_back();
        }
        size_t id = ids.at(core);
        group.push_back(id);
        m.states[id].insert(state.begin(), state.end());
    }
    for (size_t i = 0; i < lr.states.size(); ++i)
        for (auto [x, j] : lr.edges[i]) {
            auto& row = m.edges[group[i]];
            if (row.count(x) && row.at(x) != group[j])
                throw std::logic_error("inconsistent GOTO");
            row[x] = group[j];
        }
    return m;
}

// 每格先保留全部候选动作，避免后写的动作覆盖前一个。
bool table(const Grammar& g, const Machine& m, bool verbose) {
    size_t conflicts = 0;
    bool valid = true;
    for (size_t i = 0; i < m.states.size(); ++i) {
        std::map<SymbolId, std::set<std::string>> actions;
        if (verbose)
            std::cout << "I" << i << "\n";
        for (auto [x, j] : m.edges[i]) {
            if (g.symbols[x].terminal)
                actions[x].insert("s" + std::to_string(j));
            else if (verbose)
                std::cout << "  GOTO " << g.symbols[x].name << " " << j << "\n";
        }
        for (auto it : m.states[i]) {
            const auto& p = g.productions[it.rule];
            if (verbose)
                std::cout << "  " << format_item(g, it) << "\n";
            if (it.dot == p.rhs.size())
                actions[it.lookahead].insert(
                    it.rule == g.productions.size() - 1 ? "acc" : "r" + std::to_string(it.rule));
        }
        for (const auto& [x, choices] : actions) {
            auto chosen = *choices.begin();
            if (choices.size() > 1) {
                ++conflicts;
                std::cout << "conflict I" << i << " " << g.symbols[x].name;
                for (const auto& a : choices)
                    std::cout << " " << a;
                // 仅放行规格中的短 if 和长 if：两式左部相同，长式多 else Statement。
                bool dangling = false;
                if (choices.size() == 2 && chosen[0] == 'r' && choices.rbegin()->at(0) == 's' &&
                    g.symbols[x].name == "else") {
                    auto shortId = std::stoul(chosen.substr(1));
                    const auto& brief = g.productions[shortId];
                    std::vector<std::string> names;
                    for (auto y : brief.rhs)
                        names.push_back(g.symbols[y].name);
                    if (g.symbols[brief.lhs].name == "IfStmt" &&
                        names == std::vector<std::string>{"if", "LPAREN", "Expr", "RPAREN", "Statement"}) {
                        auto longer = brief.rhs;
                        longer.push_back(x);
                        longer.push_back(brief.rhs.back());
                        for (auto it : m.states[i]) {
                            const auto& p = g.productions[it.rule];
                            if (p.lhs == brief.lhs && p.rhs == longer && it.dot == brief.rhs.size())
                                dangling = true;
                        }
                    }
                }
                if (dangling && conflicts == 1) {
                    chosen = *choices.rbegin();
                    std::cout << " -> shift\n";
                } else {
                    valid = false;
                    std::cout << " -> reject\n";
                    continue;
                }
            }
            if (verbose)
                std::cout << "  ACTION " << g.symbols[x].name << " " << chosen << "\n";
        }
    }
    std::cout << "conflicts " << conflicts << "\n";
    return valid;
}

void dump_machine(const Grammar& g, const Machine& m) {
    for (size_t i = 0; i < m.states.size(); ++i) {
        std::cout << "I" << i << "\n";
        for (const auto& item : m.states[i])
            std::cout << "  " << format_item(g, item) << "\n";
        for (auto [symbol, next] : m.edges[i])
            std::cout << "  EDGE " << g.symbols[symbol].name << " " << next << "\n";
    }
}

int run(const std::string& path, const std::string& mode) {
    mc::DiagnosticSink d;
    auto input = read_grammar_file(path, d);
    if (!input) {
        for (auto& e : d.all())
            std::cerr << e.format() << "\n";
        return 1;
    }
    const auto aug = augment(*input);
    const Grammar& g = aug.grammar;
    auto first = findFirst(g, mode == "--trace-first");
    for (size_t i = 0; i < aug.eof; ++i)
        if (!g.symbols[i].terminal)
            std::cout << format_first(g, i, first[i]) << "\n";
    if (mode == "--first" || mode == "--trace-first")
        return 0;
    auto lr = lr1(g, first, aug.eof);
    std::cout << "LR1 " << lr.states.size();
    if (mode == "--lr1") {
        std::cout << "\n";
        dump_machine(g, lr);
        return 0;
    }
    auto lalr = merge(lr);
    std::cout << " LALR " << lalr.states.size() << "\n";
    if (mode == "--lalr") {
        dump_machine(g, lalr);
        return 0;
    }
    return table(g, lalr, mode == "verbose") ? 0 : 2;
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
    if (argc < 2)
        return 1;
    // 路径在入口统一转成 UTF-8，支持中文目录和文件名。
    return run(std::filesystem::path(argv[1]).u8string(),
               argc > 2 ? std::filesystem::path(argv[2]).u8string() : "");
}
#else
int main(int argc, char** argv) {
    return argc < 2 ? 1 : run(argv[1], argc > 2 ? argv[2] : "");
}
#endif
