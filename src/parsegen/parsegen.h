// 语法生成器：specs/mini-c.y → gen/parser.gen.cpp。
#pragma once

#include <string>

#include "common/diagnostic.h"
#include "common/token_table.h"

namespace mc::parsegen {

// outDir 必须已存在。读取失败、未解决的冲突和写出错误均写 diags 并返回 false。
bool generate(const std::string& grammarPath, const std::string& outDir, DiagnosticSink& diags);

// #23：使用 lexgen 解析出的同一张 TokenTable 校验 .y 的 %token 名称。
// %token 必须是本次 .lex 实际声明的非 skip 名称；未知名称在 .y 声明处报 E9001。
bool generate(const std::string& grammarPath, const std::string& outDir, const TokenTable& tokens,
              DiagnosticSink& diags);

}  // namespace mc::parsegen
