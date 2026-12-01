#include "lexgen/lexgen.h"

#include <stdexcept>

namespace mc::lexgen {

bool generate(const std::string& specPath, const std::string& outDir, DiagnosticSink& diags) {
    (void)specPath;
    (void)outDir;
    (void)diags;
    throw std::logic_error(
        "TODO(A/lexgen): 规则解析 / Thompson / 子集构造 / 最小化 / 扫描器代码生成 尚未实现");
}

}  // namespace mc::lexgen
