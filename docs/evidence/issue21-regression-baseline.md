# A 线回归基线（#21 早期记录）

> 状态：开发期间的**早期基线**，不是 #21 最终验收记录。#21 的完成依赖 #20 联合验收；本文件先记录当前 `develop` 上已经可复验的结果、用例清单和缺口，核心功能全部合入后再补齐端到端、CLI/页面与冻结版本记录。

## 1. 快照与环境

- 快照提交：`develop a5221c1`（PR #36 合入后；`git log --oneline -1`）。
- 本记录不包含仍在评审的 A 线 PR：#6（`test/lexgen-golden`，黄金 token/规则实验）与 #12（`feat/lexgen-automata-graphs`，自动机图）待合并后再纳入最终基线。
- 环境：Windows，g++ 16.2.0（MSYS2 ucrt64），CMake 4.5.1，生成器 MinGW Makefiles，CMake 选项 `-DMC_WERROR=ON`。

## 2. 实际执行的命令与结果（2026-12-15）

```powershell
cmake -G "MinGW Makefiles" -S . -B build -DMC_WERROR=ON   # exit 0
cmake --build build -j 4                                   # exit 0，零告警
.\build\mc_tests.exe                                      # 84 个用例，0 失败
ctest --test-dir build --output-on-failure                 # 1/1 通过（unit）
.\build\mc.exe --selftest                                 # 7 项检查，0 失败
```

## 3. 用例清单（当前 develop）

| 文件 | 用例数 | 代表覆盖 |
|---|---:|---|
| `tests/unit/test_bitset.cpp` | 7 | 位集增删查、并交、越界、十六进制稳定 |
| `tests/unit/test_diagnostic.cpp` | 5 | 诊断计数/格式化/上限/清空 |
| `tests/unit/test_token.cpp` | 4 | Token 文本格式、词素保留、关键字查询 |
| `tests/unit/test_ast.cpp` + `test_ast_arena.cpp` | 4 + 2 | AST 子节点形状与 arena 生命周期 |
| `tests/unit/test_scanner.cpp` | 10 | 基本 token/位置、最长匹配、skip/注释、关键字改判、非法字符/非 ASCII、数字溢出、Eof 重复、dump 去重 |
| `tests/unit/test_lexgen.cpp` | 5 | 生成物一致性、坏规格、CRLF/混合换行、UTF-8 中文路径 |
| `tests/unit/test_grammar.cpp` | 13 | mini-c.y 26 终结符/17 非终结符/41 产生式、epsilon、前向引用、错误 E9001 位置、CRLF/BOM、中文路径 |
| `tests/unit/test_sema.cpp` | 6 | 合法程序、重定义/未声明/read 非标识符、`E2001`–`E2003`、警告不阻断 TAC、常量溢出 |
| `tests/unit/test_quad_format.cpp` | 3 | 四元式/程序文本格式 |
| `tests/unit/test_tac_lower.cpp` | 10 | 顺序语句、表达式、if/else、while、短路逻辑、非法 AST、临时量命名空间 |
| `tests/unit/test_interp.cpp` | 10 | 手写与 AST 联调、read/write、除法向零截断、int 边界、运行时错误、多次调用隔离、输出失败 |
| `tests/unit/test_dot.cpp` | 3 | DOT 语法、中文字体/转义、空标签省略 |
| `tests/unit/test_skeleton.cpp` | 2 | 骨架自检 |
| **合计** | **84** | `mc_tests.exe` 实测 0 失败 |

另有 `tools/ci.ps1` 等本地脚本；本记录只列出本次实际执行过的命令与结果。

## 4. 当前已覆盖的边界、错误与联调点

- 词法：`<=`/`<`、`==`/`=`、`intx` 等最长匹配与关键字前缀；注释/空白 skip；`E1001`/`E1004`/`W1003`；生成物与仓库表逐字节一致；中文路径。
- 文法：`specs/mini-c.y` 实际读入；裸空候选式、`/* empty */`、多行标记、tab/BOM/CR-only 定位、`E9001`；未闭合块注释文案。
- 语义/TAC：`E2001`–`E2003` 诊断与继续检查；`x = x * 2 + 1; write(x);` 经 `lower` + `interpret` 输入 3 输出 7；短路求值不计算右操作数（含除零分支）；控制流 TAC 与回填。
- 解释执行：整数加减乘除/负号/边界；`read` 非法输入、除法/溢出/非法四元式等运行时错误返回非零并定位；每次调用状态隔离。

## 5. 尚未覆盖 / 未合入（阻止最终验收）

| 能力 | 当前状态 | 后续任务 |
|---|---|---|
| LALR/FIRST/项集分析表 | 未实现（parsegen 仍为占位） | #13（B，进行中） |
| 表驱动解析与 AST 构造 | 未实现 | #14（B） |
| 跳转/条件 TAC 解释执行 | 未合入（仅顺序解释已合入） | #17（D） |
| CLI 串联与 AST SVG | `mc` 仍只有 `--version/--selftest/--help` | #18（D） |
| 本地演示页与生成器详情 | 未开始 | #19（D，依赖 #12/#18） |
| 黄金 token 与规则变化实验 | PR #35 待评审合并 | #6（A，待评审） |
| 自动机图与状态数 | PR #37 待评审合并 | #12（A，待评审） |
| 全模块联合验收 | 未开始 | #20（D） |
| 最终冻结/完整回归记录 | 未开始 | #21（本任务） |

## 6. 下一步（#21 最终验收前必须补齐）

1. 等 #6、#12 评审合并后，把黄金 token、规则实验脚本、自动机状态数/图纳入基线。
2. 等 B 的 #13/#14 与 D 的 #17/#18/#19 合入后，补 parser 解析、AST、CLI、页面与错误端到端用例，并实际运行 `specs/mini-c.lex/.y` → 生成物 → demo 程序。
3. 在冻结提交上重新执行完整构建、CTest、自检、生成物再现性检查和 CI，记录实际命令与结果；重大问题关联修复 Issue。
4. 本文件届时升级为 #21 完成记录，早于冻结的结果不冒充最终验收。
