#include "parsegen/lr.h"

#include <stdexcept>
#include <tuple>

namespace mc::parsegen {

AugmentedGrammar augment(const Grammar& input) {
    AugmentedGrammar result{input, input.symbols.size(), input.productions.size()};
    auto& g = result.grammar;
    const auto& start = input.symbols.at(input.start);
    g.symbols.push_back({"$", true, {0, 0}});
    g.start = g.symbols.size();
    g.symbols.push_back({start.name + "'", false, {0, 0}});
    g.productions.push_back({g.start, {input.start}, {0, 0}, {start.location}});
    return result;
}

bool FirstSet::include(const FirstSet& alternative) {
    const auto oldSize = tokens.size();
    const bool wasNullable = nullable;
    tokens.insert(alternative.tokens.begin(), alternative.tokens.end());
    nullable = nullable || alternative.nullable;
    return oldSize != tokens.size() || wasNullable != nullable;
}

std::vector<FirstSet> initial_first(const Grammar& grammar) {
    std::vector<FirstSet> first(grammar.symbols.size());
    for (SymbolId id = 0; id < grammar.symbols.size(); ++id) {
        if (grammar.symbols[id].terminal)
            first[id].tokens.insert(id);
    }
    return first;
}

bool LRItem::operator<(const LRItem& other) const {
    return std::tie(rule, dot, lookahead) < std::tie(other.rule, other.dot, other.lookahead);
}

namespace {
const std::string& terminal_name(const Grammar& g, SymbolId id) {
    const auto& symbol = g.symbols.at(id);
    if (!symbol.terminal)
        throw std::invalid_argument("需要终结符，实际为 " + symbol.name);
    return symbol.name;
}
}  // namespace

std::string format_first(const Grammar& g, SymbolId symbol, const FirstSet& first) {
    std::string text = "FIRST " + g.symbols.at(symbol).name;
    for (auto id : first.tokens)
        text += " " + terminal_name(g, id);
    if (first.nullable)
        text += " ε";
    return text;
}

std::string format_item(const Grammar& g, const LRItem& item) {
    const auto& p = g.productions.at(item.rule);
    if (item.dot > p.rhs.size())
        throw std::out_of_range("点的位置超出产生式右部");
    std::string text = g.symbols.at(p.lhs).name + " ->";
    for (std::size_t i = 0; i <= p.rhs.size(); ++i) {
        if (i == item.dot)
            text += " .";
        if (i < p.rhs.size())
            text += " " + g.symbols.at(p.rhs[i]).name;
    }
    return text + ", " + terminal_name(g, item.lookahead);
}

}  // namespace mc::parsegen
