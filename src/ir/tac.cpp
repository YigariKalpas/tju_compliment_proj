#include "ir/tac.h"

#include <stdexcept>

namespace mc {

std::string format(const TacProgram& program) {
    std::string out;
    for (const Quad& quad : program.quads) {
        out += format(quad);
        out += '\n';
    }
    return out;
}

TacProgram lower(const AstNode& root, DiagnosticSink& diags) {
    (void)root;
    (void)diags;
    throw std::logic_error("TODO(C/ir-tac): TAC 发射与回填尚未实现");
}

}  // namespace mc
