// TAC 解释器（D 线）：每次调用使用独立的变量和临时量表。
#pragma once

#include <iosfwd>

#include "ir/tac.h"

namespace mc {

// 顺序执行赋值、四则运算、neg、read 和 write（每值一行）。
// 成功返回 0；首个运行时错误写入 stderr 并返回非零，不进入编译期 Diagnostic。
int interpret(const TacProgram& program, std::istream& in, std::ostream& out);

}  // namespace mc
