// 生成器和运行时共享。按 .y 中的符号名查表，不依赖 TokenKind 的整数值。
#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace mc::front {
enum class ActionKind { Shift, Reduce, Accept };

struct Action {
    ActionKind kind;
    std::size_t index;  // 移进目标状态或归约产生式号，Accept 忽略此字段
};
struct ParserRow {
    std::map<std::string, Action> action;  // 缺列即语法错误，文件末尾查 "$"
    std::map<std::string, std::size_t> goTo;
};
struct ParserRule {
    std::string lhs;
    std::vector<std::string> rhs;
};
struct ParserTables {
    std::vector<ParserRule> rules;  // 原始顺序，不含增广式
    std::vector<ParserRow> rows;    // 从状态 0 开始
};

// 定义由 mc-gen 写入 gen/parser.gen.cpp。
const ParserTables& parser_tables();
}  // namespace mc::front
