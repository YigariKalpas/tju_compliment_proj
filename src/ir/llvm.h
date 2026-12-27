#pragma once

#include "ir/tac.h"
#include <string>

namespace mc {
// 将已完成回填的 TAC 写为 LLVM IR。运行时支持见 runtime/llvm_runtime.cpp。
// 每条四元式对应一个基本块，显式保留短路与跳转关系。
std::string emit_llvm(const TacProgram& program);
}  // namespace mc
