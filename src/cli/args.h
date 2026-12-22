#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace mc::cli {

// Windows 从 wmain 读取原始宽字符，给使用 u8path 的各阶段传 UTF-8。
// 保留 argv[0]，使参数下标在所有平台上一致。
template <class Char> std::vector<std::string> utf8_args(int argc, Char** argv) {
    std::vector<std::string> args;
    for (int i = 0; i < argc; ++i)
        args.push_back(std::filesystem::path(argv[i]).u8string());
    return args;
}

}  // namespace mc::cli
