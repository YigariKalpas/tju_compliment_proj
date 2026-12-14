// 语法生成器：specs/mini-c.y → gen/parser.gen.cpp。
#pragma once

#include <string>

#include "common/diagnostic.h"

namespace mc::parsegen {

// outDir 必须已存在。读取失败、未解决的冲突和写出错误均写 diags 并返回 false。
bool generate(const std::string& grammarPath, const std::string& outDir, DiagnosticSink& diags);

}  // namespace mc::parsegen
