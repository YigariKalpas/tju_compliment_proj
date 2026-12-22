// 统一诊断：错误码 + 位置 + 级别。禁止各处直接 printf 到 stderr —— 否则一次运行报多个错、
// 以及测试里"断言错误码 + 行号"都做不到。
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace mc {

enum class Level { Error, Warning };

// 错误码约定：E1xxx 词法 / E2xxx 语义 / E3xxx 语法 / W2xxx 语义警告。
namespace codes {

constexpr const char* kIllegalChar = "E1001";
constexpr const char* kUnterminatedComment = "E1002";
constexpr const char* kNumberOverflow = "W1003";
constexpr const char* kNonAsciiIdent = "E1004";

constexpr const char* kRedefinition = "E2001";
constexpr const char* kUndeclared = "E2002";
constexpr const char* kReadNotIdent = "E2003";
constexpr const char* kTacLowering = "E2004";

constexpr const char* kUnexpectedToken = "E3001";
constexpr const char* kUnexpectedEof = "E3002";

constexpr const char* kUseBeforeAssign = "W2001";
constexpr const char* kDivideByZero = "W2002";
constexpr const char* kUnusedVariable = "W2003";

// 生成器输入错误（构建期工具，不属于源码诊断）
constexpr const char* kGeneratorInput = "E9001";

}  // namespace codes

struct Diagnostic {
    Level level = Level::Error;
    std::string code;     // 见 codes::*
    std::string message;  // 中文，指点怎么改
    int line = 0;         // 1 基；0 表示不适用
    int column = 0;       // 1 基

    bool isError() const { return level == Level::Error; }

    // 形如：`7:13 error E3001: 期望 ';'，实际得到 '}'`
    std::string format() const;
};

// 一次运行收集全部诊断，最后统一输出/断言；超过上限就停止收集（防错误雪崩）。
class DiagnosticSink {
public:
    explicit DiagnosticSink(std::size_t maxDiagnostics = 10) : max_(maxDiagnostics) {}

    void error(std::string code, std::string message, int line = 0, int column = 0);
    void warning(std::string code, std::string message, int line = 0, int column = 0);

    const std::vector<Diagnostic>& all() const { return items_; }
    std::size_t errorCount() const;
    std::size_t warningCount() const;
    bool hasErrors() const { return errorCount() > 0; }
    bool overflowed() const { return overflowed_; }  // 达到上限后还有错被丢弃
    void clear();

private:
    void push(Diagnostic d);
    std::vector<Diagnostic> items_;
    std::size_t max_;
    bool overflowed_ = false;
};

}  // namespace mc
