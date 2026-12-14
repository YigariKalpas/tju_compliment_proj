#include "parsegen/parsegen.h"

#include <stdexcept>

namespace mc::parsegen {

bool generate(const std::string& grammarPath, const std::string& outDir, DiagnosticSink& diags) {
    (void)grammarPath;
    (void)outDir;
    (void)diags;
    throw std::logic_error(
        "TODO(B/parsegen): 项集族 / LALR 构造 / 表构造 / 驱动器生成 尚未实现；文法读取见 grammar.h");
}

}  // namespace mc::parsegen
