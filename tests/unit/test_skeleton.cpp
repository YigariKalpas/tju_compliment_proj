// 骨架断言：每个模块入口目前都是显式的 TODO 占位（抛 logic_error）。
// 这样"沉默的空实现"不会悄悄通过评审 —— 实现模块时把这些用例换成真断言。
#include "tinytest.h"

#include <sstream>
#include <stdexcept>

#include "front/parser.h"
#include "front/scanner.h"
#include "front/sema.h"
#include "ir/interp.h"
#include "ir/tac.h"
#include "lexgen/lexgen.h"
#include "parsegen/parsegen.h"

TEST(skeleton_lexgen_is_explicit_todo) {
    mc::DiagnosticSink diags;
    CHECK_THROW(mc::lexgen::generate("specs/mini-c.lex", "gen", diags), std::logic_error);
}

TEST(skeleton_parsegen_is_explicit_todo) {
    mc::DiagnosticSink diags;
    CHECK_THROW(mc::parsegen::generate("specs/mini-c.y", "gen", diags), std::logic_error);
}

TEST(skeleton_sema_is_explicit_todo) {
    mc::DiagnosticSink diags;
    mc::AstNode root;
    CHECK_THROW(mc::check(root, diags), std::logic_error);
}

TEST(skeleton_front_runtime_is_explicit_todo) {
    mc::DiagnosticSink diags;
    CHECK_THROW(mc::make_scanner("int n;", diags), std::logic_error);

    mc::AstArena arena;
    CHECK_THROW(mc::parse("int n;", diags, arena), std::logic_error);
}

TEST(skeleton_ir_is_explicit_todo) {
    mc::DiagnosticSink diags;
    mc::AstNode root;
    CHECK_THROW(mc::lower(root, diags), std::logic_error);

    mc::TacProgram program;
    std::istringstream in;
    std::ostringstream out;
    CHECK_THROW(mc::interpret(program, in, out), std::logic_error);
}
