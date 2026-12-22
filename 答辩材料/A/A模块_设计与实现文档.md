# mini-C 编译器 A 模块文档：词法生成器、自动机与统一 Token 体系

> 依据：`develop` 实际代码与本地实测（2026-12-19；代码快照 `1c03cc4`，其后仅合入文档 PR #51）。
> 范围：只写 **A（@YigariKalpas）负责并实际交付的部分**：#6 词法验收与规则实验、#12 自动机图与状态数、#23 自定义 token 与统一编号、#21 回归冻结支持及 A 侧评审/测试配合。B/C/D 的 LALR、AST、语义、TAC、解释器和页面后续修复不在本文范围。
> 用途：供《程序设计文档》A 部分取材与 A 模块答辩使用；本目录为 A 模块答辩材料，提交供 #22 汇总使用。

## 1. 范围与一句话结论

**一句话结论：A 负责把 `specs/mini-c.lex` 这份规则编译成可执行的词法分析器，并把 token 名称、编号、自动机图和回归证据做成可复核的产物。**

A 模块的主线可以概括为“规则进、分析器出”：

- 生成期：`specs/mini-c.lex` → 规则解析 → 动态 `TokenTable` 与 RE AST → Thompson NFA → 子集构造 DFA → Moore 最小化 → 生成 `gen/lexer.gen.cpp`、`gen/token_kinds.gen.h`、`gen/token_table.gen.cpp` 与 parser 生成物一起写出。
- 运行期：`TableScanner` 读取生成表，按最长匹配扫描源码，完成关键字改判、数字解析、位置记录和词法诊断。
- 可观测产物：NFA/DFA/最小化 DOT/SVG、状态数 71/28/26、6 个规则变化实验、黄金 token 用例、共享 token 映射测试和生成器失败回滚测试。

## 2. A 的交付清单与可追溯位置

| 任务 | A 的交付 | 对应 PR / 合并提交 | 主要证据 |
|---|---|---|---|
| #6 词法样例与边界回归验收 | 黄金 token、边界用例、6 个规则变化实验、`docs/lexgen.md`；补充 UTF-8 路径修复 | PR #35 合并 `cdf4695`；PR #31 合并 `a179ad1` | `tests/golden/`、`experiments/lexgen/`、`docs/lexgen.md` |
| #12 自动机图与状态数 | `build_automata_graphs` / `write_automata_graphs`、DOT 编码、状态数导出、DOT/SVG 产物 | PR #37 合并 `9937cb6` | `src/lexgen/automata.cpp`、`automata_export.cpp`、`docs/img/lexgen-*`、`docs/lexgen-automata.md` |
| #23 自定义 token 与统一编号 | 设计稿；动态 `TokenTable`、生成枚举与共享表、lexgen/parsegen 统一编号、失败回滚、端到端夹具与文档 | 设计 PR #38 合并 `93aadf1`；实现 PR #47 合并 `4ea0227` | `src/common/token_table.h`、`src/lexgen/token_table.cpp`、`docs/custom-tokens.md` |
| #21 回归测试与冻结 | 早期基线文档、冻结记录、收口候选验证与证据文档 | PR #39 合并 `ba11457`；PR #51 合并 `6e0cac0` | `docs/evidence/issue21-regression-baseline.md`、#21 评论 |
| #41 测试补充（A 侧） | 补齐生成器失败场景自动化回归（lex 正则错误、文法读取错误、分析表冲突、成功替换） | PR #49（head `8bda4f0`，等待 D/B 复审） | `tests/e2e/mc_gen.py`、#41 评论 |
| #19 页面支撑（A 侧） | 本地页面原型与基础版本正式提交；用户界面评审支持 | PR #48 合并 `1c03cc4` | `web/`、#19/#20 评论；后续修复以 D 的 PR #50 为准 |
| 评审与协作 | 复核 #7 文档/接口、#13 FIRST/LR/LALR、#14/#42 Token 映射与解析驱动 | PR #34、#40、#43 | 对应 PR 评审记录 |

A 模块的边界：不负责 B 的 FIRST/项集/LALR 表与解析驱动、C 的语义/TAC、D 的解释器/CLI/页面的后续修复；本文只引用它们作为配合上下文，不把他人实现算作 A 的工作。

## 3. 总体设计

### 3.1 生成数据流（词法生成与语法表分支）

![图 A-1 生成与运行时数据流：lexgen 生成 3 份词法/Token 源码，parsegen 依据 .y 与共享 TokenTable 生成 gen/parser.gen.cpp](assets/pipeline.png)

图 A-1 给出生成期与运行期的分工。关键设计点如下：

- 生成期（lexgen 路径）：`parse_spec` 保留规则声明行列号；一条路径构造 RE AST、NFA、DFA 与最小化 DFA，`src/lexgen/codegen.cpp` 写出 `gen/lexer.gen.cpp`、`gen/token_kinds.gen.h`、`gen/token_table.gen.cpp` **三份**词法/Token 生成物；另一条路径构造共享 `TokenTable`。
- 语法表分支：`src/parsegen/parsegen.cpp` 读取 `specs/mini-c.y`，使用同一块 `TokenTable` 校验 `.y %token`，生成第四份 `gen/parser.gen.cpp`。`parser.gen.cpp` 不是 lexgen 的产物；`mc-gen` 在临时目录中依次调用 lexgen/parsegen，成功后再统一备份/替换四份文件。
- 运行期：`front/scanner.cpp` 的 `TableScanner` 只读取生成的表，不依赖规则解析器。
- 图与表的关系：`src/lexgen/automata_export.cpp:178` 与 `src/lexgen/lexgen.cpp:164` 分别调用 `compile_spec()`；相同规则通过同一套算法分别构造自动机图和扫描表，但两次调用可以在不同时间、不同规则版本上运行。修改 `specs/mini-c.lex` 后必须重新运行 `mc-gen` 并重新构建，运行中的扫描器才会反映新规则；自动机图也只反映导出时的规则。

### 3.2 主要数据结构

| 结构 | 位置 | 作用 |
|---|---|---|
| `LexRule` / `LexSpec` | `src/lexgen/lexgen_internal.h` | 保存规则名、模式、行列号，以及关键字、skip、声明位置 |
| `ReNode` | `src/lexgen/lexgen_internal.h` | 正则 AST：连接、选择、`* + ?`、字符集等 |
| `Nfa` / `NfaEdge` | `src/lexgen/lexgen_internal.h` | ε 边与字符集边；每规则一个接受态并记录规则号 |
| `Dfa` / `DfaState` | `src/lexgen/lexgen_internal.h` | 256 字节转移表、接受规则号与对应 NFA 状态集 |
| `TokenTable` / `TokenEntry` | `src/common/token_table.h` | 内建 token 信息、自定义名称、编号、显示文本、是否关键字与位置 |
| `LexerTables` | 生成物 `gen/lexer.gen.cpp` | `stateCount`、`startState`、`kindByState`、`transition`、`keywords` |
| `AutomataGraphs` | `src/lexgen/automata.h` | 三阶段状态数、DOT 文本与导出结果 |

`TokenKind` 的枚举由生成物 `gen/token_kinds.gen.h` 提供：内建 0–27 的名字和数值保持不变，自定义 token 按编号追加安全枚举名（如 `Custom28`）；运行时 `front/token.h` 包含该生成枚举，`front/token.cpp` 只保留 `format`，名称/显示/反查由 `gen/token_table.gen.cpp` 提供。

## 4. 详细设计与算法

### 4.1 规则解析与正则 AST

`specs/mini-c.lex` 是词法规则的唯一真源。A 实现的 `src/lexgen/lexgen.cpp` 读取规则行、`%keyword` 与 `%skip`，保留每个声明的源文件行、列；`src/lexgen/regex.cpp` 将规则右侧解析为正则 AST，支持连接、选择、`*`、`+`、`?`、括号、字符类与转义。正则解析错误和规则读取错误统一进入 `E9001`，并带声明位置。

A 在 #6 中专门修正了 `specs/mini-c.lex` 两处误导性注释：`==` 优先于 `=` 是因为**最长匹配**（长度为 2），不是等长优先；声明顺序只在匹配长度相同的规则之间生效。该结论随后由 `experiments/lexgen/` 的 05/06 两个等长顺序实验验证，正式规则内容与声明顺序未改变。

### 4.2 Thompson NFA 构造

`src/lexgen/automata.cpp` 的 `build()` 为每个 RE 节点返回 `Frag{start, accept}`，按 Thompson 构造规则连接子片段：

- 空串与字符集：建立起点、接受点及 ε 边或字符集边；
- 连接：前一片段接受点以 ε 边连到后一片段起点；
- 选择：新建起点/接受点，向各分支发 ε 边；
- `*`、`+`、`?`：按各自 ε 边回边/旁路边构造。

每条规则得到一个接受态，`acceptRule[accept] = rule`；全局新建一个起点，以 ε 边连向所有规则起点。这样一份 NFA 同时识别所有规则，后续 DFA 的接受态可以记录“命中的最小规则号”。

对 `specs/mini-c.lex` 的实际结果是：**22 条规则（含 2 条 skip）→ NFA 71 个状态、22 个接受态、合并同目标字符集后 76 条边**。

### 4.3 子集构造 DFA

`subset_construct()` 的输入是 NFA，输出是 256 字节字母表上的 DFA：

1. 从所有 NFA 边收集实际出现的字符，形成字母表集合；`BitSet` 表示状态集合和字符集。
2. 初态为 `ε-closure({nfa.start})`；`epsilon_closure()` 用显式栈遍历 ε 边。
3. 对当前状态集的每个字符符号计算 `move + ε-closure`；用 `BitSet::toHex()` 作为状态集键，`unordered_map<string, int>` 去重。
4. 只为真实出现的字符方向建立转移，未出现的字符保持 `-1`；接受规则取状态集中最小规则号。

实现的字符字母表是 **256 字节**，没有另做字符等价类压缩；非 ASCII 字符不能作为标识符字符，扫描时按 `E1004` 报告。对 mini-C 的实际结果是：**DFA 28 个状态、24 个接受态、31 条边**。

### 4.4 Moore 最小化

`minimize()` 采用 Moore 划分：

1. 初始分组按接受规则（含无接受规则的 `-1`）划分；因此 skip 规则与普通规则、不同接受规则不会先验合并。
2. 反复为每个状态构造签名：`(当前组号, 256 个字符转移的目标组号序列)`；按签名重新分组，直到分组不再变化。
3. 每组取一个代表状态，生成最小化 DFA 的转移与接受规则。

对 mini-C 的实际结果是：**最小化 DFA 26 个状态、22 个接受态、29 条边**；该状态数与生成的 `gen/lexer.gen.cpp` 中 `kStateCount = 26` 一致。选择 Moore 划分的原因是当前规模（28 状态）下实现简单、确定、便于验证；项目不声称它在理论上优于 Hopcroft，也不依赖表压缩。

![图 A-2 mini-C 词法自动机三阶段实测状态数与边数](assets/automata-summary.png)

图 A-2 的三个数字来自 `mc --dump-nfa --dump-dfa --dump-min` 的实际输出与 `docs/lexgen-automata.md` 的统计；完整 DOT/SVG 见 `docs/img/lexgen-nfa.{dot,svg}`、`lexgen-dfa.{dot,svg}`、`lexgen-min.{dot,svg}`。

### 4.5 自动机图导出

`src/lexgen/automata_export.cpp` 提供两个接口：

- `build_automata_graphs(specPath, diags)`：只构图并返回 `AutomataGraphs`（三阶段状态数 + 三份 DOT 文本）；
- `write_automata_graphs(specPath, outDir, diags, graphs)`：把 `nfa.dot`、`dfa.dot`、`min.dot` 写到已存在目录。

DOT 使用真实 NFA/DFA/最小化结构：NFA 节点 `N0…`、接受态双圈并标注规则名（skip 标 `（skip）`）；DFA/最小化节点 `D0…`/`M0…`；同目标字符集合并且合边，字符集用 `[A-Za-z0-9_]` 等紧凑表示，字面量连字符写 `\x2D` 以免与区间混淆。CLI 的 `--dump-nfa`、`--dump-dfa`、`--dump-min` 已由 D 接入这些接口，并输出 `NFA=71 DFA=28 MIN=26`。

### 4.6 生成物与运行时扫描器

`src/lexgen/codegen.cpp` 在 lexgen 路径中生成三份词法/Token 产物；第四份 `gen/parser.gen.cpp` 由 `src/parsegen/parsegen.cpp` 根据 `specs/mini-c.y` 和同一 `TokenTable` 生成，不是 lexgen 的产物：

- `gen/lexer.gen.cpp`：`stateCount`、`startState`、`kindByState`（`kNoAcceptState=-1`、`kSkipState=-2` 或 token 编号）、`stateCount*256` 的 `transition` 扁平移入表、`keywords` 表；
- `gen/token_kinds.gen.h`：内建枚举及自定义 `CustomN` 枚举；
- `gen/token_table.gen.cpp`：`grammar_name`、`to_string`、`token_kind_by_name`、`keyword_kind` 的共享实现；
- `gen/parser.gen.cpp`：parsegen 依据 `.y` 与共享 `TokenTable` 生成的 LALR 分析表；`mc-gen` 将四份文件一起交给临时目录/备份替换流程。

运行时 `TableScanner::next()` 的核心是最长匹配与回退：

- 从 `startState` 出发按字符推进，**记录最后一个接受态的位置、行、列和 token 类型**；
- 无法继续时回退到最后一个接受点；若命中的是 skip 状态，则继续下一轮；
- 关键字不是单独手写判断：IDENT 扫描完成后与生成的关键字表比较，精确匹配才改判为关键字；`intx` 仍是 IDENT；
- 数字用独立解析累加，溢出时饱和到 `INT_MAX` 并报 `W1003`；
- 位置按 1 基记录，列按 UTF-8 码点推进；非法 ASCII 字符报 `E1001`，非 ASCII 报 `E1004`，每次产生一个 `Error` token 并继续扫描，便于后续一次报告多个词法错误。

### 4.7 自定义 token 与统一编号（#23）

`TokenTable` 是生成期与运行期共享的 token 映射核心：

1. **编号顺序**：把 `%keyword` 的每个词和所有规则行按 `.lex` 的**行、列**稳定排序；内建 token 保持 0–27 且保留其名称/显示文本；自定义 token 从 28 起按首次声明顺序编号；`%skip` 规则不进入编号表。
2. **声明校验**：名称须匹配 `[A-Za-z_][A-Za-z0-9_]*`；`Eof`/`Error` 不可声明；内建名称必须放在正确的位置（关键字放 `%keyword`、规则名放规则行、skip 不可用内建名）；重复关键字、重复规则、关键字/规则名冲突、未知 `%skip` 均报 `E9001`，带声明行列。
3. **统一映射**：`lexgen` 使用动态表生成扫描器；`parsegen` 新增接收同一 `TokenTable` 的 `generate` 重载，由 `mc-gen` 校验 `.y` 中所有 `%token` 都由本次 `.lex` 声明；运行时解析表通过生成的共享表 `grammar_name(kind)` 查列名。
4. **兼容性**：内建 0–27 的数值、枚举名、`format` 显示规则与既有 mini-C 输出保持不变；自定义枚举按编号生成安全名（如 `Custom28`），原始名称保存在共享表中。

验收夹具 `tests/fixtures/custom-tokens/rules.lex` 在完整 mini-C 规则后加入 `PERCENT %` 与 `%keyword times`，小文法 `Expr : NUMBER PERCENT NUMBER | NUMBER times NUMBER ;`。实际生成 `PERCENT=28`、`times=29`；`5%3` 的 `format` 为 `1:1 NUMBER 5`、`1:2 PERCENT`、`1:3 NUMBER 3`、`1:4 <eof>`；`5 times 3` 中的 `times` 为关键字，`timesx` 仍为 IDENT；小文法接受 `5%3` 与 `5 times 3`，拒绝 `5 times` 与 `5%3%3`。

### 4.8 失败写出、替换与回滚（A5 实现）

`mc-gen` 不直接往目标目录写生成物：

- 先在目标目录同级的临时目录 `.mc-gen-tmp-*` 中完成 lexgen/parsegen 的全部校验与四份文件生成；生成失败时清理临时目录，旧生成物不被触碰。
- 全部成功后，`src/common/artifact_writer.cpp` 先把目标目录已有四份文件备份到 `staging/.backup/`，再逐文件 `rename` 替换；任一替换失败按逆序移除已移入文件并恢复旧文件。
- 返回值区分 `Committed`、`FailedRolledBack`、`FailedRollbackIncomplete`；回滚本身也不完整时保留 `staging/.backup/`，并在 `E9001` 中给出备份路径；只有完整回滚或未开始替换才清理临时目录。
- 兼容性口径：**逐文件替换不是跨文件原子事务**，替换窗口内并发读者可能看到新旧混合；项目以失败回滚保证最终一致性，不把它称为跨文件原子操作。退出码为成功 0、可诊断生成错误 1、命令行用法错误 2、未预期异常 3。

## 5. 系统实现与关键代码位置

| 文件 | A 侧职责 | 答辩时应能说明 |
|---|---|---|
| `src/lexgen/lexgen.cpp` | 规则解析、`compile_spec`、`generate`、UTF-8 路径与文件写出 | 为什么规则文件是唯一真源；生成失败如何不覆盖旧文件 |
| `src/lexgen/regex.cpp` | 正则解析与字符集合并 | 支持的元字符与转义；错误如何带行列 |
| `src/lexgen/automata.cpp` | Thompson 构造、ε-闭包、子集构造、Moore 最小化 | `Frag` 如何连接；为什么用 `BitSet::toHex()` 去重；最小化何时停止 |
| `src/lexgen/codegen.cpp` | 扫描器表、token 枚举与共享表源码生成 | 生成的数组与运行期 `LexerTables` 的对应关系 |
| `src/lexgen/token_table.cpp` | 声明排序、编号与诊断 | 为什么按行列而非按解析后的容器顺序编号；skip 为什么不编号 |
| `src/lexgen/automata_export.cpp` | 三阶段 DOT 图与图导出接口 | 图为何不是手画；边标签如何合并字符集 |
| `src/front/scanner.cpp` | `TableScanner` 最长匹配、skip、关键字改判、数字与错误处理 | 回退到哪个位置；为什么 `intx` 是 IDENT；错误为什么继续扫描 |
| `src/lexgen/lexgen_internal.h` | `LexSpec`/`ReNode`/`Nfa`/`Dfa` 等内部结构 | 图与表复用同一套构造算法（分别调用 `compile_spec`；修改规则后需重新生成并构建） |
| `src/common/artifact_writer.*`、`src/cli/mc_gen_main.cpp` | 临时目录、备份、替换、回滚与退出码 | 为什么不直接写目标目录；回滚不完整如何保留唯一旧副本 |

关键代码片段（答辩时按需指向源码，不整文件粘贴）：

```cpp
// src/front/scanner.cpp：最长匹配 + 回退（节选意图）
int state = tables_.startState;
std::size_t last_pos = begin;
int last_kind = front::kNoAcceptState;
while (pos_ < source_.size()) {
    int next = tables_.transition[state * 256 + (unsigned char)source_[pos_]];
    if (next < 0) break;
    advance();
    state = next;
    int kind = tables_.kindByState[state];
    if (kind != front::kNoAcceptState) {
        last_pos = pos_; last_kind = kind; /* 同步记录行列 */
    }
}
if (last_kind != front::kNoAcceptState) {
    pos_ = last_pos; /* 回退到最后一个接受点 */
}
```

```cpp
// src/lexgen/automata.cpp：子集状态去重（节选意图）
epsilon_closure(nfa, moved);
const std::string key = moved.toHex();
auto found = index.find(key);
if (found == index.end()) {
    int target = static_cast<int>(dfa.states.size());
    index.emplace(key, target);
    dfa.states.push_back(make_dfa_state(moved, state_count));
}
```

```cpp
// src/lexgen/token_table.cpp：按源文件行列统一排序（节选意图）
std::stable_sort(declarations.begin(), declarations.end(),
    [](const Declaration& a, const Declaration& b) {
        if (a.line != b.line) return a.line < b.line;
        return a.column < b.column;
    });
```

## 6. 测试与实测证据

### 6.1 本地构建与测试（`develop 1c03cc4`，2026-12-19）

环境：Windows、MinGW g++ 16.2.0、CMake 4.5.1、Graphviz 16.1.2、`-G "MinGW Makefiles" -DMC_WERROR=ON`。

| 项目 | 实际结果 | 说明 |
|---|---|---|
| 默认构建 `build/issue21-1c03cc4` | 配置/构建退出 0，零告警 | `MC_WERROR=ON` |
| `mc_tests` | **136/136**，0 失败 | 含词法、语法、语义、TAC、解释器、生成器、回滚等单测 |
| CTest（默认） | **10/10**，无跳过 | `cli_svg` 实际运行 Graphviz |
| CTest（教学工具） | **12/12**，无跳过 | 增 `learning_stages`、`learning_inputs` |
| `mc --selftest` | **7/7** | 独立自检 |
| 生成物重建 | 四份与仓库 `gen/` 逐字节一致 | `mc-gen specs/mini-c.lex specs/mini-c.y --out <临时目录>` |
| 规则实验 | **6/6** | `experiments/lexgen/run.ps1` |
| 页面回归（当前 develop 的 PR #48 基础页） | smoke **82/0** | 后续页面修复以 D 的 PR #50 为准 |

生成物 SHA-256 前 16 位（重建验证用）：`lexer.gen.cpp` `38D00E0593AB5834`；`parser.gen.cpp` `000C71D969DD4799`；`token_kinds.gen.h` `8D08B98E1B69213B`；`token_table.gen.cpp` `53E281BBF153265A`。

### 6.2 自动机状态数实测

| 阶段 | 状态数 | 接受态数 | DOT 边数（合并同目标字符集后） | 文件 |
|---|---:|---:|---:|---|
| Thompson NFA | 71 | 22 | 76 | `docs/img/lexgen-nfa.{dot,svg}` |
| 子集构造 DFA | 28 | 24 | 31 | `docs/img/lexgen-dfa.{dot,svg}` |
| Moore 最小化 DFA | 26 | 22 | 29 | `docs/img/lexgen-min.{dot,svg}` |

完整图可直接用 Graphviz 打开仓库内 SVG/DOT；`tests/unit/test_lexgen_automata.cpp` 独立重建三阶段结构，核对状态数、DOT 节点数、接受态双圈数量与关键标签。图由真实结构导出，不是重新拼的示意图。

### 6.3 规则变化实验（6/6）

| 用例 | 规则变化 | 实际观察 |
|---|---|---|
| `01-number-two-digits` | `NUMBER [0-9][0-9]` | `42` 正常；`123` 扫描为 `NUMBER 12`，余下 `3` 报 `E1001` |
| `02-ident-baseline` | 原 `IDENT` 规则 | `abc`、`abc1`、`_x`、`Abc` 均为 IDENT |
| `03-ident-narrow` | `IDENT [A-Za-z]+` | `abc1` → `IDENT abc` + `NUMBER 1`；`_x` → `E1001` + `IDENT x` |
| `04-longest-match-keywords` | 原规则边界 | `int` 为关键字而 `intx` 为 IDENT；`<`/`<=`、`=`/`==` 按最长匹配 |
| `05-order-eq-first` | `EQ`/`ASSIGN` 都匹配 `=`，`EQ` 在前 | `=` → `Eq` |
| `06-order-assign-first` | 同上但 `ASSIGN` 在前 | `=` → `Assign` |

这组实验分别验证了最长匹配、关键字前缀、声明顺序只在等长规则间生效，以及“规则变化后必须重新生成并实际扫描”的验收口径。

### 6.4 词法测试与 #23 验收

- `tests/unit/test_scanner.cpp`：位置、最长匹配、注释/空白 skip、关键字改判、非法字符、非 ASCII、数字溢出、EOF 重复、dump 输出、`intx` 前缀等。
- `tests/unit/test_golden_tokens.cpp`：遍历 `tests/golden/cases/*.mc`，与 `.expected.tokens` 逐行比对。
- `tests/unit/test_lexgen.cpp`：规则解析/生成确定性、CRLF、中文路径、诊断位置、生成物漂移检查。
- `tests/unit/test_token_table.cpp`：内建映射、自定义两种声明顺序编号、内建子集、重复/冲突/保留名/非法名/未知 skip 的 `E9001` 与行列、生成确定性与安全枚举名。
- `tests/integration/custom_tokens.cpp`：使用构建目录中真实生成的 token 表、扫描器表和小文法 LALR 表，验证 `PERCENT`/`times` 的编号、扫描、`format`、关键字表和小文法识别；直接运行输出 `custom token/keyword generation, scanning and small grammar accepted`。
- `tests/e2e/mc_gen.py`：真实 `mc-gen` 成功生成与失败保护；A 侧 PR #49 补充了 lex 正则错误、文法读取错误、分析表冲突、成功替换旧四份生成物四类场景，并用仅声明 IDENT 的 `good_y` 隔离正则错误（避免完整 mini-C 文法因缺 `NUMBER` 假通过）。
- `tests/unit/test_artifact_writer.cpp`：4 项故障注入，覆盖成功替换、中途替换失败完整回滚、回滚不完整保留 `.backup/`、目标非普通文件时不改其他旧文件。

### 6.5 A 侧 #21 回归记录

`docs/evidence/issue21-regression-baseline.md` 已在 PR #51 中更新为收口候选记录（快照 `1c03cc4`，PR #51 合并提交 `6e0cac0`）。该文件记录默认/教学工具两种构建、生成物再现、规则实验、#23 补验、页面 smoke 与 #19/#41/#20/#23/#21 的收口阻塞；最终冻结仍依赖 PR #50 合入后的重新冻结和 #20 联合验收。

## 7. 已知限制与边界

- 词法字母表为 256 字节，非 ASCII 不能作为标识符字符；非 ASCII 输入会报 `E1004`，ASCII 非法字符报 `E1001`。项目没有实现字符等价类压缩。
- 只支持 `//` 行注释；块注释未实现，`E1002` 保留但当前不可达。
- 数字溢出饱和到 `INT_MAX` 并报 `W1003`；词法错误产生 `Error` token 后继续扫描，不负责语法层恢复策略。
- 扫描器使用扁平 `stateCount × 256` 转移表，未做表压缩；最小化使用 Moore 划分而非 Hopcroft。
- 自定义 token 目前完成“声明、统一编号、生成、扫描和最小文法识别”；不代表新增一种运算已经接入正式 mini-C 的 AST/语义/TAC/解释执行，这需要各阶段语义同步。
- 生成物替换是“临时目录生成 + 备份 + 逐文件 rename + 失败回滚”，不是跨文件原子事务；回滚不完整时保留 `staging/.backup/` 并给出路径。
- A 的页面工作为本地原型与 PR #48 基础版本；D 的后续修复 PR #50 不在本文范围内。

## 8. A 模块答辩讲稿（约 3 分钟）

> 对应团队 10 分钟答辩中 A 的词法段落；可按现场时间压缩到 2 分钟（删去第 4 段实验细节，保留状态数、扫描器和自定义 token）。

### 0:00–0:25 开场：我负责什么

“我负责 A 线：把 `specs/mini-c.lex` 编译成词法分析器，并给出可验证的自动机图、规则实验和回归证据。核心结论是：规则进、分析器出；生成器和运行期分离，图和表复用同一套自动机构造算法，修改规则后需要重新生成并构建。”

### 0:25–1:10 数据流与三个算法

“生成期从 `.lex` 解析规则，同时构造 TokenTable 和正则 AST；RE 经 Thompson 构造 NFA，再做子集构造和 Moore 最小化。lexgen 写出 `gen/lexer.gen.cpp`、`gen/token_kinds.gen.h`、`gen/token_table.gen.cpp` 三份；同一 TokenTable 交给 parsegen，再由它依据 `.y` 生成第四份 `gen/parser.gen.cpp`。运行期 `TableScanner` 只读生成表。mini-C 的实际状态数是 **71 → 28 → 26**，最小化后的 26 个状态与生成表的 `kStateCount` 一致。”

### 1:10–1:50 最长匹配与规则实验

“扫描器边前进边记录最后一个接受态，失败时回退到接受点；skip 循环，IDENT 再查关键字表，所以 `int` 是关键字而 `intx` 是标识符。我们做了 6 个规则变化实验：改数字规则、缩窄 IDENT、测最长匹配和关键字，再分别让 EQ/ASSIGN 排在前面——结果证明声明顺序只在等长规则之间生效。”

### 1:50–2:30 自定义 token 与失败写出

“#23 把 token 映射做成共享表：内建 0–27 不变，自定义 token 从 28 起按 `.lex` 行列编号；`PERCENT=28`、`times=29`。lexgen 和 parsegen 用同一张表，运行时用生成的 token 表查名称与关键字。生成失败时先写临时目录，再备份、替换、回滚；回滚不完整会保留 `.backup`，不会删掉唯一旧副本。”

### 2:30–3:00 证据与收尾

“本地默认构建 136/136 单测、CTest 10/10、自检 7/7，开启教学工具 CTest 12/12；生成物重建逐字节一致，规则实验 6/6，`custom_tokens` 通过。A 侧边界和已知限制都记录在文档和回归记录里，下面由下一位继续。”

### 现场演示命令（按本机 build 目录替换路径）

```powershell
# 1) 重新生成四份源码（lexgen 3 份 + parsegen 1 份；目标目录必须存在）
.\build\mc-gen.exe specs\mini-c.lex specs\mini-c.y --out gen

# 2) 导出三阶段自动机 DOT，终端会输出 NFA=71 DFA=28 MIN=26
New-Item -ItemType Directory -Force build\graphs | Out-Null
.\build\mc.exe --dump-nfa --dump-dfa --dump-min --out build\graphs

# 3) 六条规则变化实验（输出 experiments: 6 passed）
powershell -NoProfile -ExecutionPolicy Bypass -File .\experiments\lexgen\run.ps1 -McGen build\mc-gen.exe

# 4) 自定义 token/关键字集成验证
.\build\custom-tokens.exe
```

## 9. 答辩问答（A 模块）

**Q1：为什么用生成器，不手写 if/else 词法？**  
因为课程的核心是自动机与生成器算法。我们的输入是 `specs/mini-c.lex`，生成物和扫描器表都由 RE→NFA→DFA→min 构造；修改规则后重新生成并实际扫描，避免手写分支与规则不一致。

**Q2：Thompson 构造的 NFA 为什么是 71 个状态？**  
这是 `specs/mini-c.lex` 22 条规则（含 2 条 skip）实际构造出的状态数，不是理论值；每条规则有自己的片段和接受态，再加一个全局起点。测试会独立重建并核对 71 个状态与 22 个接受态。

**Q3：子集构造怎么去重？接受规则为什么取最小编号？**  
每个 DFA 状态是一个 NFA 状态集合，用 `BitSet` 保存、`ε-closure` 扩展，`toHex()` 作为哈希键。一个 DFA 状态可能包含多个规则接受态，扫描器需要按声明顺序选先声明者，因此取最小规则号；关键字前缀实验验证了最长匹配。

**Q4：为什么选 Moore 最小化，不做 Hopcroft？**  
当前 mini-C DFA 只有 28 个状态，Moore 划分实现简单、确定、便于验证；我们把精力放在可解释的正确性上，不声称性能最优。实际结果是 28→26，且与生成表 `kStateCount=26` 一致。

**Q5：最长匹配如何回退？`intx` 为什么不是关键字？**  
扫描时记录最后一个接受态的 `pos/line/col/token kind`；无法继续时回退到该位置。`int` 匹配完后再与关键字表精确比较；`intx` 的完整词素不等于任何关键字，因此保持 IDENT。

**Q6：`E1001` 和 `E1004` 的区别？错误后为什么继续？**  
`E1001` 是 ASCII 非法字符，`E1004` 是非 ASCII 字符；扫描器产生一个 `Error` token 并跳过当前码点，继续扫描后面的内容，便于一次发现多个词法错误。

**Q7：#23 的编号规则为什么不按解析后的容器顺序？**  
因为用户按源文件书写规则；`%keyword` 和规则行可以交错，若按内部容器分组顺序编号，编号会依赖实现细节。`build_token_table` 将声明按行、列稳定排序后统一编号，内建 0–27 保留、自定义从 28 起，skip 不编号；两种先后顺序的单测与夹具验证了这一点。

**Q8：生成器失败为什么不会覆盖旧文件？**  
`mc-gen` 先在目标目录同级的临时目录完成全部生成，再用 `artifact_writer` 备份旧四份文件并逐文件替换；失败则回滚。要强调它不是跨文件原子事务：替换窗口内并发读者可能看到混合，我们靠失败回滚和 `.backup` 备份保证最终可恢复。

**Q9：为什么 custom token 还没有进入正式的 AST/TAC？**  
本次 #23 的范围是 token 声明与统一编号、生成、扫描和小文法识别；新增一个运算符还需要同步 AST、语义、TAC 与解释执行各阶段。我们在文档中明确这个边界，不把“小文法识别”夸大为完整语言扩展。

**Q10：你能讲清核心算法是自己实现的吗？**  
能。可以从 `src/lexgen/automata.cpp` 的 `build`、`epsilon_closure`、`subset_construct`、`minimize` 逐步讲清每一步的数据结构和终止条件；测试与自动机图也由同一套结构导出。

## 10. GenAI 使用说明（A 侧）

按课程 GenAI 规范和 `AGENTS.md` 如实记录 A 侧使用情况：GenAI 只作为辅助工具，核心算法、接口判断与最终验收结论由成员理解并负责。

### 10.1 工具与版本

| 阶段 | 工具 | 辅助范围与说明 |
|---|---|---|
| 开发期（#6/#12/#23/#41 等） | 本机 AI 编程助手（会话式工具） | A 侧仓库已有记录见 `docs/lexgen-automata.md` 第 5 节：“接口草案、实现、测试与文档由 AI 辅助完成”。仓库未保存开发期具体产品/模型版本，最终提交前可按本机实际会话记录补全。 |
| 答辩材料整理（本次） | DeepSeek Harness（`deepseek-v4-flash` 模型） | 辅助整理 A 模块文档、生成 HTML/DOCX 的本地脚本、图示排版与文字校对；内容依据仓库代码和本地实测核对。 |

本项目没有使用 flex、bison、ANTLR 等外部生成器来生成词法/语法分析器；词法分析器的核心算法在仓库内自写实现。

### 10.2 用途清单

**用于辅助的部分：**

- 开发期：A 侧接口草案、实现思路核对、边界/失败用例构造、测试与说明文档整理（`docs/lexgen-automata.md` 已记录 #12 的 AI 辅助范围）。
- 评审与沟通：A 侧 PR 说明、Issue 进度记录、评审意见整理，以及构建/测试命令的执行与结果汇总。
- 答辩材料：A 模块 Markdown/DOCX/HTML 排版、Graphviz 图示、讲稿与高频问答的整理和校对。

**明确未使用的部分：**

- 未将 AI 生成代码不经人工审查直接作为核心实现提交；未用 AI 代替实际构建、测试、生成物核对或数据采集。
- 未把未实现的功能（如块注释、字符等价类压缩、机器码生成、自定义 token 的完整 AST/TAC 语义）写进材料。
- 未用 AI 替代 A 对 Thompson 构造、子集构造、Moore 最小化、TokenTable 编号与失败回滚等核心算法的理解与答辩说明。

### 10.3 人工审查与验证方式

- A 对照 `src/lexgen/`、`src/front/scanner.cpp`、`src/common/token_table.*`、`src/common/artifact_writer.*` 等实际源码核对算法与接口描述；文档中的状态数、测试数量和实验结论均来自本地实际构建/运行及仓库已保存产物。
- 开发期通过单测、CTest、生成物漂移检查、生成器失败回滚测试与 PR 评审交叉核对；答辩材料中的 `71/28/26`、`136/136`、CTest `10/10`（教学工具 `12/12`）、`7/7`、规则实验 `6/6` 与实际运行记录一致。
- 本说明与 `docs/lexgen-automata.md` 的“工具辅助记录”及 `AGENTS.md` 的 GenAI 使用要求保持一致；如表述与代码/测试不一致，以仓库代码和实际运行结果为准。

### 10.4 声明

A（@YigariKalpas）确认：A 侧 GenAI 仅用于辅助解释、方案与测试评审、调试和文档整理；核心算法的理解、实现核对和答辩讲解由成员负责。本说明按实际使用情况如实填写，不代替课程要求的自主实现与现场讲解。

## 11. 附：A 相关证据索引

| 证据 | 位置 |
|---|---|
| 词法模块说明、表结构与测试列表 | `docs/lexgen.md` |
| 自动机图与状态数说明 | `docs/lexgen-automata.md`、`docs/img/lexgen-*` |
| 自定义 token 设计/实现/验收 | `docs/custom-token-design.md`、`docs/custom-tokens.md` |
| 6 个规则变化实验 | `experiments/lexgen/README.md`、`experiments/lexgen/cases/` |
| #21 回归与冻结记录 | `docs/evidence/issue21-regression-baseline.md` |
| 词法/生成器源码 | `src/lexgen/`、`src/front/scanner.cpp`、`src/common/token_table.h` |
| 关键测试 | `tests/unit/test_lexgen.cpp`、`test_lexgen_automata.cpp`、`test_scanner.cpp`、`test_golden_tokens.cpp`、`test_token_table.cpp`、`tests/integration/custom_tokens.cpp`、`tests/e2e/mc_gen.py` |
| 实际 Graphviz 三图 | `docs/img/lexgen-nfa.svg`、`lexgen-dfa.svg`、`lexgen-min.svg` |
