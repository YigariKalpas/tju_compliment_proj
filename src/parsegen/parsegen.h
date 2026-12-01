// 语法生成器（B 线）：specs/mini-c.y → gen/ 下的 LALR(1) 表 + 驱动器源码。
// 骨架阶段只声明入口；冲突处理口径见 specs/mini-c.y 文件头与设计文档表 3-5。
#pragma once

#include <string>

#include "common/diagnostic.h"

namespace mc::parsegen {

// 读文法 → 增广 → LR(0) 项集族 → 同 core 合并（LALR）→ 表构造（冲突报告）→ 驱动器生成。
// outDir 必须已存在。文法错 / 冲突 > 预期 / 写出失败都写 diags 并返回 false，不抛异常。
bool generate(const std::string& grammarPath, const std::string& outDir, DiagnosticSink& diags);

}  // namespace mc::parsegen
