// 生成物文件替换/回滚（#23/#41 共用口径）：
// 先把旧文件备份到 staging/.backup，再逐文件移入新文件；失败时恢复旧文件并移除已移入的新文件。
// 任意删除/恢复失败都不得假装回滚成功，必须保留备份路径并报告给调用方。
#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "common/diagnostic.h"

namespace mc {

enum class CommitResult {
    Committed,                 // 全部新文件已替换到位
    FailedRolledBack,          // 失败但旧文件已全部恢复（或尚未开始替换）
    FailedRollbackIncomplete,  // 回滚不完整，staging/.backup 保留旧文件，不能清理 staging
};

// 在移动每个新文件前调用；测试可注入中途失败，生产默认为空。
using ReplaceHook = std::function<void(const std::string& name)>;

// 将 staging 下的 names 替换到 target；names 顺序即操作顺序。
// 失败时写 E9001 诊断；回滚不完整时额外写含备份目录路径的诊断并返回 FailedRollbackIncomplete。
CommitResult replace_artifacts(const std::filesystem::path& staging, const std::filesystem::path& target,
                               const std::vector<std::string>& names, DiagnosticSink& diags,
                               const ReplaceHook& before_move = {});

}  // namespace mc
