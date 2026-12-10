#include "tinytest.h"

#include <string>

#include "front/token.h"

TEST(token_kind_names_are_stable) {
    CHECK_EQ(std::string(mc::to_string(mc::TokenKind::KwInt)), std::string("int"));
    CHECK_EQ(std::string(mc::to_string(mc::TokenKind::Ident)), std::string("IDENT"));
    CHECK_EQ(std::string(mc::to_string(mc::TokenKind::Le)), std::string("<="));
    CHECK_EQ(std::string(mc::to_string(mc::TokenKind::Semi)), std::string(";"));
    CHECK_EQ(std::string(mc::to_string(mc::TokenKind::Eof)), std::string("<eof>"));
}

TEST(token_keyword_lookup_is_case_sensitive) {
    const auto kw = mc::keyword_kind("while");
    CHECK(kw.has_value());
    if (kw)
        CHECK_EQ(static_cast<int>(*kw), static_cast<int>(mc::TokenKind::KwWhile));

    CHECK(!mc::keyword_kind("whil").has_value());  // 前缀不是关键字
    CHECK(!mc::keyword_kind("Int").has_value());   // 大小写敏感
    CHECK(!mc::keyword_kind("int1").has_value());  // 是合法 IDENT，但不是关键字
    CHECK(mc::keyword_kind("read").has_value());
}

TEST(token_contract_defaults) {
    // README §6：位置必须由扫描器填；默认值只能是"未填"的 0，正常 token 流里不允许出现。
    mc::Token t;
    CHECK_EQ(static_cast<int>(t.kind), static_cast<int>(mc::TokenKind::Eof));
    CHECK_EQ(t.line, 0);
    CHECK_EQ(t.col, 0);
    CHECK_EQ(t.ival, 0);
    CHECK(t.lexeme.empty());
}
