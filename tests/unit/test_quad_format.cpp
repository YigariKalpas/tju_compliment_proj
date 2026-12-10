#include "tinytest.h"

#include <string>

#include "ir/quad.h"
#include "ir/tac.h"

TEST(quad_format_covers_all_forms) {
    CHECK_EQ(mc::format(mc::Quad{"label", "L1", "", ""}), std::string("L1:"));
    CHECK_EQ(mc::format(mc::Quad{"goto", "L1", "", ""}), std::string("goto L1"));
    CHECK_EQ(mc::format(mc::Quad{"if", "t1", "", "L2"}), std::string("if t1 goto L2"));
    CHECK_EQ(mc::format(mc::Quad{"ifFalse", "t1", "", "L2"}), std::string("ifFalse t1 goto L2"));
    CHECK_EQ(mc::format(mc::Quad{"read", "", "", "n"}), std::string("read n"));
    CHECK_EQ(mc::format(mc::Quad{"write", "t1", "", ""}), std::string("write t1"));
    CHECK_EQ(mc::format(mc::Quad{"=", "t1", "", "n"}), std::string("n = t1"));
    CHECK_EQ(mc::format(mc::Quad{"neg", "a", "", "t1"}), std::string("t1 = -a"));
    CHECK_EQ(mc::format(mc::Quad{"+", "a", "b", "t1"}), std::string("t1 = a + b"));
    CHECK_EQ(mc::format(mc::Quad{"&&", "a", "b", "t1"}), std::string("t1 = a && b"));
}

TEST(quad_format_falls_back_for_unknown_op) {
    // 未登记的 op 必须"可见"，不能静默丢弃。
    CHECK_EQ(mc::format(mc::Quad{"mod", "a", "b", "t1"}), std::string("t1 = mod(a, b)"));
}

TEST(tac_program_format_is_line_per_quad) {
    mc::TacProgram program;
    program.quads.push_back({"label", "L1", "", ""});
    program.quads.push_back({"+", "a", "b", "t1"});
    program.quads.push_back({"ifFalse", "t1", "", "L2"});

    CHECK_EQ(mc::format(program), std::string("L1:\nt1 = a + b\nifFalse t1 goto L2\n"));
    CHECK_EQ(mc::format(mc::TacProgram{}), std::string(""));
}
