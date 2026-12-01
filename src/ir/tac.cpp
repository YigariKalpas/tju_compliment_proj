#include "ir/tac.h"

#include <stdexcept>

namespace mc {

TacProgram lower(const AstNode& root, DiagnosticSink& diags) {
    (void)root;
    (void)diags;
    throw std::logic_error("TODO(C/ir-tac): TAC 发射与回填尚未实现");
}

}  // namespace mc
