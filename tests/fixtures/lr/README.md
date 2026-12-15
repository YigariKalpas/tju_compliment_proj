# #13 手算与回归用例

这些 .y 文件使用现有文法读取器的格式。下表列出独立实验的参考结果，供正式实现逐步核对。状态编号可以不同，检查时从初态沿符号转移。产生式按文件顺序从 0 编号，增广项单独处理，$ 表示输入结束。

## 从 nullable.y 开始

| 编号 | 产生式 |
| --- | --- |
| 0 | S → A b |
| 1 | A → a |
| 2 | A → ε |

1. 先算可空与 FIRST。A 可以消失，也可以以 a 开头。S 第一位可能是 a，也可能跳过 A 看到 b。由于 b 不能消失，S 不能推出空串。
2. 增广后从 [S′ → · S, $] 开始。点后是 S，所以补 [S → · A b, $]。点后又是 A，且 A 后面紧跟 b，所以补 [A → · a, b] 和 [A → ·, b]。这四项组成初态的闭包。
3. 读入 a 后，点移到 a 后面，得到 [A → a ·, b]。此时只有看到 b 才能归约。初态直接遇到 b 也能归约，使用的是空产生式，输入 b 留给下一步。
4. 将得到的状态依次展开。s 表示移进，r 表示按编号归约，空格表示没有动作。

| 状态 | a | b | $ | GOTO(S) | GOTO(A) |
| --- | --- | --- | --- | --- | --- |
| I0 | s1 | r2 | | 2 | 3 |
| I1 | | r1 | | | |
| I2 | | | acc | | |
| I3 | | s4 | | | |
| I4 | | | r0 | | |

以输入 **b** 为例，状态栈从 [0] 开始。按 r2 归约时弹出 0 个状态，查 GOTO(0,A) 得 [0,3]。移进 b 得 [0,3,4]。此时看到 $，按 r0 弹出两个状态，再查 GOTO(0,S) 得 [0,2]，接受。输入 **a b** 先移进 a，再按 r1 归约。空输入和单独的 **a** 均应报错。

## 一次只改变一个关注点

| 文法 | LR(1) → LALR 状态数 | 核对点 |
| --- | --- | --- |
| [nullable.y](nullable.y) | 5 → 5 | 初态看 b 才能归约 A → ε，不能在 $ 上归约 |
| [suffix.y](suffix.y) | 6 → 6 | 将 b 换成可空的 B，初态的 A → ε 可以在 b 和 $ 上归约，空串也能接受 |
| [merge.y](merge.y) | 10 → 7 | C → d · 的展望符合并为 c、d、$，接受 d d 和 d c d，拒绝单个 d |
| [cycle.y](cycle.y) | 5 → 5 | S、A、B 均可空，FIRST 均含 x。循环依赖应收敛，建表时在 $ 上报告一次归约/归约冲突 |
| [shift-conflict.y](shift-conflict.y) | 5 → 5 | PLUS 上移进/归约冲突，拒绝建表 |
| [reduce-conflict.y](reduce-conflict.y) | 14 → 13 | 原 LR(1) 可区分上下文，同心集合并后 d、e 两列各出现一次归约/归约冲突，拒绝建表 |
| [mini-c.y](../../../specs/mini-c.y) | 283 → 84 | 仅悬空 else 允许移进。嵌套 if 的一个 else 应先形成内层长式，再形成外层短式 |

## 实现时分四步核对

- 对每个符号记录终结符集合与可空标志。逐轮扫描产生式，两者都不再变化才停止。ε 不占用终结符编号。
- 每个 LR(1) 项记录产生式号、点的位置、展望符。求闭包时，对于 [X → α · A β, t]，新项的展望符来自 FIRST(β t)。先看 β，只有它能消失才保留 t。
- 对每个点后符号分别右移并求闭包。先按完整 LR(1) 项集合去重。所有状态构造完再按去掉展望符的项集合分组，合并展望符并重定向转移。
- 终结符转移写 ACTION，非终结符转移写 GOTO。完成项仅在其展望符上归约，增广完成项在 $ 上接受。记录冲突格中的全部候选动作，避免静默覆盖。

## FIRST 的边界情况

用 `initial_first(g)` 初始化，表中每个终结符只含自身，包括增广后的 $。每个非终结符最初都是空集，且不可空。`first[p.lhs].include(candidate)` 用于并入**整个候选式**的结果。只增加可空性也会返回 true。不要把单个右部符号的可空性直接并到左部，否则 A 可空时会误判 S → A b 也可空。

| 输入 | 期望 | 常见失误 |
| --- | --- | --- |
| [prefix.y](prefix.y) | S → A B C d 的 FIRST 为 a、b、c | 只看首符号会漏 b、c，越过不可空的 C 又会多出 d |
| [only-empty.y](only-empty.y) | S、A、B 都只能推出 ε | 只比较终结符集合大小会提前停止 |
| [no-base.y](no-base.y) | A、B 的 FIRST 为空集，均不可空，S 只有 x | 循环本身不能推出 ε |

## 分阶段检查

项目中的 [lr.h](../../../src/parsegen/lr.h) 提供增广文法、FIRST 集、LR 项和调试输出的表示。调用 `augment(input)` 取得独立副本后，用 `result.grammar` 查符号与产生式，初始项写成 `{result.startRule, 0, result.eof}`。这里的 EOF 是增广文法的符号编号，不能把扫描器的 TokenKind 数值直接当下标。判断终结符要用 `symbol.terminal`，因为新增的 $ 排在原有非终结符之后。

[check.py](check.py) 用 Python 3 标准库核对调试输出。它接受待测程序路径，独立于正式 mc-gen 命令。可按下面的顺序逐步接入，在仓库根目录运行，将路径替换为自己的调试程序。

```powershell
$exe = "./build/lr-debug.exe"  # 替换为实际调试程序路径
python -X utf8 tests/fixtures/lr/check.py $exe --stage first
python -X utf8 tests/fixtures/lr/check.py $exe --stage lr1
python -X utf8 tests/fixtures/lr/check.py $exe --stage lalr
python -X utf8 tests/fixtures/lr/check.py $exe --stage table
```

省略 `--stage` 可顺序检查四个阶段。仓库正式目标名为 `lr-debug`，Windows 上可用 `$exe = "./build/Release/lr-debug.exe"`。脚本调用 `调试程序 文法路径 模式`，在标准输出读取 UTF-8 文本。每个阶段都输出原文法非终结符的 FIRST 行。状态编号从 I0 开始，其余按转移目标核对。

| 阶段 | 模式 | 用 nullable.y 举例 |
| --- | --- | --- |
| FIRST | `--first` | 调用 format_first，得到 `FIRST A a ε`。空集合中没有 ε |
| LR(1) | `--lr1` | 输出 `LR1 5`，每个状态先输出一行 `I0` 这样的编号，再逐行输出 format_item 结果和 `EDGE A 3` 这样的转移 |
| 合并 | `--lalr` | 摘要换成 `LR1 5 LALR 5`，输出合并后的项和转移 |
| 分析表 | `verbose` | 保留合并后的摘要和项，转移改为 `ACTION b r2`、`GOTO A 3` 等表项，末尾输出 `conflicts 0` |

冲突单独占一行，如 `conflict I4 PLUS r0 s3 -> reject`。可消解的悬空 else 用 `-> shift`，同时输出实际移进动作。表阶段遇到不可消解冲突时返回 2，正常返回 0。前三阶段不建表，即使是冲突文法也能检查项集。

## 验证范围

CTest 的 unit 测试覆盖增广、FIRST、项集、冲突、生成物一致性及编译后的分析表走表。CMake 找到 Python 3 时还会注册 lr_stages，直接调用仓库的 lr-debug。FIRST 阶段检查 10 份文法，包括 mini-C 全部 17 个非终结符。其余阶段各检查 7 份文法，核对典型转移、冲突和状态数。它不会逐格验证 mini-C 的整张表。

2026-12-14 的独立实验中，29 组 token 输入通过走表检查。另用项目扫描器对 5 份源码各测试两次，第一次使用原文法，第二次只把 WriteStmt 中的 Expr 换为 IDENT。两次状态数相同，但 `write(1 + x);` 和含 `write(0 - sum);` 的 demo.mc 只有原文法接受，`write(x);` 两次都接受。由此可见验收时还需要检查语言行为。实验未修改仓库规格。

独立实验仍在仓库外。#14 驱动接入后还需重新验证。生成式工具辅助准备了教学程序、增广与调试代码、测试和说明，课程材料需如实记录用途。
