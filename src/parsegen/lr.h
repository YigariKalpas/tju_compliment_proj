#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "parsegen/grammar.h"

namespace mc::parsegen {

// 只在独立副本中增广。原始文法编号和源位置保持不变。
struct AugmentedGrammar {
    Grammar grammar;
    SymbolId eof;
    std::size_t startRule;
};
AugmentedGrammar augment(const Grammar& input);

struct FirstSet {
    std::set<SymbolId> tokens;
    bool nullable = false;  // ε 不分配符号编号

    // 并入一个完整候选式的结果。仅当本集合实际扩大时返回 true。
    bool include(const FirstSet& alternative);
};

// 表的下标沿用 SymbolId。初始时只有终结符有已知的 FIRST。
std::vector<FirstSet> initial_first(const Grammar& grammar);
std::vector<FirstSet> compute_first(const Grammar& grammar);
// 求右部从 begin 开始的符号串的 FIRST。空后缀可空。
FirstSet first_suffix(const std::vector<FirstSet>& first, const Production& rule, std::size_t begin);

struct LRItem {
    std::size_t rule;
    std::size_t dot;  // 点左边已有几个符号，空产生式只有位置 0
    SymbolId lookahead;
    bool operator<(const LRItem& other) const;
};
using ItemSet = std::set<LRItem>;

struct LRState {
    ItemSet items;
    std::map<SymbolId, std::size_t> edges;
};
using Automaton = std::vector<LRState>;  // 初态编号固定为 0
Automaton build_lr1(const AugmentedGrammar& aug, const std::vector<FirstSet>& first);
Automaton merge_lalr(const Automaton& lr1);

// 调试用。越界或错误的符号类别表示构造逻辑有误，避免输出误导性的结果。
std::string format_first(const Grammar& grammar, SymbolId symbol, const FirstSet& first);
std::string format_item(const Grammar& grammar, const LRItem& item);

}  // namespace mc::parsegen
