#pragma once

#include "ir/tac.h"

namespace mc {
// 输入为 lower 生成的有效 TAC。保留原程序，便于教学对照。
TacProgram optimize(TacProgram program);
}  // namespace mc
