#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "common/diagnostic.h"

namespace mc::parsegen {

using SymbolId = std::size_t;
struct GrammarLocation {
    int line = 1;
    int column = 1;
};
struct GrammarSymbol {
    std::string name;
    bool terminal = false;
    GrammarLocation location;  // token 声明或首次产生式左部的位置
};
struct Production {
    SymbolId lhs = 0;
    std::vector<SymbolId> rhs;  // 空 vector 表示 epsilon，不额外分配符号
    GrammarLocation location;
    std::vector<GrammarLocation> rhsLocations;
};
struct Grammar {
    std::vector<GrammarSymbol> symbols;   // ID 即下标：先 token 声明顺序，再左部首次出现顺序
    std::vector<Production> productions;  // 下标即产生式编号，保留源文件顺序
    SymbolId start = 0;
};

// 失败返回 nullopt 并写 E9001；不向下游暴露部分文法。
std::optional<Grammar> read_grammar(std::string_view source, DiagnosticSink& diags);
// path 使用 UTF-8；Windows 下通过 filesystem 转为原生路径。
std::optional<Grammar> read_grammar_file(const std::string& path, DiagnosticSink& diags);

}  // namespace mc::parsegen
