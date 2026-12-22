// 扫描器运行时接口（A 线）：生成器产出台表（gen/lexer.gen.cpp），运行时逻辑在 front/scanner.cpp；
// 调用方只依赖本头文件。
// 约定：next() 一次返回一个 token；到文件末尾持续返回 Eof；词法错误返回 Error 并记入 diags。
#pragma once

#include <memory>
#include <string_view>

#include "common/diagnostic.h"
#include "front/token.h"

namespace mc {

class Scanner {
public:
    virtual ~Scanner() = default;

    virtual Token next() = 0;

    // next() 返回后，line()/column() 指向下一个尚未消费的字符（1 基）；到 Eof 后保持不变。
    virtual int line() const = 0;
    virtual int column() const = 0;
};

// 工厂：实现见 front/scanner.cpp（A 线），转移表来自 gen/lexer.gen.cpp（由 mc-gen 生成）。
std::unique_ptr<Scanner> make_scanner(std::string_view source, DiagnosticSink& diags);

}  // namespace mc
