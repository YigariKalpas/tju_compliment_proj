#include "tinytest.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "common/artifact_writer.h"

namespace {

using mc::CommitResult;

const std::vector<std::string> kNames = {"lexer.gen.cpp", "parser.gen.cpp", "token_kinds.gen.h",
                                         "token_table.gen.cpp"};

std::string read_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    CHECK(input.is_open());
    return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
}

void write_file(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    CHECK(output.is_open());
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
}

std::filesystem::path prepare(const std::string& name) {
    const std::filesystem::path root = std::filesystem::u8path(std::string(MC_BUILD_DIR)) /
                                       std::filesystem::u8path("artifact_writer") /
                                       std::filesystem::u8path(name);
    std::error_code error;
    std::filesystem::remove_all(root, error);
    std::filesystem::create_directories(root / "staging");
    std::filesystem::create_directories(root / "target");
    for (const std::string& artifact : kNames) {
        write_file(root / "staging" / artifact, "new-" + artifact);
        write_file(root / "target" / artifact, "old-" + artifact);
    }
    return root;
}

}  // namespace

TEST(artifact_writer_commits_all_files_and_keeps_backup) {
    const std::filesystem::path root = prepare("commit");
    const std::filesystem::path staging = root / "staging";
    const std::filesystem::path target = root / "target";
    mc::DiagnosticSink diags;
    const CommitResult result = mc::replace_artifacts(staging, target, kNames, diags);
    CHECK(result == CommitResult::Committed);
    CHECK(!diags.hasErrors());
    for (const std::string& artifact : kNames) {
        CHECK_EQ(read_file(target / artifact), "new-" + artifact);
        CHECK_EQ(read_file(staging / ".backup" / artifact), "old-" + artifact);
        CHECK(!std::filesystem::exists(staging / artifact));
    }
}

TEST(artifact_writer_rolls_back_when_mid_replace_fails) {
    const std::filesystem::path root = prepare("mid_fail");
    const std::filesystem::path staging = root / "staging";
    const std::filesystem::path target = root / "target";
    mc::DiagnosticSink diags;
    const mc::ReplaceHook hook = [&](const std::string& name) {
        if (name == "parser.gen.cpp") {
            std::error_code error;
            std::filesystem::remove(staging / name, error);
            CHECK(!error);
        }
    };
    const CommitResult result = mc::replace_artifacts(staging, target, kNames, diags, hook);
    CHECK(result == CommitResult::FailedRolledBack);
    CHECK(diags.hasErrors());
    CHECK_EQ(diags.all().front().code, std::string("E9001"));
    for (const std::string& artifact : kNames) {
        CHECK_EQ(read_file(target / artifact), "old-" + artifact);
        CHECK(!std::filesystem::exists(staging / ".backup" / artifact));
    }
}

TEST(artifact_writer_preserves_backup_when_rollback_is_incomplete) {
    const std::filesystem::path root = prepare("rollback_fail");
    const std::filesystem::path staging = root / "staging";
    const std::filesystem::path target = root / "target";
    mc::DiagnosticSink diags;
    const mc::ReplaceHook hook = [&](const std::string& name) {
        if (name == "parser.gen.cpp") {
            std::error_code error;
            std::filesystem::create_directory(target / name, error);
            CHECK(!error);
        }
    };
    const CommitResult result = mc::replace_artifacts(staging, target, kNames, diags, hook);
    CHECK(result == CommitResult::FailedRollbackIncomplete);
    CHECK(diags.hasErrors());
    CHECK(diags.all().back().code == std::string("E9001"));
    const std::filesystem::path backup = staging / ".backup";
    CHECK(diags.all().back().message.find(backup.u8string()) != std::string::npos);
    // 旧 parser.gen.cpp 的唯一副本必须保留在备份目录；其余旧文件已恢复。
    CHECK_EQ(read_file(backup / "parser.gen.cpp"), "old-parser.gen.cpp");
    CHECK(!std::filesystem::exists(backup / "lexer.gen.cpp"));
    for (const char* artifact : {"lexer.gen.cpp", "token_kinds.gen.h", "token_table.gen.cpp"}) {
        CHECK_EQ(read_file(target / artifact), "old-" + std::string(artifact));
    }
    // 故障注入留下的同名目录仍在目标路径，不能伪装成恢复成功。
    CHECK(std::filesystem::is_directory(target / "parser.gen.cpp"));
}

TEST(artifact_writer_rejects_nonregular_target_without_changing_files) {
    const std::filesystem::path root = prepare("target_dir");
    const std::filesystem::path staging = root / "staging";
    const std::filesystem::path target = root / "target";
    std::error_code error;
    std::filesystem::remove(target / "parser.gen.cpp", error);
    std::filesystem::create_directory(target / "parser.gen.cpp", error);
    CHECK(!error);
    mc::DiagnosticSink diags;
    const CommitResult result = mc::replace_artifacts(staging, target, kNames, diags);
    CHECK(result == CommitResult::FailedRolledBack);
    CHECK(diags.hasErrors());
    for (const char* artifact : {"lexer.gen.cpp", "token_kinds.gen.h", "token_table.gen.cpp"}) {
        CHECK_EQ(read_file(target / artifact), "old-" + std::string(artifact));
    }
    CHECK(std::filesystem::is_directory(target / "parser.gen.cpp"));
    CHECK(!std::filesystem::exists(staging / ".backup" / "lexer.gen.cpp"));
}
