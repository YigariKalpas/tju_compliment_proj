#include "parsegen/parsegen.h"

#include <stdexcept>

namespace mc::parsegen {

bool generate(const std::string& grammarPath, const std::string& outDir, DiagnosticSink& diags) {
    (void)grammarPath;
    (void)outDir;
    (void)diags;
    throw std::logic_error(
        "TODO(B/parsegen): 文法读入 / 项集族 / LALR 同 core 合并 / 表构造 / 驱动器生成 尚未实现");
}

}  // namespace mc::parsegen
