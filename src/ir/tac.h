// TAC 发射（C 线）：AST → 四元式（标号法 + 布尔短路回填）。
#pragma once

#include <string>
#include <vector>

#include "common/diagnostic.h"
#include "front/ast.h"
#include "ir/quad.h"

namespace mc {

struct TacProgram {
    std::vector<Quad> quads;
};

// 逐行输出四元式（行尾统一 '\n'；空程序输出空串）。
std::string format(const TacProgram& program);

// 语义检查通过的 AST → 线性四元式序列。错误写 diags 并返回空程序（不抛异常）。
TacProgram lower(const AstNode& root, DiagnosticSink& diags);

}  // namespace mc
