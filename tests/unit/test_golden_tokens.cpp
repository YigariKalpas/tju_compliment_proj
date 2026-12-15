#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "front/scanner.h"
#include "tinytest.h"

namespace {

std::string read_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
}

std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> lines;
    std::string current;
    std::size_t start = 0;
    if (text.size() >= 3 && text.compare(0, 3, "\xEF\xBB\xBF") == 0)
        start = 3;  // 容忍 UTF-8 BOM
    for (std::size_t i = start; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '\n') {
            if (!current.empty() && current.back() == '\r')
                current.pop_back();
            lines.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty())
        lines.push_back(current);
    return lines;
}

}  // namespace

TEST(golden_token_cases_match) {
    const std::filesystem::path dir =
        std::filesystem::u8path(std::string(MC_SOURCE_DIR) + "/tests/golden/cases");

    std::vector<std::filesystem::path> cases;
    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        if (entry.is_regular_file() && entry.path().extension() == ".mc")
            cases.push_back(entry.path());
    }
    std::sort(cases.begin(), cases.end());
    CHECK(!cases.empty());

    for (const auto& source_path : cases) {
        std::filesystem::path expected_path = source_path;
        expected_path.replace_extension(".expected.tokens");

        const std::string source = read_file(source_path);
        mc::DiagnosticSink diags;
        const auto scanner = mc::make_scanner(source, diags);
        std::vector<std::string> actual;
        for (;;) {
            const mc::Token token = scanner->next();
            actual.push_back(mc::format(token));
            if (token.kind == mc::TokenKind::Eof)
                break;
        }

        const std::vector<std::string> expected = split_lines(read_file(expected_path));
        const std::size_t common = std::min(actual.size(), expected.size());
        std::size_t mismatch = 0;
        bool ok = true;
        for (; mismatch < common; ++mismatch) {
            if (actual[mismatch] != expected[mismatch]) {
                ok = false;
                break;
            }
        }
        if (ok && actual.size() != expected.size()) {
            ok = false;
            mismatch = common;
        }
        if (ok)
            continue;

        std::printf("golden mismatch: %s\n", source_path.filename().u8string().c_str());
        if (mismatch < common) {
            std::printf("  first diff at line %zu: expected '%s', actual '%s'\n", mismatch + 1,
                        expected[mismatch].c_str(), actual[mismatch].c_str());
        } else {
            std::printf("  line count: expected %zu, actual %zu (common prefix %zu lines identical)\n",
                        expected.size(), actual.size(), common);
        }
        ::tt::recordFailure("golden token mismatch", __FILE__, __LINE__);
    }
}
