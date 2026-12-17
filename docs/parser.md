# 表驱动解析与 AST（#14）

状态为已实现、待评审。入口是 mc::parse(source, diags, arena)，成功返回 {root, true}，失败返回 {nullptr, false}。驱动读取 #13 生成并编译进程序的 parser_tables() 和真实 Scanner 输出，AST 文本使用 mc::dump(*root)。

## 移进与归约

保留状态栈和语义栈。状态栈初始为 [0]，语义栈为空。语义值保存 Token、AST 节点或待收拢的语句序列。

1. 用 grammar_name(lookahead.kind) 查当前状态的 ACTION。
2. Shift 压入 Token 与目标状态，推进输入。
3. Reduce 按右部长度弹出两个栈，根据产生式构造 AST。用剩余状态和产生式左部查 GOTO，再压入结果。
4. Accept 只在 EOF 且存在唯一 Program 根节点时成功。
5. 缺少 ACTION 就报告首个语法错误并停止。

空产生式弹出零项。语句序列用 deque，右递归归约时在头部加入前一条语句，最后按源码顺序挂到 Program/Block。驱动使用循环，不递归调用自身，也不反复复制整条语句列表。

语义动作根据产生式左部和完整右部匹配，覆盖 specs/mini-c.y 的 41 条产生式。仅调整产生式顺序不会改变绑定；新增语义结构需要同步动作，不支持的产生式报 E9001。独立小文法的建表能力仍由 #13 验证。

## AST 契约

| 节点 | kids | 位置 |
| --- | --- | --- |
| Program | 直接挂语句 | 首条语句，空程序用 EOF |
| Block | 直接挂块内语句 | 左花括号 |
| VarDecl | 固定一项，缺初值为 nullptr | int 关键字 |
| Assign | 左值 Ident、右表达式 | 左值 |
| If | 条件、then、else，缺 else 为 nullptr | if |
| While | 条件、循环体 | while |
| Read / Write | Ident / 表达式 | read / write |
| Binary / Unary | 操作数 | 运算符 |
| Ident / IntLit | 无 | 对应 Token |

节点由调用方的 AstArena 管理。parse 不清空 arena，失败时可能已分配中间节点，调用方只在 result.ok 时使用根节点。

StatementList、Expr 等辅助节点不进入 AST。括号返回原表达式节点，保留其位置。-5 为 Unary - 下挂 IntLit 5。数字节点保存原始十进制词素，含前导零，不用可能已饱和的 Token.ival 替换原文。

优先级、左结合与悬空 else 来自生成表。例如 1+2*3 的根为 +，右子为 *；8-3-1 左结合；else 绑定最近的未配对 if。

Binary/Unary 的 name 使用 to_string(token.kind) 的规范运算符，Token.lexeme 仅保留源码拼写。改变词法规则后，同一个 TokenKind 的 AST/TAC 语义保持一致。Ident、IntLit、VarDecl 的名称仍使用原始词素。

## 诊断

先扫描至 EOF。出现 Error token、已记录错误或诊断收集溢出时失败，非法词素不会进入 AST。词法警告在诊断未溢出时允许继续。此流程优先报告词法错误。

- E3001 表示非 EOF 的语法不匹配，包含当前表行允许的符号、实际词素及位置。
- E3002 表示意外 EOF，位置取扫描器的 EOF 行列。
- E9001 表示编译进程序的表与 AST 动作不一致、无效状态/归约号/GOTO。
- 栈边界检查与和 Token 数、规则数、状态数相关的步骤上限防止异常表无限归约。
- 语法错误首错停止，不恢复或返回部分 AST。

行列沿用 Scanner 的 1 基约定，tab 一列，CRLF 一次换行。重定义、未声明变量等由后续语义检查处理。

## 下游调用

```cpp
mc::DiagnosticSink diags;
mc::AstArena arena;
auto result = mc::parse("int x; read(x); x=x*2+1; write(x);", diags, arena);
if (!result.ok) return;
auto astText = mc::dump(*result.root);
mc::check(*result.root, diags);
if (diags.hasErrors()) return;
auto tac = mc::lower(*result.root, diags);
if (diags.hasErrors()) return;
// D 的入口显示 astText、绘图和执行 TAC。
```

公共映射见 [Token 名称说明](parser-token-mapping.md)。Token、AST、TAC 结构及旧调用签名兼容。#18 负责 CLI 与 Graphviz 接入，#17 负责控制流 TAC 的实际解释执行。

## 验证范围

test_parser.cpp 覆盖空程序、语句顺序、可选槽位、AST 文本、全部关系运算、优先级、左结合、括号、最近 else、CRLF/tab、词法与语法错误、零容量诊断、数字原文、重复调用及长语句序列。

真实源码 int x; read(x); x=x*2+1; write(x); 经 parse → check → lower → interpret，输入 3 输出 7。samples/demo.mc 已接通解析、语义与控制流 TAC。demo 的循环执行待 #17 联调。实际命令与完整回归结果随 PR 记录。

规则变化回归由 CTest 的 parser_rule_eq、parser_rule_swap 自动执行。构建时用实际 mc-gen 重新生成两套独立词法表，各自链接真实 Scanner、解析器、语义检查和 TAC。实验 05 的 write(1=1); 必须得到 Binary == 及 t1 = 1 == 1、write t1；交换 PLUS/MINUS 后 write(7-2); 必须得到 Binary + 并实际执行输出 9，write(+2); 必须得到 Unary - 并输出 -2。测试同时检查原始 lexeme 和规范 format，正式 specs/ 与 gen/ 保持原样。

develop 的顺序解释器尚不支持比较运算，因此 parser_rule_eq 的常规 CTest 核对到比较 TAC。与 #17 的比较解释器联调时可运行 parser-rule-eq eq-execute，验证输出 1。PR 中另记隔离联调所用提交与结果，#17 合入后可将此模式纳入常规 CTest。
