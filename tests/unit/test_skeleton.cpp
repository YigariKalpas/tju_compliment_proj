// 骨架断言：尚未实现的模块入口显式抛出 logic_error。
// 这样"沉默的空实现"不会悄悄通过评审 —— 实现模块时把这些用例换成真断言。
#include "tinytest.h"

#include <stdexcept>

#include "front/parser.h"
#include "parsegen/parsegen.h"

TEST(skeleton_parsegen_is_explicit_todo) {
    mc::DiagnosticSink diags;
    CHECK_THROW(mc::parsegen::generate("specs/mini-c.y", "gen", diags), std::logic_error);
}

TEST(skeleton_front_parser_is_explicit_todo) {
    mc::DiagnosticSink diags;
    mc::AstArena arena;
    CHECK_THROW(mc::parse("int n;", diags, arena), std::logic_error);
}
