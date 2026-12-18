// 词法生成器内部结构：规则解析、正则 AST、NFA/DFA、代码生成。
// 只给 src/lexgen/ 内部与单测使用；对外接口只有 lexgen/lexgen.h。
#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "common/bitset.h"
#include "common/diagnostic.h"
#include "common/token_table.h"

namespace mc::lexgen {

// DFA 状态在 kKindByState 里的三种取值。
constexpr int kNoAccept = -1;
constexpr int kSkipState = -2;

struct SourceLocation {
    int line = 0;
    int column = 0;
};

struct LexRule {
    std::string token;    // 规则名（运行时编号由共享 TokenTable 给出）
    std::string pattern;  // 正规式原文
    int line = 0;         // 规则在 .lex 中的行号
    int column = 1;       // 规则 TOKEN 在 .lex 中的 1 基列号
};

struct LexSpec {
    std::vector<std::string> keywords;
    std::vector<SourceLocation> keywordLocations;  // 与 keywords 一一对应
    std::vector<std::string> skips;                // %skip 声明的 token 名
    std::vector<SourceLocation> skipLocations;     // 与 skips 一一对应
    std::vector<LexRule> rules;
};

// 解析 .lex：`#` 整行注释、`%keyword`、`%skip`、`TOKEN  <正规式>`，并保留声明列号。
// 语法错误写 diags（E9001）并返回 false。
bool parse_spec(std::string_view text, LexSpec& spec, DiagnosticSink& diags);

// 校验声明并按源文件行列顺序建立共享 TokenTable（A1）。重复、冲突、保留名、
// 非法名称和未知 %skip 均写带位置的 E9001 并返回 false。
bool build_token_table(const LexSpec& spec, TokenTable& out, DiagnosticSink& diags);

// ── 正则 AST ────────────────────────────────────────────────────────────────
enum class ReKind { Empty, CharSet, Concat, Alt, Star, Plus, Opt };

struct ReNode {
    ReKind kind = ReKind::Empty;
    BitSet chars{256};  // 仅 CharSet 使用
    std::vector<std::unique_ptr<ReNode>> kids;
};

// 支持：连接、`|`、`* + ?`、`( )`、`[ ]`（含区间与 `^` 取反）、转义、`.`。
// 解析失败写 diags（E9001）并返回 nullptr。
std::unique_ptr<ReNode> parse_regex(std::string_view pattern, int line, DiagnosticSink& diags);

// ── NFA ─────────────────────────────────────────────────────────────────────
struct NfaEdge {
    int to = -1;
    bool epsilon = false;
    BitSet chars{256};  // 非 epsilon 边：字符集合
};

struct Nfa {
    std::vector<std::vector<NfaEdge>> edges;
    std::vector<int> acceptRule;  // 每个状态命中的规则下标；-1 = 非接受
    int start = -1;
};

// 每条规则一个片段，合到一个全局起点；接受态上记规则下标（下标越小优先级越高）。
Nfa build_nfa(const std::vector<std::unique_ptr<ReNode>>& regexes);

// ── DFA ─────────────────────────────────────────────────────────────────────
struct DfaState {
    BitSet nfaStates{0};
    int acceptRule = -1;
    std::array<int, 256> trans{};
};

struct Dfa {
    std::vector<DfaState> states;
    int start = 0;
};

Dfa subset_construct(const Nfa& nfa);

// 划分细化（Moore）：接受规则不同一律分开，保证最小化后语义不变。
Dfa minimize(const Dfa& dfa);

// 规则文件 → 正则 → NFA → DFA → 最小化 DFA 的共享编译结果。
// generate() 与自动机图导出都走这一条路径，保证图与生成表来自同一份真实结构。
struct CompiledLex {
    LexSpec spec;
    TokenTable tokens;  // 由 .lex 声明校验/编号得到的共享表
    Nfa nfa;
    Dfa dfa;
    Dfa minDfa;
};
bool compile_spec(const std::string& spec_path, DiagnosticSink& diags, CompiledLex& out);

// ── 代码与映射 ──────────────────────────────────────────────────────────────
// 内建名称的固定映射，供 #42 的既有测试与独立工具使用；生成器写表必须走 TokenTable。
int token_kind_of(std::string_view name, bool* known);
int keyword_kind_of(std::string_view text, bool* known);

// 生成 gen/lexer.gen.cpp 的文本（确定性输出，便于漂移检查）。
bool emit_scanner(const LexSpec& spec, const TokenTable& tokens, const Dfa& dfa, std::string& code,
                  DiagnosticSink& diags);

// 生成 gen/token_kinds.gen.h 与 gen/token_table.gen.cpp 的文本。
std::string emit_token_kinds(const TokenTable& tokens);
std::string emit_token_table(const TokenTable& tokens);

}  // namespace mc::lexgen
