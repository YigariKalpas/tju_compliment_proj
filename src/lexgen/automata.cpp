#include "lexgen/lexgen_internal.h"

#include <algorithm>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace mc::lexgen {
namespace {

int add_state(Nfa& nfa) {
    nfa.edges.emplace_back();
    nfa.acceptRule.push_back(-1);
    return static_cast<int>(nfa.edges.size()) - 1;
}

void add_epsilon(Nfa& nfa, int from, int to) {
    NfaEdge edge;
    edge.to = to;
    edge.epsilon = true;
    nfa.edges[static_cast<std::size_t>(from)].push_back(std::move(edge));
}

void add_chars(Nfa& nfa, int from, int to, const BitSet& chars) {
    NfaEdge edge;
    edge.to = to;
    edge.chars = chars;
    nfa.edges[static_cast<std::size_t>(from)].push_back(std::move(edge));
}

struct Frag {
    int start = -1;
    int accept = -1;
};

Frag build(Nfa& nfa, const ReNode& node) {
    switch (node.kind) {
    case ReKind::Empty: {
        const int start = add_state(nfa);
        const int accept = add_state(nfa);
        add_epsilon(nfa, start, accept);
        return {start, accept};
    }
    case ReKind::CharSet: {
        const int start = add_state(nfa);
        const int accept = add_state(nfa);
        add_chars(nfa, start, accept, node.chars);
        return {start, accept};
    }
    case ReKind::Concat: {
        if (node.kids.empty()) {
            const int single = add_state(nfa);
            return {single, single};
        }
        Frag result = build(nfa, *node.kids[0]);
        for (std::size_t i = 1; i < node.kids.size(); ++i) {
            const Frag next = build(nfa, *node.kids[i]);
            add_epsilon(nfa, result.accept, next.start);
            result.accept = next.accept;
        }
        return result;
    }
    case ReKind::Alt: {
        const int start = add_state(nfa);
        const int accept = add_state(nfa);
        for (const std::unique_ptr<ReNode>& kid : node.kids) {
            const Frag frag = build(nfa, *kid);
            add_epsilon(nfa, start, frag.start);
            add_epsilon(nfa, frag.accept, accept);
        }
        return {start, accept};
    }
    case ReKind::Star: {
        const int start = add_state(nfa);
        const int accept = add_state(nfa);
        const Frag frag = build(nfa, *node.kids[0]);
        add_epsilon(nfa, start, frag.start);
        add_epsilon(nfa, start, accept);
        add_epsilon(nfa, frag.accept, frag.start);
        add_epsilon(nfa, frag.accept, accept);
        return {start, accept};
    }
    case ReKind::Plus: {
        const int start = add_state(nfa);
        const int accept = add_state(nfa);
        const Frag frag = build(nfa, *node.kids[0]);
        add_epsilon(nfa, start, frag.start);
        add_epsilon(nfa, frag.accept, frag.start);
        add_epsilon(nfa, frag.accept, accept);
        return {start, accept};
    }
    case ReKind::Opt: {
        const int start = add_state(nfa);
        const int accept = add_state(nfa);
        const Frag frag = build(nfa, *node.kids[0]);
        add_epsilon(nfa, start, frag.start);
        add_epsilon(nfa, start, accept);
        add_epsilon(nfa, frag.accept, accept);
        return {start, accept};
    }
    }
    return {0, 0};
}

void epsilon_closure(const Nfa& nfa, BitSet& set) {
    std::vector<std::size_t> stack = set.toList();
    while (!stack.empty()) {
        const std::size_t state = stack.back();
        stack.pop_back();
        for (const NfaEdge& edge : nfa.edges[static_cast<std::size_t>(state)]) {
            if (!edge.epsilon || set.test(static_cast<std::size_t>(edge.to)))
                continue;
            set.add(static_cast<std::size_t>(edge.to));
            stack.push_back(edge.to);
        }
    }
}

DfaState make_dfa_state(const BitSet& nfa_states, std::size_t state_count) {
    DfaState state;
    state.nfaStates = nfa_states;
    state.nfaStates.resize(state_count);
    state.trans.fill(-1);
    return state;
}

}  // namespace

Nfa build_nfa(const std::vector<std::unique_ptr<ReNode>>& regexes) {
    Nfa nfa;
    const int global_start = add_state(nfa);
    for (std::size_t rule = 0; rule < regexes.size(); ++rule) {
        const Frag frag = build(nfa, *regexes[rule]);
        add_epsilon(nfa, global_start, frag.start);
        nfa.acceptRule[static_cast<std::size_t>(frag.accept)] = static_cast<int>(rule);
    }
    nfa.start = global_start;
    return nfa;
}

Dfa subset_construct(const Nfa& nfa) {
    const std::size_t state_count = nfa.edges.size();

    BitSet alphabet(256);
    for (const std::vector<NfaEdge>& edges : nfa.edges) {
        for (const NfaEdge& edge : edges) {
            if (!edge.epsilon)
                alphabet |= edge.chars;
        }
    }
    const std::vector<std::size_t> symbols = alphabet.toList();

    BitSet start_set(state_count);
    start_set.add(static_cast<std::size_t>(nfa.start));
    epsilon_closure(nfa, start_set);

    Dfa dfa;
    std::unordered_map<std::string, int> index;
    index.emplace(start_set.toHex(), 0);
    dfa.states.push_back(make_dfa_state(start_set, state_count));

    for (std::size_t current = 0; current < dfa.states.size(); ++current) {
        const std::vector<std::size_t> sources = dfa.states[current].nfaStates.toList();
        for (const std::size_t symbol : symbols) {
            BitSet moved(state_count);
            for (const std::size_t source : sources) {
                for (const NfaEdge& edge : nfa.edges[source]) {
                    if (!edge.epsilon && edge.chars.test(symbol)) {
                        moved.add(static_cast<std::size_t>(edge.to));
                    }
                }
            }
            if (moved.empty())
                continue;
            epsilon_closure(nfa, moved);
            const std::string key = moved.toHex();
            const auto found = index.find(key);
            int target = -1;
            if (found == index.end()) {
                target = static_cast<int>(dfa.states.size());
                index.emplace(key, target);
                dfa.states.push_back(make_dfa_state(moved, state_count));
            } else {
                target = found->second;
            }
            dfa.states[current].trans[symbol] = target;
        }
    }

    for (DfaState& state : dfa.states) {
        int best = -1;
        for (const std::size_t nfa_state : state.nfaStates.toList()) {
            const int rule = nfa.acceptRule[nfa_state];
            if (rule < 0)
                continue;
            best = best < 0 ? rule : std::min(best, rule);
        }
        state.acceptRule = best;
    }
    dfa.start = 0;
    return dfa;
}

Dfa minimize(const Dfa& dfa) {
    const std::size_t count = dfa.states.size();
    if (count == 0)
        return dfa;

    std::map<int, int> rule_group;
    std::vector<int> group(count, 0);
    for (std::size_t i = 0; i < count; ++i) {
        const int rule = dfa.states[i].acceptRule;
        const auto inserted = rule_group.emplace(rule, static_cast<int>(rule_group.size()));
        group[i] = inserted.first->second;
    }

    std::map<std::string, int> ids;
    for (;;) {
        ids.clear();
        std::vector<int> next(count, 0);
        for (std::size_t i = 0; i < count; ++i) {
            std::string key = std::to_string(group[i]);
            for (std::size_t symbol = 0; symbol < 256; ++symbol) {
                const int target = dfa.states[i].trans[symbol];
                key += ',';
                key += std::to_string(target < 0 ? -1 : group[static_cast<std::size_t>(target)]);
            }
            const auto inserted = ids.emplace(key, static_cast<int>(ids.size()));
            next[i] = inserted.first->second;
        }
        if (next == group)
            break;
        group = next;
    }

    std::vector<int> representative(ids.size(), -1);
    for (std::size_t i = 0; i < count; ++i)
        representative[static_cast<std::size_t>(group[i])] = static_cast<int>(i);

    Dfa minimal;
    minimal.start = group[static_cast<std::size_t>(dfa.start)];
    minimal.states.resize(ids.size());
    for (std::size_t g = 0; g < ids.size(); ++g) {
        const std::size_t rep = static_cast<std::size_t>(representative[g]);
        minimal.states[g] = make_dfa_state(dfa.states[rep].nfaStates, dfa.states[rep].nfaStates.size());
        minimal.states[g].acceptRule = dfa.states[rep].acceptRule;
        for (std::size_t symbol = 0; symbol < 256; ++symbol) {
            const int target = dfa.states[rep].trans[symbol];
            minimal.states[g].trans[symbol] = target < 0 ? -1 : group[static_cast<std::size_t>(target)];
        }
    }
    return minimal;
}

}  // namespace mc::lexgen
