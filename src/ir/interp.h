// TAC 解释器（C 线）：验证前端产物，不依赖 LLVM。
// 运行时错误（除零、未初始化读取）走 stderr + 非 0 退出码，不进 Diagnostic 体系。
#pragma once

#include <iosfwd>

#include "ir/tac.h"

namespace mc {

// 逐条执行四元式：read 从 in 读整数，write 写 out（每值一行）。返回进程退出码。
int interpret(const TacProgram& program, std::istream& in, std::ostream& out);

}  // namespace mc
