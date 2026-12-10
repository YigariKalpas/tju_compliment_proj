// 诊断单测：格式、分级计数、上限截断（防止"一次报一千个错"）。
#include "common/diagnostic.h"
#include "tinytest.h"

TEST(diagnostic_format_with_position) {
    mc::Diagnostic d{mc::Level::Error, std::string(mc::codes::kUnexpectedToken), "期望 ';'，实际得到 '}'", 7,
                     13};
    CHECK_EQ(d.format(), std::string("7:13 error E3001: 期望 ';'，实际得到 '}'"));
    CHECK(d.isError());
}

TEST(diagnostic_format_without_position) {
    mc::Diagnostic d{mc::Level::Warning, std::string(mc::codes::kUnusedVariable), "变量 'x' 从未使用", 0, 0};
    CHECK_EQ(d.format(), std::string("warning W2003: 变量 'x' 从未使用"));
}

TEST(sink_counts_errors_and_warnings) {
    mc::DiagnosticSink sink;
    sink.error(mc::codes::kUndeclared, "未声明的标识符 'y'", 3, 5);
    sink.warning(mc::codes::kUseBeforeAssign, "变量 'y' 在赋值前被使用", 3, 5);
    CHECK_EQ(sink.all().size(), 2u);
    CHECK_EQ(sink.errorCount(), 1u);
    CHECK_EQ(sink.warningCount(), 1u);
    CHECK(sink.hasErrors());
    CHECK(!sink.overflowed());
}

TEST(sink_truncates_after_limit) {
    mc::DiagnosticSink sink(3);
    for (int i = 0; i < 10; ++i)
        sink.error(mc::codes::kUnexpectedToken, "错", i + 1, 1);
    CHECK_EQ(sink.all().size(), 3u);  // 只留前 3 条
    CHECK(sink.overflowed());         // 但要如实标记"还有更多"
}

TEST(sink_clear) {
    mc::DiagnosticSink sink(5);
    sink.error(mc::codes::kRedefinition, "重复定义", 1, 1);
    sink.clear();
    CHECK_EQ(sink.all().size(), 0u);
    CHECK(!sink.hasErrors());
}
