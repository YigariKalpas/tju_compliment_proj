# 词法自动机图与状态数说明（#12）

本文件说明词法生成器真实 NFA、DFA、最小化 DFA 的导出接口、DOT 编码约定、当前 `specs/mini-c.lex` 的状态数与 Graphviz 产物。

## 1. 数据来源与接口

导出接口位于 `src/lexgen/automata.h`，实现位于 `src/lexgen/automata_export.cpp`。`lexgen::generate()` 与图导出共用 `lexgen_internal.h` 中的 `compile_spec()`：同一条路径完成

```
规则文件 → parse_spec → parse_regex → build_nfa（Thompson）
        → subset_construct（子集构造）→ minimize（Moore 划分）
```

因此图与 `gen/lexer.gen.cpp` 中的表来自同一份真实结构，不是重新拼的示意图。

```cpp
#include "lexgen/automata.h"

mc::DiagnosticSink diags;
mc::lexgen::AutomataGraphs graphs;
if (!mc::lexgen::write_automata_graphs("specs/mini-c.lex", "out", diags, &graphs)) {
    // 规则读取/正则错误/写出失败：diags 中为 E9001
    return 1;
}
// graphs.nfaStates / dfaStates / minStates：三个阶段的状态数
// graphs.nfaDot / dfaDot / minDot：对应的 DOT 文本
```

- `build_automata_graphs(specPath, diags)`：只构造并返回 `AutomataGraphs`，不写文件；规则错误写 `E9001` 并返回 `std::nullopt`。
- `write_automata_graphs(specPath, outDir, diags, graphs = nullptr)`：在已存在的 `outDir` 写出 `nfa.dot`、`dfa.dot`、`min.dot`（UTF-8 路径按 `u8path` 处理）；写出失败写 `E9001` 并返回 `false`。
- `mc` 的 `--dump-nfa/--dump-dfa/--dump-min` 命令行参数由 **#18（D 的 CLI）** 接入；#18 可直接调用上述接口，#19 页面使用其输出或 API 返回的 DOT/状态数。

## 2. DOT 编码约定

- **NFA**（`digraph "nfa"`）：节点 `N0…Nn`，初态带 `（初态）`；Thompson 构造的接受态用双圈表示，标签写 `接受: <规则名>`，`%skip` 规则标为 `（skip）`；ε 边标签为 `ε`，字符边为 `[字符集]`。
- **DFA**（`digraph "dfa"`）：节点 `D0…Dn`，子集构造后的初态带 `（初态）`；接受态双圈，标签写该状态命中的规则（按最小编号规则优先，与扫描器一致）。
- **最小化 DFA**（`digraph "min"`）：节点 `M0…Mn`，Moore 划分先按接受规则分组再细化；初态/接受态标记同 DFA；其状态数应与 `gen/lexer.gen.cpp` 的 `kStateCount` 一致。
- **边标签**：指向同一目标状态的边合并为一个标签，字符集取并集。字符集写成 `[A-Za-z0-9_]` 这样的紧凑形式；连续字符用 `A-Z` 区间，控制字符写 `\t`/`\n`/`\r`，不可打印或非 ASCII 字节写 `\xNN`。为避免与区间分隔符混淆，字面量连字符写 `\x2D`，右方括号、脱字符和反斜杠分别写 `\x5D`、`\x5E`、`\x5C`；例如 `[-!0]` 与 `[!-0]` 分别显示为 `[!\x2D0]` 与 `[!-0]`。NFA 中同一对状态若同时有 ε 边和字符边，写作 `ε | [...]`。
- DOT 由 `src/viz/dot.cpp` 的 `mc::viz::to_dot()` 生成，沿用 `fontname="Microsoft YaHei"` 与统一转义，可直接交给 Graphviz。

## 3. `specs/mini-c.lex` 实测状态数（2026-12-14）

规则数 22 条（含 2 条 skip）。实际导出结果：

| 阶段 | 状态数 | 接受态数 | DOT 边数（合并同目标字符集后） | 文件 |
|---|---:|---:|---:|---|
| NFA（Thompson） | 71 | 22 | 76 | `nfa.dot` |
| DFA（子集构造） | 28 | 24 | 31 | `dfa.dot` |
| 最小化 DFA（Moore） | 26 | 22 | 29 | `min.dot` |

最小化 DFA 的 26 个状态与仓库生成物 `gen/lexer.gen.cpp` 中 `kStateCount = 26` 一致。测试会独立重建 `parse_spec → parse_regex → build_nfa → subset_construct → minimize`，核对接口返回的状态数、DOT 节点数、双圈接受态数量都与真实结构一致，并检查 NFA/DFA/最小化图的关键标签。

## 4. Graphviz 产物与复现

```powershell
# 构建后运行测试；用例 lexgen_automata_writes_dot_files 会写出
# build/tmp_lexgen_graphs/{nfa,dfa,min}.dot
.\build\mc_tests.exe
dot -Tsvg build/tmp_lexgen_graphs/nfa.dot -o docs/img/lexgen-nfa.svg
dot -Tsvg build/tmp_lexgen_graphs/dfa.dot -o docs/img/lexgen-dfa.svg
dot -Tsvg build/tmp_lexgen_graphs/min.dot -o docs/img/lexgen-min.svg
```

仓库内已保存本次实际生成的 DOT/SVG 证据：

- [lexgen-nfa.dot](img/lexgen-nfa.dot) / [lexgen-nfa.svg](img/lexgen-nfa.svg)
- [lexgen-dfa.dot](img/lexgen-dfa.dot) / [lexgen-dfa.svg](img/lexgen-dfa.svg)
- [lexgen-min.dot](img/lexgen-min.dot) / [lexgen-min.svg](img/lexgen-min.svg)

图上可直接看到：`N0` 为 NFA 初态并发出 ε 边；接受态为双圈且标签含规则名（`IDENT`、`NUMBER`、`WS（skip）` 等）；字符集范围（如 `[A-Za-z_]`、`[0-9]`）与关键字的双字符规则（`<=`、`==` 等）均可读。NFA 71 → DFA 28 → 最小化 26 的变化对应真实构造过程。

## 5. 测试与文档同步

- 新增 `tests/unit/test_lexgen_automata.cpp`（5 条用例）：图/状态数与独立编译结果一致、DOT 节点与接受态计数、字面量连字符与区间连字符标签可区分、DOT 文件写出、坏规则与写失败返回 `E9001`。
- 导出错误沿用 `docs/error-codes.md` 的 `E9001`，未新增错误码。
- 工具辅助记录：接口草案、实现、测试与文档由 AI 辅助完成；成员应能讲解 Thompson 构造、子集构造、Moore 划分按接受规则分组，以及上述 DOT 编码与状态数统计。
