#include "tinytest.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "lexgen/lexgen.h"

namespace {

std::string read_file(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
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
    std::filesystem::create_directories(out_dir);

    mc::DiagnosticSink diags;
    CHECK(mc::lexgen::generate(source_path("specs/mini-c.lex"), out_dir, diags));
    CHECK(!diags.hasErrors());

    const std::string generated = read_file(out_dir + "/lexer.gen.cpp");
    CHECK(generated.rfind("// GENERATED - DO NOT EDIT", 0) == 0);
    // 仓库里的生成物必须与生成器输出一致；不一致说明忘了重新生成。
    CHECK_EQ(generated, read_file(source_path("gen/lexer.gen.cpp")));
}

TEST(lexgen_reports_bad_spec) {
    const std::string path = build_path("tmp_bad.lex");
    {
        std::ofstream out(path, std::ios::binary);
        out << "IDENT [A-Za-z\n";  // 字符类未闭合
    }
    mc::DiagnosticSink diags;
    CHECK(!mc::lexgen::generate(path, build_path("tmp_lexgen"), diags));
    CHECK(diags.hasErrors());
    CHECK_EQ(diags.all().front().code, std::string("E9001"));
}
