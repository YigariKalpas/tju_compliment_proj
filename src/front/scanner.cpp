#include "front/scanner.h"

#include <stdexcept>

namespace mc {

std::unique_ptr<Scanner> make_scanner(std::string_view source, DiagnosticSink& diags) {
    (void)source;
    (void)diags;
    throw std::logic_error("TODO(A/front-scanner): 扫描器实现尚未生成（gen/lexer.gen.cpp）");
}

}  // namespace mc
