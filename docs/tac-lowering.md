# TAC 翻译与控制流回填实现说明（C 线 / Issue #8、#16）

本文档记录 `AST → TAC` 翻译（`src/ir/tac.cpp`）的操作数约定、求值顺序、控制流回填与布尔短路策略，供 B（AST 产出）与 D（TAC 解释器 #9/#17、CLI #18）联调核对。

## 1. 入口与错误契约

- 入口：`mc::TacProgram mc::lower(const mc::AstNode& root, mc::DiagnosticSink& diags)`
- 文本输出：`mc::format(const mc::TacProgram&)`，复用 `mc::format(const mc::Quad&)`，逐行以 `\n` 结尾。
- 错误契约：不抛异常；遇到任何非法 AST 结构或命名空间冲突时向 `diags` 写入 `Error` 级诊断（`E2003` / `E2004`）并返回空 `TacProgram{}`。

## 2. 语句与表达式翻译规则

| AST 节点 | 约定与生成的四元式 |
| --- | --- |
| `Program` / `Block` | 顺序遍历 `kids` 中的各条语句 |
| `VarDecl`（无初值，`kids` 固定 1 项且 `kids[0] == nullptr`） | 不生成四元式（由解释器在读取未赋值变量时按运行时错误处理） |
| `VarDecl`（带初值，`kids` 固定 1 项且 `kids[0]` 非空） | 先计算初值表达式得到 `v`，生成 `x = v`（`Quad{"=", v, "", x}`） |
| `Assign`（`kids[0]` 为 `Ident`，`kids[1]` 为表达式） | 先计算右值得到 `v`，生成 `x = v`（`Quad{"=", v, "", x}`） |
| `Read`（`kids[0]` 为 `Ident`） | 生成 `read x`（`Quad{"read", "", "", x}`） |
| `Write`（`kids[0]` 为表达式） | 先计算表达式得到 `v`，生成 `write v`（`Quad{"write", v, "", ""}`） |
| `If`（固定 3 项：条件、then、可选 else） | 简单条件发 `ifFalse cond goto L_else/L_end`；逻辑条件走 `trueList`/`falseList` 回填；有 `else` 时在 then 末尾补 `goto L_end` |
| `While`（固定 2 项：条件、循环体） | 顶部发 `L_start:`，条件假出口回填到 `L_end:`，循环体末尾发 `goto L_start` |
| `IntLit` / `Ident` | 直接作为操作数使用，不额外生成复制四元式 |
| `Unary`（`name == "-"`） | 计算操作数 `v`，分配新临时量 `tN`，生成 `tN = -v`（`Quad{"neg", v, "", tN}`） |
| `Binary`（`+ - * / < > <= >= == !=`） | 按左子树先、右子树后的顺序求值得到 `a`、`b`，分配新临时量 `tN`，生成 `tN = a op b`（关系运算结果为 `0`/`1`） |
| `Binary`（`&&` / `||`） | 无论在条件上下文还是值上下文，均使用 `trueList`/`falseList` 短路回填；值上下文物化为 `tN = 1` / `tN = 0`，**不发射** `&&`/`||` 四元式，确保跳过右侧除零 |

## 3. 临时量与标号命名空间约定

- 临时量按 `t1`、`t2`、`t3`… 递增分配；标号按 `L1`、`L2`、`L3`… 递增分配。
- `t<数字>` 与 `L<数字>` 属于 TAC 保留命名空间（`quad.h`），不允许作为用户变量名；普通前缀如 `t`、`temp`、`t_1` 不受影响。
- 所有 `goto`（`a1`）与 `if`/`ifFalse`（`res`）的目标均由 `backpatch` 回填为已发射的 `label` 标号，不存在空目标或悬空标号。

## 4. 联调样例

### 顺序样例（#8 / #9）
`int x; read(x); write(x * 2 + 1);`（输入 `3` 期望输出 `7`）：
```text
read x
t1 = x * 2
t2 = t1 + 1
write t2
```

### 短路跳过右侧除零样例（#16 / #17）
`if (x != 0 && 10 / x > 1) { write(1); } else { write(0); }`（输入 `x = 0` 跳过 `10 / x` 输出 `0`）：
```text
t1 = x != 0
if t1 goto L1
goto L3
L1:
t2 = 10 / x
t3 = t2 > 1
if t3 goto L2
goto L3
L2:
write 1
goto L4
L3:
write 0
L4:
```
