// AST 节点所有权（README §6）：节点统一由 AstArena 分配、统一在 arena 析构时释放。
// 约定：解析器只 make 节点、绝不 delete；节点地址在 arena 生命周期内稳定。
#pragma once

#include <cstddef>
#include <deque>
#include <string>

#include "front/ast.h"

namespace mc {

class AstArena {
public:
    AstArena() = default;
    AstArena(const AstArena&) = delete;
    AstArena& operator=(const AstArena&) = delete;

    // line/col 由调用方填 1 基位置；name 只放标识符或运算符，不放源码片段。
    AstNode* make(NodeKind kind, int line, int col, std::string name = {});

    std::size_t size() const { return nodes_.size(); }
    bool empty() const { return nodes_.empty(); }

private:
    // deque：push_back 不会让已有节点地址失效，指针可以安全挂进 kids。
    std::deque<AstNode> nodes_;
};

}  // namespace mc
