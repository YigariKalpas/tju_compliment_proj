# 从 FIRST 到 LALR 分析表

生成器的输入是文法文件。它回答的问题是，当分析器处在某个状态，又看见下一个单词时，应该做什么？把所有答案列在一起就是分析表。真正解析源码时，才需要把扫描器给出的 token 逐个拿来查表。

## 先运行一个只有三条产生式的例子

下面使用 Windows 的 Visual Studio 多配置构建。已有构建目录时可替换路径。单配置构建使用相应目录下的程序。

```powershell
cmake -S . -B build/lr-verify -G "Visual Studio 17 2022" -A x64 -DMC_WERROR=ON
cmake --build build/lr-verify --config Release --parallel 4
$bin = "./build/lr-verify/Release"
& "$bin/lr-debug.exe" tests/fixtures/lr/nullable.y verbose
& "$bin/lr-debug.exe" specs/mini-c.y --summary
ctest --test-dir build/lr-verify -C Release --output-on-failure
```

[nullable.y](../tests/fixtures/lr/nullable.y) 有三条产生式，编号 0、1、2。ε 表示空串，$ 表示输入结束。

```text
0   S → A b
1   A → a
2   A → ε
```

它只接受两个串，分别是 `a b` 和 `b`。讲解时先问为什么第一个单词可以直接是 b，最后用查表过程验证这个结论。

## 第一步，算每个符号可能从什么开始

在 [lr.cpp](../src/parsegen/lr.cpp) 中，`FirstSet.tokens` 保存可能开头的终结符，`nullable` 记录能不能推出空串。这两件事要分开。比如 A → A 没有出口，既找不到开头，也推不出空串。A → ε 则能推出空串。

`first_suffix` 从左往右检查右部。看 S → A b，A 可以产生 a，先收下 a。由于 A 可以消失，还要继续看 b。b 是终结符，不能消失，到这里就停。最终 S 的集合含 a 和 b，S 本身不可空。

`compute_first` 的循环每轮按文件顺序检查全部产生式。下表省略了增广符号。

| 扫描进度 | FIRST(A) | FIRST(S) | 为什么 |
| --- | --- | --- | --- |
| 初始化 | ∅ | ∅ | 只有终结符知道自己的开头 |
| 第 1 轮结束 | {a, ε} | ∅ | 先看 S 时还不知道 A 的性质，之后才处理 A 的两个候选式 |
| 第 2 轮结束 | {a, ε} | {a, b} | 已知道 A 可以消失，能看见后面的 b |
| 第 3 轮结束 | {a, ε} | {a, b} | 没有新信息，停止 |

集合只会增加，文法中的终结符数量有限，可空标志也最多从假变真一次，所以循环会停。即使某一轮只发现了 ε，也必须再查一轮，否则会漏掉依赖这个符号的产生式。

## 第二步，点表示进度，逗号右边表示展望符

生成器追加 S′ → S，让接受条件只有一个。原来的产生式编号保持不变。初态从 `[S′ → · S, $]` 开始。点后是 S，就把 S 的候选式加进来。新项目的点后又是 A，于是继续展开。这一步叫闭包。

```text
[S′ → · S, $]
[S  → · A b, $]
[A  → · a, b]
[A  → ·, b]
```

为什么最后两行的展望符是 b？因为完成 A 之后必须紧跟 b。换成一般情况 `[X → α · A β, t]`，A 后面可能出现的终结符来自 FIRST(β t)。如果 β 能消失，原来的 t 才有机会紧跟 A。这就是闭包也调用 `first_suffix` 的原因。

## 第三步，移动点并合并状态

[automaton.cpp](../src/parsegen/automaton.cpp) 先按点后的符号分组。把这一组的点右移一位，再求闭包，就知道沿该符号会到哪个状态。例如从 I0 读到 a，得到 `[A → a ·, b]`。点已到末尾，这时看到 b 就能按第 1 条产生式归约。

构造 LR(1) 时，产生式号、点的位置和展望符共同决定项目。构造 LALR 时，先忽略展望符比较整个项集，把同心的状态合并，再保留每个项目原有的全部展望符，并按新编号连接状态。

用 [merge.y](../tests/fixtures/lr/merge.y) 比较 `--lr1` 和 `--lalr`。S → C C 中，第一个 C 后面是另一个 C，第二个 C 后面是 $。两个 C → d · 的状态合并后，展望符就有 c、d、$ 三种。该例由 10 个状态变成 7 个。合并可能引入冲突，因此还需要检查每个表格单元的候选动作。

## 第四步，查表走完输入 b

[table.cpp](../src/parsegen/table.cpp) 将终结符转移写入 ACTION，将非终结符转移写入 GOTO。点已到末尾的项目只在自己的展望符列归约。缺少动作表示语法错误。

| 当前状态栈 | 剩余输入 | 查表结果 | 操作 |
| --- | --- | --- | --- |
| 0 | b $ | r2 | A → ε，弹出 0 个状态，查 GOTO(0,A) 得 3。此时 b 还没用掉 |
| 0 3 | b $ | s4 | 移进 b，压入 4，读取下一个 token |
| 0 3 4 | $ | r0 | S → A b，弹出 2 个状态，查 GOTO(0,S) 得 2 |
| 0 2 | $ | acc | 接受 |

移进消耗一个输入，归约把已经识别的右部换成左部，不消耗新输入。完整表和其他反例见[手算用例](../tests/fixtures/lr/README.md)。

## 第五步，解释 mini-C 的唯一冲突

当前 [mini-c.y](../specs/mini-c.y) 有 41 条原始产生式。摘要是 283 个 LR(1) 状态、84 个 LALR 状态，冲突记录为 `conflict I78 else s82 r14 -> shift`。状态编号取决于遍历顺序。

看 `if (a) if (b) {} else {}`。读完第一个空块后，可以先把内层归约成短 if，也可以移进 else，继续形成内层的长 if。项目选择移进，让 else 匹配最近的 if。测试验证了先按 15 号长式，再按 14 号短式归约。其他冲突会阻止生成，调试时可用 `tests/fixtures/lr/reduce-conflict.y` 查看两个归约争用同一列的情况。

## 生成物和下游接口

```powershell
& "$bin/mc-gen.exe" specs/mini-c.lex specs/mini-c.y --out gen
cmake --build build/lr-verify --config Release --parallel 4
ctest --test-dir build/lr-verify -C Release --output-on-failure
```

输出目录须已存在。实验文法请另外指定目录，以免改写项目生成物。`mc-gen` 在目标目录同级的临时目录中依次生成词法表、共享 Token 枚举/查询和语法表，全部校验成功后才备份并逐文件替换四份生成物。规则、文法或冲突错误不会覆盖已有文件；替换失败时回滚，回滚不完整时保留 `.backup` 并在 E9001 中给出路径。逐文件替换不保证并发读者跨文件看到同一版本，生成期间应避免同时构建。成功退出 0，可诊断生成失败退出 1，用法错误退出 2，未预期异常退出 3。实现与恢复方法见 [自定义 Token 的生成与失败保护](custom-tokens.md)，失败场景回归见 [mc_gen.py](../tests/e2e/mc_gen.py)。

[parser.gen.cpp](../gen/parser.gen.cpp) 提供 `mc::front::parser_tables()`。从 `rows[0]` 开始，用文法中的终结符名查 `action`，用归约产生式左部查 `goTo`，用 `rules[id].rhs.size()` 确定弹栈数。请用 `find` 判断是否缺列。扫描器的数字枚举与文法编号无对应关系，文件结束查 $。

[建表单元测试](../tests/unit/test_parsegen.cpp) 通过真实扫描器和只维护状态栈的驱动验证 demo.mc。#14 的 [正式解析器](../src/front/parser.cpp) 已在归约时构造 AST 并处理源码语法诊断，测试见 [test_parser.cpp](../tests/unit/test_parser.cpp)，接口与树形见 [解析器说明](parser.md)。

完整的模块关系、手算过程、AST 契约和答辩阅读顺序见 [B 模块讲解与答辩指南](B模块讲解与答辩指南.md)。[可选教学工具](../tools/learning/README.md)提供 FIRST 逐轮变化、独立项集构造与文法变化实验。
