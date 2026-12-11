// 解析器驱动器接口（B 线）：源程序 → AST。调用方（mc、sema、ir）只依赖本头文件。
// 约定：所有节点由调用方传入的 AstArena 分配；失败时 result.root 为空且 diags 已记账。
#pragma once

#include <string_view>

#include "common/diagnostic.h"
#include "front/ast.h"
#include "front/ast_arena.h"

namespace mc {

struct ParseResult {
    AstNode* root = nullptr;
    bool ok = false;
};

// 实现由 gen/parser.gen.cpp 与 front/parser.cpp 共同提供（B 线）；骨架阶段抛 TODO。
ParseResult parse(std::string_view source, DiagnosticSink& diags, AstArena& arena);

}  // namespace mc
