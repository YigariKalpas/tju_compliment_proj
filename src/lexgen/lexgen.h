// 词法生成器（A 线）：specs/mini-c.lex → gen/ 下的表驱动扫描器源码。
// 骨架阶段只声明入口；实现顺序见 README §1 与 docs/mini-C编译器_技术栈与算法文档.md。
#pragma once

#include <string>

#include "common/diagnostic.h"
#include "common/token_table.h"

namespace mc::lexgen {

// 读规则文件 → 声明校验/确定性编号 → RE 解析 → Thompson → 子集构造 → 划分细化最小化 →
// 生成 lexer.gen.cpp、token_kinds.gen.h、token_table.gen.cpp。outDir 必须已存在。
// 规则语法错 / 声明冲突 / 正则非法 / 写出失败都写 diags 并返回 false，不抛异常。
bool generate(const std::string& specPath, const std::string& outDir, DiagnosticSink& diags);

// 同上，并把本次 .lex 的共享 TokenTable 交给调用方（mc-gen 用于传给 parsegen 校验）。
bool generate(const std::string& specPath, const std::string& outDir, TokenTable& tokens,
              DiagnosticSink& diags);

}  // namespace mc::lexgen
