// 扫描器运行时表：由 mc-gen 生成的 gen/lexer.gen.cpp 提供唯一实例，scanner.cpp 只解释不生成。
#pragma once

namespace mc::front {

struct KeywordEntry {
    const char* text;
    int kind;  // mc::TokenKind 的整数值，避免生成物依赖枚举拼写
};

constexpr int kNoAcceptState = -1;
constexpr int kSkipState = -2;

struct LexerTables {
    int stateCount = 0;
    int startState = -1;
    const int* kindByState = nullptr;  // 每状态：TokenKind / kNoAcceptState / kSkipState
    const int* transition = nullptr;   // stateCount * 256，-1 表示无转移
    const KeywordEntry* keywords = nullptr;
    int keywordCount = 0;
};

// 定义在 gen/lexer.gen.cpp（A 线生成器产物）。
const LexerTables& lexer_tables();

}  // namespace mc::front
