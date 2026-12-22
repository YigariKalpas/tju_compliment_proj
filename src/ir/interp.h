// TAC 解释器（D 线）：每次调用使用独立的变量和临时量表。
#pragma once

#include <iosfwd>

#include "ir/tac.h"

namespace mc {

// 执行前检查所有标号和跳转目标。if 取非零分支，ifFalse 取零分支，比较结果为 0 或 1。
// 成功返回 0；标号检查或执行失败时将指令位置和原因写入 stderr 并返回 1。
int interpret(const TacProgram& program, std::istream& in, std::ostream& out);

}  // namespace mc
