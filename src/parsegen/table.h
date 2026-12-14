#pragma once

#include "front/parser_tables.h"
#include "parsegen/lr.h"

namespace mc::parsegen {
struct Conflict {
    std::size_t state;
    std::string token;
    std::vector<front::Action> choices;
    bool shiftElse;
};

struct TableResult {
    front::ParserTables tables;
    std::vector<Conflict> conflicts;
    bool valid() const;
};

TableResult build_table(const AugmentedGrammar& aug, const Automaton& states);
std::string action_text(const front::Action& action);
std::string conflict_text(const Conflict& conflict);

}  // namespace mc::parsegen
