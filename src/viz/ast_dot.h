#pragma once

#include "front/ast.h"
#include "viz/dot.h"

namespace mc::viz {

// 按源码顺序遍历，边上的序号对应从 1 开始的 kids 槽位。
DotGraph ast_graph(const AstNode& root);

}  // namespace mc::viz
