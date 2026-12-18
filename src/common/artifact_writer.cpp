#include "common/artifact_writer.h"

#include <system_error>
#include <utility>
#include <vector>

namespace mc {

CommitResult replace_artifacts(const std::filesystem::path& staging, const std::filesystem::path& target,
                               const std::vector<std::string>& names, DiagnosticSink& diags,
                               const ReplaceHook& before_move) {
    std::error_code error;
    const std::filesystem::path backup = staging / ".backup";
    if (!std::filesystem::create_directory(backup, error) || error) {
        diags.error(codes::kGeneratorInput, "无法创建生成物备份目录: " + backup.u8string(), 0, 0);
        return CommitResult::FailedRolledBack;
    }

    // 先校验全部源文件与目标文件类型，保证校验失败时没有移动过任何旧文件。
    std::vector<bool> existed(names.size(), false);
    for (std::size_t i = 0; i < names.size(); ++i) {
        const std::filesystem::path source = staging / names[i];
        error.clear();
        if (!std::filesystem::is_regular_file(source, error) || error) {
            diags.error(codes::kGeneratorInput, "缺少生成产物: " + source.u8string(), 0, 0);
            return CommitResult::FailedRolledBack;
        }
        const std::filesystem::path destination = target / names[i];
        error.clear();
        const bool exists = std::filesystem::exists(destination, error);
        if (error) {
            diags.error(codes::kGeneratorInput, "无法检查生成物: " + destination.u8string(), 0, 0);
            return CommitResult::FailedRolledBack;
        }
        if (!exists)
            continue;
        error.clear();
        if (!std::filesystem::is_regular_file(destination, error) || error) {
            diags.error(codes::kGeneratorInput, "生成物目标不是普通文件: " + destination.u8string(), 0, 0);
            return CommitResult::FailedRolledBack;
        }
        existed[i] = true;
    }

    std::vector<std::string> backed_up;
    std::vector<std::string> moved_in;
    const auto rollback = [&]() -> CommitResult {
        bool complete = true;
        for (auto it = moved_in.rbegin(); it != moved_in.rend(); ++it) {
            error.clear();
            std::filesystem::remove(target / *it, error);
            if (error)
                complete = false;
        }
        for (auto it = backed_up.rbegin(); it != backed_up.rend(); ++it) {
            error.clear();
            std::filesystem::rename(backup / *it, target / *it, error);
            if (error)
                complete = false;
        }
        if (!complete) {
            diags.error(codes::kGeneratorInput, "生成物回滚不完整，旧生成物备份保留在: " + backup.u8string(),
                        0, 0);
            return CommitResult::FailedRollbackIncomplete;
        }
        return CommitResult::FailedRolledBack;
    };

    for (std::size_t i = 0; i < names.size(); ++i) {
        if (!existed[i])
            continue;
        error.clear();
        std::filesystem::rename(target / names[i], backup / names[i], error);
        if (error) {
            diags.error(codes::kGeneratorInput, "无法备份旧生成物: " + (target / names[i]).u8string(), 0, 0);
            return rollback();
        }
        backed_up.push_back(names[i]);
    }

    for (const std::string& name : names) {
        if (before_move)
            before_move(name);
        error.clear();
        std::filesystem::rename(staging / name, target / name, error);
        if (error) {
            diags.error(codes::kGeneratorInput, "替换生成物失败: " + (target / name).u8string(), 0, 0);
            return rollback();
        }
        moved_in.push_back(name);
    }
    return CommitResult::Committed;
}

}  // namespace mc
