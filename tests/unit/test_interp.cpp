#include "tinytest.h"

#include <iostream>
#include <limits>
#include <sstream>
#include <string>

#include "front/ast_arena.h"
#include "front/sema.h"
#include "ir/interp.h"

namespace {

struct CaptureErrors {
    std::ostringstream errors;
    std::streambuf* previous = std::cerr.rdbuf(errors.rdbuf());
    ~CaptureErrors() { std::cerr.rdbuf(previous); }
};

void expectSuccess(const mc::TacProgram& program, const std::string& input, const std::string& expected) {
    std::istringstream in(input);
    std::ostringstream out;
    CaptureErrors capture;
    CHECK_EQ(mc::interpret(program, in, out), 0);
    CHECK_EQ(out.str(), expected);
    CHECK_EQ(capture.errors.str(), "");
}

// 错误前的输出应保留，错误后的 write 不得执行。
void expectFailure(const mc::Quad& bad, const std::string& reason, const std::string& input = "") {
    mc::TacProgram program{{{"write", "1", "", ""}, bad, {"write", "2", "", ""}}};
    std::istringstream in(input);
    std::ostringstream out;
    CaptureErrors capture;
    CHECK(mc::interpret(program, in, out) != 0);
    CHECK_EQ(out.str(), "1\n");
    const std::string message = capture.errors.str();
    CHECK(message.find("TAC #2, " + bad.op) != std::string::npos);
    CHECK(message.find(reason) != std::string::npos);
}

const std::string kMin = std::to_string(std::numeric_limits<int>::min());
const std::string kMax = std::to_string(std::numeric_limits<int>::max());

// 即使条件不成立或指令不可达，非法标号也必须在第一次读写前报告。
void expectInvalidControl(const mc::Quad& bad, const std::string& reason) {
    mc::TacProgram program{{{"read", "", "", "x"},
                            {"write", "x", "", ""},
                            {"goto", "end", "", ""},
                            {"label", "start", "", ""},
                            bad,
                            {"label", "end", "", ""}}};
    std::istringstream in("42");
    std::ostringstream out;
    CaptureErrors capture;
    CHECK_EQ(mc::interpret(program, in, out), 1);
    CHECK_EQ(in.peek(), '4');
    CHECK_EQ(out.str(), "");
    CHECK(capture.errors.str().find("TAC #5, " + bad.op) != std::string::npos);
    CHECK(capture.errors.str().find(reason) != std::string::npos);
}

}  // namespace

TEST(interp_empty_program) {
    expectSuccess({}, "", "");
}

TEST(interp_handwritten_loop_and_conditional_exit) {
    mc::TacProgram program{{{"read", "", "", "n"},
                            {"=", "0", "", "sum"},
                            {"label", "loop", "", ""},
                            {">", "n", "0", "t1"},
                            {"ifFalse", "t1", "", "done"},
                            {"+", "sum", "n", "sum"},
                            {"-", "n", "1", "n"},
                            {"goto", "loop", "", ""},
                            {"label", "done", "", ""},
                            {"write", "sum", "", ""}}};
    expectSuccess(program, "4", "10\n");
    expectSuccess(program, "0", "0\n");
}

TEST(interp_branches_use_nonzero_truth_and_skip_unreached_operands) {
    mc::TacProgram program{{{"read", "", "", "x"},
                            {"if", "x", "", "truthy"},
                            {"write", "0", "", ""},
                            {"goto", "end", "", ""},
                            {"label", "truthy", "", ""},
                            {"ifFalse", "x", "", "end"},
                            {"write", "1", "", ""},
                            {"goto", "end", "", ""},
                            {"write", "uninitialized", "", ""},
                            {"label", "", "", "end"}}};
    expectSuccess(program, "-2", "1\n");
    expectSuccess(program, "0", "0\n");
}

TEST(interp_comparisons_produce_zero_or_one) {
    mc::TacProgram program{{{"read", "", "", "x"}, {"read", "", "", "y"}}};
    for (const char* op : {"<", "<=", ">", ">=", "==", "!="}) {
        program.quads.push_back({op, "x", "y", "t1"});
        program.quads.push_back({"write", "t1", "", ""});
    }
    expectSuccess(program, kMin + " " + kMax, "1\n1\n0\n0\n0\n1\n");
    expectSuccess(program, "2 2", "0\n1\n0\n1\n1\n0\n");
    expectSuccess(program, "3 -1", "0\n0\n1\n1\n0\n1\n");
}

TEST(interp_prevalidates_labels_and_targets_before_io) {
    expectInvalidControl({"label", "start", "", ""}, "重复");
    expectInvalidControl({"label", "", "", ""}, "标号");
    expectInvalidControl({"label", "1bad", "", ""}, "标号");
    expectInvalidControl({"label", "L1", "", "L2"}, "多余");
    expectInvalidControl({"goto", "missing", "", ""}, "missing");
    expectInvalidControl({"goto", "", "", ""}, "目标");
    expectInvalidControl({"goto", "end", "", "start"}, "多余");
    expectInvalidControl({"if", "0", "", "missing"}, "missing");
    expectInvalidControl({"ifFalse", "1", "", ""}, "目标");
    expectInvalidControl({"if", "", "", "end"}, "条件");
    expectInvalidControl({"ifFalse", "1", "extra", "end"}, "多余");
}

TEST(interp_reports_original_instruction_after_jump) {
    mc::TacProgram program{{{"goto", "L1", "", ""},
                            {"read", "", "", "x"},
                            {"label", "L1", "", ""},
                            {"if", "x", "", "end"},
                            {"label", "end", "", ""}}};
    std::istringstream in("5");
    std::ostringstream out;
    CaptureErrors capture;
    CHECK_EQ(mc::interpret(program, in, out), 1);
    CHECK(capture.errors.str().find("TAC #4, if") != std::string::npos);
    CHECK(capture.errors.str().find("未初始化") != std::string::npos);
}

TEST(interp_lower_short_circuit_in_conditions_and_values) {
    // #16 的条件样例加一个值上下文的 ||。两处 10 / x 都必须在 x 为 0 时跳过。
    // int x; read(x);
    // if (x != 0 && 10 / x > 1) write(1); else write(0);
    // write(x == 0 || 10 / x > 1);
    using K = mc::NodeKind;
    mc::AstArena arena;
    auto* root = arena.make(K::Program, 1, 1);
    auto* decl = arena.make(K::VarDecl, 1, 1, "x");
    decl->kids = {nullptr};
    auto* read = arena.make(K::Read, 1, 8);
    read->kids = {arena.make(K::Ident, 1, 13, "x")};

    auto logical = [&](int line, int col, const char* relation, const char* op) {
        auto* guard = arena.make(K::Binary, line, col + 2, relation);
        guard->kids = {arena.make(K::Ident, line, col, "x"), arena.make(K::IntLit, line, col + 5, "0")};
        auto* div = arena.make(K::Binary, line, col + 13, "/");
        div->kids = {arena.make(K::IntLit, line, col + 10, "10"), arena.make(K::Ident, line, col + 15, "x")};
        auto* test = arena.make(K::Binary, line, col + 17, ">");
        test->kids = {div, arena.make(K::IntLit, line, col + 19, "1")};
        auto* expr = arena.make(K::Binary, line, col + 7, op);
        expr->kids = {guard, test};
        return expr;
    };

    auto* branch = arena.make(K::If, 2, 1);
    auto* yes = arena.make(K::Write, 2, 27);
    yes->kids = {arena.make(K::IntLit, 2, 33, "1")};
    auto* no = arena.make(K::Write, 2, 42);
    no->kids = {arena.make(K::IntLit, 2, 48, "0")};
    branch->kids = {logical(2, 5, "!=", "&&"), yes, no};
    auto* write = arena.make(K::Write, 3, 1);
    write->kids = {logical(3, 7, "==", "||")};
    root->kids = {decl, read, branch, write};

    mc::DiagnosticSink diags;
    mc::check(*root, diags);
    CHECK(!diags.hasErrors());
    const auto program = mc::lower(*root, diags);
    CHECK(!diags.hasErrors());
    expectSuccess(program, "0", "0\n1\n");
    expectSuccess(program, "2", "1\n1\n");
    expectSuccess(program, "10", "0\n0\n");

    // 反向验证：令 x == 0 成为 && 的左侧真值，必须实际执行除法并在此处停止。
    branch->kids[0] = logical(2, 5, "==", "&&");
    diags.clear();
    mc::check(*root, diags);
    const auto unsafe = mc::lower(*root, diags);
    CHECK(!diags.hasErrors());
    std::istringstream in("0");
    std::ostringstream out;
    CaptureErrors capture;
    CHECK_EQ(mc::interpret(unsafe, in, out), 1);
    CHECK_EQ(out.str(), "");
    CHECK(capture.errors.str().find(", /): 除零") != std::string::npos);
}

TEST(interp_handwritten_read_mul_add_write) {
    mc::TacProgram program{
        {{"read", "", "", "x"}, {"*", "x", "2", "t1"}, {"+", "t1", "1", "t2"}, {"write", "t2", "", ""}}};
    expectSuccess(program, "3", "7\n");
}

TEST(interp_lower_and_execute_issue4_sample) {
    // #4 的统一样例：int x; read(x); x = x * 2 + 1; write(x);
    using K = mc::NodeKind;
    mc::AstArena arena;
    auto* root = arena.make(K::Program, 1, 1);
    auto* decl = arena.make(K::VarDecl, 1, 1, "x");
    decl->kids = {nullptr};
    auto* read = arena.make(K::Read, 2, 1);
    read->kids = {arena.make(K::Ident, 2, 6, "x")};
    auto* mul = arena.make(K::Binary, 3, 7, "*");
    mul->kids = {arena.make(K::Ident, 3, 5, "x"), arena.make(K::IntLit, 3, 9, "2")};
    auto* add = arena.make(K::Binary, 3, 11, "+");
    add->kids = {mul, arena.make(K::IntLit, 3, 13, "1")};
    auto* assign = arena.make(K::Assign, 3, 1);
    assign->kids = {arena.make(K::Ident, 3, 1, "x"), add};
    auto* write = arena.make(K::Write, 4, 1);
    write->kids = {arena.make(K::Ident, 4, 7, "x")};
    root->kids = {decl, read, assign, write};

    mc::DiagnosticSink diags;
    mc::check(*root, diags);
    CHECK(!diags.hasErrors());
    const mc::TacProgram program = mc::lower(*root, diags);
    CHECK(!diags.hasErrors());
    CHECK_EQ(mc::format(program), "read x\nt1 = x * 2\nt2 = t1 + 1\nx = t2\nwrite x\n");
    expectSuccess(program, "3", "7\n");
    expectSuccess(program, "-3", "-5\n");

    // #8 的版本直接 write(x * 2 + 1)，没有中间的 x = t2。
    root->kids = {decl, read, write};
    write->kids = {add};
    diags.clear();
    mc::check(*root, diags);
    CHECK(!diags.hasErrors());
    const mc::TacProgram direct = mc::lower(*root, diags);
    CHECK(!diags.hasErrors());
    CHECK_EQ(mc::format(direct), "read x\nt1 = x * 2\nt2 = t1 + 1\nwrite t2\n");
    expectSuccess(direct, "3", "7\n");
}

TEST(interp_assignment_negation_and_division_truncate_toward_zero) {
    mc::TacProgram program{{{"read", "", "", "_n"},
                            {"read", "", "", "den"},
                            {"-", "_n", "1", "t1"},
                            {"neg", "t1", "", "t2"},
                            {"=", "t2", "", "_n"},
                            {"/", "_n", "den", "t3"},
                            {"write", "_n", "", ""},
                            {"write", "t3", "", ""},
                            {"/", "7", "-2", "t4"},
                            {"write", "t4", "", ""}}};
    expectSuccess(program, "  +008\n2\t", "-7\n-3\n-3\n");
}

TEST(interp_int_boundaries) {
    mc::TacProgram program{{{"read", "", "", "x"},
                            {"read", "", "", "y"},
                            {"*", "x", "1", "t1"},
                            {"+", "y", "0", "t2"},
                            {"write", "t1", "", ""},
                            {"write", "t2", "", ""},
                            {"write", kMin, "", ""},
                            {"write", kMax, "", ""}}};
    const std::string pair = kMin + "\n" + kMax + "\n";
    expectSuccess(program, pair, pair + pair);
}

TEST(interp_arithmetic_faults) {
    expectFailure({"/", "9", "0", "t1"}, "除零");
    expectFailure({"+", kMax, "1", "t1"}, "溢出");
    expectFailure({"-", kMin, "1", "t1"}, "溢出");
    expectFailure({"*", kMin, kMin, "t1"}, "溢出");
    expectFailure({"neg", kMin, "", "t1"}, "溢出");
    expectFailure({"/", kMin, "-1", "t1"}, "溢出");
}

TEST(interp_read_requires_a_complete_int) {
    const mc::Quad read{"read", "", "", "x"};
    expectFailure(read, "输入失败");
    expectFailure(read, "输入失败", "  \n");
    expectFailure(read, "无效", "abc");
    expectFailure(read, "无效", "12abc");
    expectFailure(read, "无效", "+-3");
    expectFailure(read, "范围", kMax + "0");
    expectFailure(read, "范围", kMin + "0");
    expectFailure({"write", kMax + "0", "", ""}, "范围");
}

TEST(interp_values_are_local_to_one_call) {
    expectSuccess({{{"=", "0", "", "x"}, {"+", "x", "1", "t1"}}}, "", "");
    expectFailure({"write", "x", "", ""}, "未初始化");
    expectFailure({"+", "2", "t1", "t2"}, "未初始化");
    expectFailure({"=", "y", "", "y"}, "未初始化");
}

TEST(interp_invalid_quads) {
    expectFailure({"bad_op", "", "", ""}, "未知");
    expectFailure({"read", "", "", "12"}, "目标");
    expectFailure({"=", "1", "", ""}, "目标");
    expectFailure({"write", "", "", ""}, "缺少");
    expectFailure({"+", "1", "", "t1"}, "缺少");
    expectFailure({"neg", "1", "2", "t1"}, "多余");
}

TEST(interp_write_failure) {
    std::istringstream in;
    std::ostringstream out;
    out.setstate(std::ios::badbit);
    CaptureErrors capture;
    CHECK(mc::interpret({{{"write", "1", "", ""}}}, in, out) != 0);
    CHECK(capture.errors.str().find("输出失败") != std::string::npos);
}
