// 语法生成器（B 线）：specs/mini-c.y → gen/ 下的 LALR(1) 表 + 驱动器源码。
// 独立文法读取已实现，见 grammar.h；完整建表/代码生成入口仍为骨架。
#pragma once

#include <string>

#include "common/diagnostic.h"

namespace mc::parsegen {

// 读文法 → 增广 → 带展望符的 LR 项集 / LALR 构造 → 表构造（冲突报告）→ 驱动器生成。
// 目标契约：outDir 必须已存在，输入/冲突/写出错误写 diags 并返回 false。
// 当前骨架仍抛 logic_error，调用独立文法读取请使用 grammar.h。
bool generate(const std::string& grammarPath, const std::string& outDir, DiagnosticSink& diags);

}  // namespace mc::parsegen
