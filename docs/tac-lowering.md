# TAC 顺序语句翻译实现说明（C 线 / Issue #8）

本文档记录第一阶段顺序语句 `AST → TAC` 翻译（`src/ir/tac.cpp`）的操作数约定、求值顺序与错误处理契约，供 B（AST 产出）与 D（TAC 解释器）联调核对。

## 1. 入口与错误契约

- 入口：`mc::TacProgram mc::lower(const mc::AstNode& root, mc::DiagnosticSink& diags)`
- 文本输出：`mc::format(const mc::TacProgram&)`，复用 `mc::format(const mc::Quad&)`，逐行以 `\n` 结尾。
- 错误契约：不抛异常；遇到任何错误时向 `diags` 写入 `Error` 级诊断并返回空 `TacProgram{}`。

## 2. 第一阶段支持范围

| AST 节点 | 约定与生成的四元式 |
| --- | --- |
| `Program` / `Block` | 顺序遍历 `kids` 中的各条语句 |
| `VarDecl`（无初值，`kids` 固定 1 项且 `kids[0] == nullptr`） | 不生成四元式（由解释器在读取未赋值变量时按运行时错误处理） |
| `VarDecl`（带初值，`kids` 固定 1 项且 `kids[0]` 非空） | 先计算初值表达式得到 `v`，生成 `x = v`（`Quad{"=", v, "", x}`） |
| `Assign`（`kids[0]` 为 `Ident`，`kids[1]` 为表达式） | 先计算右值得到 `v`，生成 `x = v`（`Quad{"=", v, "", x}`） |
| `Read`（`kids[0]` 为 `Ident`） | 生成 `read x`（`Quad{"read", "", "", x}`） |
| `Write`（`kids[0]` 为表达式） | 先计算表达式得到 `v`，生成 `write v`（`Quad{"write", v, "", ""}`） |
| `IntLit` / `Ident` | 直接作为操作数使用，不额外生成复制四元式 |
| `Unary`（`name == "-"`） | 计算操作数 `v`，分配新临时量 `tN`，生成 `tN = -v`（`Quad{"neg", v, "", tN}`） |
| `Binary`（`+` `-` `*` `/`） | 按左子树先、右子树后的顺序求值得到 `a`、`b`，分配新临时量 `tN`，生成 `tN = a op b` |

## 3. 临时量与命名空间约定

- 临时量按 `t1`、`t2`、`t3`… 递增分配。
- `t<数字>` 与 `L<数字>` 属于 TAC 保留命名空间（`quad.h`），不允许作为用户变量名；普通前缀如 `t`、`temp`、`t_1` 不受影响。

## 4. 核心联调样例

对应源码：
```c
int x;
read(x);
write(x * 2 + 1);
```

生成的 TAC：
```text
read x
t1 = x * 2
t2 = t1 + 1
write t2
```
解释器输入 `3` 时应输出 `7`。

## 5. 暂未支持范围（后续任务）

- 符号表与重复定义 / 未声明检查：Issue #15（`src/front/sema.cpp`）。
- `If`、`While`、关系运算（`< > <= >= == !=`）与逻辑短路（`&&` `||`）回填：Issue #16。当前阶段遇到这些节点或运算符会报 `E2004` 并返回空程序。
