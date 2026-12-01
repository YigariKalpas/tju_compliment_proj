#include "front/sema.h"

#include <stdexcept>

namespace mc {

void check(const AstNode& root, DiagnosticSink& diags) {
    (void)root;
    (void)diags;
    throw std::logic_error(
        "TODO(C/front-sema): 符号表与语义检查尚未实现（骨架占位，见 README §5 C 线）");
}

}  // namespace mc
