#include "tinytest.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "lexgen/lexgen.h"

namespace {

std::string read_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    CHECK(input.is_open());
    return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
}

std::string source_path(const std::string& relative) {
    return std::string(MC_SOURCE_DIR) + "/" + relative;
}

std::string build_path(const std::string& relative) {
    return std::string(MC_BUILD_DIR) + "/" + relative;
}

}  // namespace

TEST(lexgen_generates_tables_matching_repository) {
    const std::string out_dir = build_path("tmp_lexgen");
    std::filesystem::create_directories(std::filesystem::u8path(out_dir));

    mc::DiagnosticSink diags;
    CHECK(mc::lexgen::generate(source_path("specs/mini-c.lex"), out_dir, diags));
    CHECK(!diags.hasErrors());

    const std::string generated = read_file(std::filesystem::u8path(out_dir) / "lexer.gen.cpp");
    CHECK(generated.rfind("// GENERATED - DO NOT EDIT", 0) == 0);
    // 仓库里的生成物必须与生成器输出一致；不一致说明忘了重新生成。
    CHECK_EQ(generated, read_file(std::filesystem::u8path(source_path("gen/lexer.gen.cpp"))));
    CHECK_EQ(read_file(std::filesystem::u8path(out_dir) / "token_kinds.gen.h"),
             read_file(std::filesystem::u8path(source_path("gen/token_kinds.gen.h"))));
    CHECK_EQ(read_file(std::filesystem::u8path(out_dir) / "token_table.gen.cpp"),
             read_file(std::filesystem::u8path(source_path("gen/token_table.gen.cpp"))));
}

TEST(lexgen_reports_bad_spec) {
    const std::string path = build_path("tmp_bad.lex");
    {
        std::ofstream out(std::filesystem::u8path(path), std::ios::binary);
        out << "IDENT [A-Za-z\n";  // 字符类未闭合
    }
    mc::DiagnosticSink diags;
    CHECK(!mc::lexgen::generate(path, build_path("tmp_lexgen"), diags));
    CHECK(diags.hasErrors());
    CHECK_EQ(diags.all().front().code, std::string("E9001"));
}

TEST(lexgen_accepts_crlf_and_mixed_line_endings) {
    const std::string lines[] = {
        "# Line ending regression", "", " \t", "%keyword int if", "%skip WS", "IDENT [a-z]+",
        "WS [ \\t\\r\\n]+",
    };
    std::string reference;
    for (int variant = 0; variant < 3; ++variant) {
        const std::string path = build_path("tmp_line_endings_" + std::to_string(variant) + ".lex");
        const std::string out_dir = build_path("tmp_line_endings_" + std::to_string(variant));
        std::filesystem::create_directories(std::filesystem::u8path(out_dir));
        {
            std::ofstream out(std::filesystem::u8path(path), std::ios::binary);
            for (std::size_t i = 0; i < std::size(lines); ++i) {
                out << lines[i];
                if (variant == 0)
                    out << '\n';
                else if (variant == 1)
                    out << "\r\n";
                else if (i + 1 < std::size(lines))
                    out << (i % 2 == 0 ? "\r\n" : "\n");
            }
        }
        mc::DiagnosticSink diags;
        CHECK(mc::lexgen::generate(path, out_dir, diags));
        CHECK(!diags.hasErrors());
        const std::string generated = read_file(std::filesystem::u8path(out_dir) / "lexer.gen.cpp");
        CHECK(generated.rfind("// GENERATED - DO NOT EDIT", 0) == 0);
        CHECK(generated.find('\r') == std::string::npos);
        if (variant == 0)
            reference = generated;
        else
            CHECK_EQ(generated, reference);
    }
}

TEST(lexgen_preserves_diagnostic_line_after_crlf_blank_lines) {
    const std::string path = build_path("tmp_bad_crlf.lex");
    {
        std::ofstream out(std::filesystem::u8path(path), std::ios::binary);
        out << "# Invalid regex on line 4\r\n\r\n \t\r\nIDENT [a-z\r\n";
    }
    mc::DiagnosticSink diags;
    CHECK(!mc::lexgen::generate(path, build_path("tmp_lexgen"), diags));
    CHECK_EQ(diags.errorCount(), static_cast<std::size_t>(1));
    CHECK_EQ(diags.all().front().code, std::string("E9001"));
    CHECK_EQ(diags.all().front().line, 4);
}

TEST(lexgen_accepts_non_ascii_paths) {
    // 回归：UTF-8 路径（中文目录/文件名）在 Windows 下必须可读写，不依赖 ANSI 代码页。
    const std::filesystem::path root = std::filesystem::u8path(build_path("中文目录"));
    const std::filesystem::path out_dir = root / "gen";
    std::filesystem::create_directories(out_dir);

    const std::filesystem::path spec_path = root / "mini-c.lex";
    {
        std::ofstream output(spec_path, std::ios::binary);
        output << read_file(std::filesystem::u8path(source_path("specs/mini-c.lex")));
    }

    mc::DiagnosticSink diags;
    CHECK(mc::lexgen::generate(spec_path.u8string(), out_dir.u8string(), diags));
    CHECK(!diags.hasErrors());
    CHECK_EQ(read_file(out_dir / "lexer.gen.cpp"),
             read_file(std::filesystem::u8path(source_path("gen/lexer.gen.cpp"))));
}
