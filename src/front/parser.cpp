#include "front/parser.h"

#include <stdexcept>

namespace mc {

ParseResult parse(std::string_view source, DiagnosticSink& diags, AstArena& arena) {
    (void)source;
    (void)diags;
    (void)arena;
    throw std::logic_error("TODO(B/front-parser): LALR(1) 驱动器尚未实现（gen/parser.gen.cpp）");
}

}  // namespace mc
