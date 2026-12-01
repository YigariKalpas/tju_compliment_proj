// 语义检查入口（C 线）。骨架阶段只占位：符号表与各条检查规则由 C 线实现。
#pragma once

#include "common/diagnostic.h"
#include "front/ast.h"

namespace mc {

// 对整棵 AST 做检查：重复定义 / 使用未声明 / read 参数非标识符 / 常量除零 /
// 使用前未赋值 / 未使用变量。所有问题写进 diags（不抛异常），有错误级诊断即算失败。
void check(const AstNode& root, DiagnosticSink& diags);

}  // namespace mc
