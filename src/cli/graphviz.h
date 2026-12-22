#pragma once

#include <filesystem>

namespace mc::cli {

// 直接启动 Graphviz，文件名不经过命令行解释器。
bool render_svg(const std::filesystem::path& dot, const std::filesystem::path& svg);

}  // namespace mc::cli
