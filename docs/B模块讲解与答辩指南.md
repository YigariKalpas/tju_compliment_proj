# B 模块讲解与答辩指南

你负责把文法变成分析表，再用分析表把 Token 组织成 AST。前半段对应编译器生成器，后半段对应生成出来的编译器前端。你连接 A 的词法和 C 的语义检查、TAC，也为 D 的 AST 图提供真实数据。

建议按“模块关系 → 小文法 → 算法 → 走表 → AST → 实验”阅读。理解小文法后，再去看 mini-C 的大量项目。

## 1. 阅读基线与代码入口

本文初稿整理于 2026-12-17，2026-12-19 同步 develop `4ea0227`，已包含 PR #43、#45、#47。解析算法按 [PR #43 的 7c963f7 版本](https://github.com/YigariKalpas/tju_compliment_proj/blob/7c963f74da831bc1ce140ff2bfaf5c5c21aa7467/src/front/parser.cpp)讲解，该实现现已合入。PR #47 新增自定义 Token 生成和共享查询，见第 11 节。固定提交链接供核对当时的实现。

| 任务 | 内容 | 主要入口 |
| --- | --- | --- |
| #7，PR #30 | 文法读取、符号与产生式编号、规则诊断 | [grammar.h](../src/parsegen/grammar.h)、[grammar.cpp](../src/parsegen/grammar.cpp)、[读取说明](grammar-reader.md) |
| #13，PR #40 | FIRST、LR(1)、LALR、ACTION/GOTO、冲突 | [lr.cpp](../src/parsegen/lr.cpp)、[automaton.cpp](../src/parsegen/automaton.cpp)、[table.cpp](../src/parsegen/table.cpp)、[算法说明](lalr.md) |
| #14，PR #43 | 表驱动解析、AST、语法诊断 | [固定版本 parser.cpp](https://github.com/YigariKalpas/tju_compliment_proj/blob/7c963f74da831bc1ce140ff2bfaf5c5c21aa7467/src/front/parser.cpp)、[解析说明](https://github.com/YigariKalpas/tju_compliment_proj/blob/7c963f74da831bc1ce140ff2bfaf5c5c21aa7467/docs/parser.md) |
| #42，PR #43 | 文法名称、显示文本与词素分离 | [名称映射说明](https://github.com/YigariKalpas/tju_compliment_proj/blob/7c963f74da831bc1ce140ff2bfaf5c5c21aa7467/docs/parser-token-mapping.md) |
| #24，增强 | 解析步骤记录和页面表格 | 在 #14 后安排，本文的教学工具不代表该页面功能已完成 |

## 2. 与其他三人的关系

### 2.1 先区分两个阶段

```mermaid
flowchart TD
    L["A 的 mini-c.lex"] --> LG["词法生成器"]
    LG --> LS["gen/lexer.gen.cpp"]
    Y["B 的 mini-c.y"] --> R["读文法、FIRST、LR(1)、LALR、建表"]
    R --> PS["gen/parser.gen.cpp"]
    LS --> BUILD["C++ 编译与链接"]
    PS --> BUILD
    BUILD --> EXE["mc 程序"]
```

生成阶段输入语言规则，输出分析器源码。修改 `.lex` 或 `.y` 后，需要运行生成器并重新构建，让新表进入可执行文件。解析普通 `.mc` 源码时使用已经编译进去的表，无须为每份输入重算整个 LR 状态图。

```mermaid
flowchart LR
    S["源码"] --> A["A 扫描器 → Token"]
    A --> B["B 查表解析 → AST"]
    B --> C["C 语义检查 → TAC"]
    C --> D["D 解释执行 → 输出"]
    B --> V["D 遍历 AST → DOT/SVG"]
    A --> UI["D 的 CLI / 页面"]
    V --> UI
    C --> UI
    D --> UI
```

运行阶段输入源程序。页面的源码输入对应第二张图，生成器详情展示第一张图的产物。

### 2.2 交接内容与共同约定

| 交接 | 产物 | 需要共同确认的约定 |
| --- | --- | --- |
| A → B | Scanner 返回的 Token | kind 表示类别，lexeme 保留原文，行列从 1 开始，skip 不进入解析器，EOF 行为稳定 |
| B → C | ParseResult.root 指向的 AST | 节点类型、name、固定 kids 槽位、源码顺序和位置；AstArena 管理生命周期 |
| C → D | Quad 列表，即 TAC | 操作名、操作数、临时量、标号、跳转和执行异常约定 |
| B → D | AST、诊断和分析表摘要 | D 按真实树绘图，B 保证树形和位置正确 |
| A ↔ B | `.lex` 类别与 `.y` 终结符 | 名称一致；共享名称映射属于 #42，动态新增类别属于 #23 增强 |

Token 错位会使合法代码查表失败，AST 错位会使 C 取错孩子或生成错误 TAC。因此你最需要守住这两个接口。

C 可以先用手工 AST 开发，D 可以先用手写 TAC 开发，B 可以先用小文法验证。最终验收仍需真实扫描器、解析器、TAC 和解释器连起来。

## 3. 同一个小程序如何经过四个人的模块

```c
int x;
read(x);
x = x * 2 + 1;
write(x);
```

A 给出以下类别序列。括号中补充词素，实际 Token 还带行列。

```text
int IDENT(x) SEMI
read LPAREN IDENT(x) RPAREN SEMI
IDENT(x) ASSIGN IDENT(x) STAR NUMBER(2) PLUS NUMBER(1) SEMI
write LPAREN IDENT(x) RPAREN SEMI
$
```

B 根据文法和 AST 动作构造这棵树。nullptr 表示固定槽位缺省，不是一个节点。

```text
Program
  VarDecl x
    nullptr
  Read
    Ident x
  Assign
    Ident x
    Binary +
      Binary *
        Ident x
        IntLit 2
      IntLit 1
  Write
    Ident x
```

乘号在加号下方，表示先乘后加。C 检查 x 已声明，再生成如下逻辑顺序的 TAC，临时量编号以实际输出为准。

```text
read x
t1 = x * 2
t2 = t1 + 1
x = t2
write x
```

D 执行 TAC，输入 3 得到 7，同时遍历 AST 导出图。声明如何初始化运行时变量由 C/D 的约定决定，B 保存“声明存在、初值缺省”这个结构事实。这份短程序用于讲清接口，完整 samples/demo.mc 是另一份程序，不能套用输出 7。

## 4. 文法读取到底在做什么

[mini-c.y](../specs/mini-c.y) 描述哪些 Token 组合合法。`int`、`IDENT`、`SEMI` 是终结符，`Program`、`VarDecl`、`Expr` 是非终结符，`%start` 指定完整输入最终归约成什么。

```text
VarDecl : int IDENT SEMI
        | int IDENT ASSIGN Expr SEMI ;
```

它允许无初值和有初值的声明。每个 `|` 后的候选式单独存成一条 Production。`/* empty */` 表示空产生式，内存中的 RHS 是空 vector，没有 ε 的符号编号，也没有 ε Token。

读取器先识别声明和规则结构，收集终结符及所有产生式左部，再解析右部引用，因此允许右部引用后面才定义的非终结符。随后建立符号编号和产生式列表。未知符号、重复声明、开始符号错误、格式错误使用 E9001 和规则文件位置，失败时不把部分结果交给下游。

当前 mini-C 有 26 个终结符、17 个非终结符、41 条产生式。symbols 先存声明顺序的终结符，再存左部首次出现顺序的非终结符；productions 保留源码顺序。原始第 0 条是 `Program → StatementList`。

后续在副本中增广，追加 `$`、新的开始非终结符以及 `Program′ → Program`，实现中的名称为 `Program'`。原有编号不变，增广产生式下标为 41。因此不能假定规则 0 是增广规则，也不能在增广后只按编号大小判断终结符。

## 5. FIRST，从小文法手算

FIRST 回答“某个符号或符号串最左边可能出现什么终结符”，另记录它能否推出空串。

```text
S → A b
A → a | ε
```

`FIRST(A)={a,ε}`，`FIRST(S)={a,b}`。A 可以消失，所以 b 能到最左边；b 本身不能消失，所以 S 不可空。

```cpp
struct FirstSet {
    std::set<SymbolId> tokens;
    bool nullable = false;
};
```

这里 A 实际存为 `tokens={a}, nullable=true`。ε 与终结符集合分开处理。

### 5.1 为什么反复遍历产生式

```text
初始化，终结符 FIRST 为自身，非终结符为空
重复
    changed = false
    逐条检查 A → X1 X2 ... Xn
        从左到右求 RHS 的 FIRST
        并入 FIRST(A)
        新增终结符或 nullable 由 false 变 true 时，设置 changed
直到整轮没有变化
```

按上述规则顺序，第一轮检查 S 时 A 还未知，之后才算出 A；第二轮把 a、b 加入 S；第三轮无变化结束。这是逐步传播依赖信息，只需要循环和集合操作。

集合只增不减，终结符数量有限，每个 nullable 最多从 false 变 true 一次，所以最终停止。循环引用和左递归不会造成递归函数无限展开。

### 5.2 `first_suffix` 的作用

求一串符号的 FIRST 时，从左到右并入终结符，遇到第一个不可空符号就停。只有整串都可空，结果才可空。空后缀也可空。

例如求 `FIRST(A B c)`，若 A、B 都可空，还要加入 c；若 B 不可空，就不能继续看 c。`include` 必须同时检查 tokens 和 nullable 的变化，否则会过早结束迭代。

## 6. LR(1) 项目与闭包

```text
[A → α · β, a]
```

项目记录产生式、点的位置和一个展望符。点左边是已经识别的部分，右边是仍期待的部分；点到末尾时，可在展望符 a 上尝试归约。

```cpp
struct LRItem {
    std::size_t rule;
    std::size_t dot;
    SymbolId lookahead;
};
```

一个项目带一个展望符，多个同规则同点位项目可以理解为一组展望符。

### 6.1 为什么 closure 用 FIRST(βa)

若项目为 `[A → α · B β, a]`，下一步要识别 B，就加入 B 的各条产生式，点放开头。新展望符取 `FIRST(βa)`，因为 B 后面先接 β；只有 β 可消失时，才会接外层展望符 a。

```text
遍历尚未处理的项目
    若点后是非终结符 B
        求 β 的 FIRST
        β 可空时，再加入项目原展望符 a
        对 B 的每条规则、每个新展望符，加入点在开头的项目
        新增项目继续处理
直到没有新增项目
```

这里使用具体项目的上下文，不用全局 FOLLOW(B) 替代。小文法增广后的初态如下。

```text
S′ → · S, $
S  → · A b, $
A  → · a, b
A  → ·, b
```

A 的展望符是 b，不能直接沿用外层 `$`，因为中间还有不能消失的 b。

### 6.2 GOTO 怎样构造状态图

对状态 I 和符号 X，把所有点后为 X 的项目向右移一格，再求 closure。结果与已有项目集合相同就连向已有状态，否则新增状态并继续展开。

实现使用 set 保存项目，map 查找已有状态，按下标增长的列表展开状态，容易逐步打印验证。LR 类方法可以直接处理左递归，无须先做 LL 分析中的左递归消除。

构造时 `GOTO(I,X)` 能处理终结符与非终结符。运行时 GOTO 表只保留非终结符边，终结符边写成 ACTION 的移进动作。

## 7. 规范 LR(1) 怎样变成 LALR(1)

先完整构造 LR(1)，再合并同心状态。实现去掉展望符后，以整个状态中 `(规则编号, 点位置)` 的集合为 core，相同 core 分到一组。同项目的展望符取并集，再把原边重新映射到新编号。代码分“完成分组”和“重连边”两步，避免访问尚未编号的目标。

```text
状态甲含 C → d ·, c 以及 C → d ·, d
状态乙含 C → d ·, $
合并后含 C → d ·, c / d / $
```

[merge.y](../tests/fixtures/lr/merge.y) 从 10 个规范 LR(1) 状态合为 7 个。当前 mini-C 从 283 个合为 84 个。这些数字是当前文法的结果，文法变化后要重测。

合并减少表的状态数，但可能把不同上下文的归约条件集中到同一单元格，引入归约/归约冲突。[reduce-conflict.y](../tests/fixtures/lr/reduce-conflict.y) 验证了这种反例。因此 LR(1) 文法不一定也是 LALR(1) 文法。

## 8. ACTION/GOTO 从哪里来

| 项目或边 | 写入表 | 运行含义 |
| --- | --- | --- |
| 点后是终结符 t，转向 j | ACTION[i,t]=sj | 消耗一个 Token，压入状态 j |
| 普通项目 A→α·，展望符 a | ACTION[i,a]=rN | 用规则 N 归约 |
| 增广开始项目完成，展望符 $ | ACTION[i,$]=acc | 接受完整输入 |
| 非终结符 A 的边指向 j | GOTO[i,A]=j | 归约成 A 后进入 j |
| 无动作 | 空单元格 | 当前 Token 不合法 |

同一单元格出现不同候选即为冲突。实现先收集候选，再判断，避免后写动作把前一个覆盖掉。

### 8.1 悬空 else 与优先级

```c
if (a)
    if (b) write(1);
    else write(2);
```

else 到来时，选择继续移进，形成内层长 if，使 else 匹配最近未匹配 else 的 if。当前正式实现识别短、长 IfStmt 规则的具体形状，只允许这一组预期冲突，其余冲突拒绝建表。

当前摘要形如 `conflict I78 else s82 r14 -> shift`。状态号随规则和遍历顺序变化，答辩重点是 else 上为何选 shift。

其他表达式的优先级由文法分层确定，不能概括为“所有冲突都移进”。

```text
OrExpr → AndExpr → RelExpr → AddExpr → Term → Factor
低优先级                                             高优先级
```

`AddExpr → AddExpr PLUS Term` 表达左结合，Term 中先组装乘除。关系规则只允许一对 AddExpr 比较，所以 `a < b < c` 被语法拒绝。

## 9. 手动走一次表

小文法规则编号为 r0=S→A b，r1=A→a，r2=A→ε，当前构造如下。

| 状态 | a | b | $ | GOTO S | GOTO A |
| --- | --- | --- | --- | --- | --- |
| 0 | s1 | r2 |  | 2 | 3 |
| 1 |  | r1 |  |  |  |
| 2 |  |  | acc |  |  |
| 3 |  | s4 |  |  |  |
| 4 |  |  | r0 |  |  |

输入 `b $` 的过程如下。

| 状态栈 | 剩余输入 | 动作 |
| --- | --- | --- |
| [0] | b $ | r2，空串归约为 A，不消耗 b；查 GOTO[0,A]=3 |
| [0,3] | b $ | s4，读入 b，压入 4 |
| [0,3,4] | $ | r0，弹出 A、b 对应的两个状态；查 GOTO[0,S]=2 |
| [0,2] | $ | acc |

归约处理栈上已识别内容，输入位置不前进。ε 归约弹出 0 项。EOF 用于接受判断，无须像普通 Token 一样再次移进。

## 10. 解析时怎样同时构造 AST

### 10.1 两种栈与归约动作

状态栈记录当前语法状态，语义值栈保存 Token、节点或尚未收拢的语句序列。状态栈通常比语义值栈多一个初态。

移进时保存 Token，压入新状态。归约时按 RHS 长度弹出两种栈，按原顺序取回右部值，执行 AST 动作，再按左部查 GOTO，压回新值和新状态。

`Term → Term STAR Factor` 归约时创建 Binary *，两孩子是左右节点；`Expr → OrExpr` 直接传递节点；括号规则直接返回内部表达式。中间文法层、括号、分号不进入 AST，但表达式树形已经体现其作用。

41 条规则按“左部 + 完整右部”签名绑定动作，重新排序规则不会绑定错语义。增加一种规则形状仍需补动作，未知签名报告 E9001。

### 10.2 交给 C 的树形约定

| 节点 | kids 与 name |
| --- | --- |
| Program / Block | kids 直接依次放语句，没有 StatementList 节点 |
| VarDecl | name 为变量名，kids 固定 1 项，无初值时为 nullptr |
| Assign | kids[0] 左值 Ident，kids[1] 右侧表达式 |
| If | 固定 3 项，条件、then、else；无 else 时第三项为 nullptr |
| While | 条件、循环体 |
| Read / Write | 一个孩子，分别为 Ident / 表达式 |
| Binary | name 为规范运算符，两个孩子为左右操作数 |
| Unary | name 为 -，一个孩子为操作数 |
| Ident / IntLit | 无孩子，name 保留对应源码词素 |

`-5` 是 Unary - 下挂 IntLit 5，不在语法阶段折叠成一个负数字面量。`(x+1)*2` 的根为乘号，左孩子为加号，虽然没有括号节点，括号作用仍保留在树中。

StatementList 是右递归，驱动用 deque 在前端加入语句，再收拢为 Program/Block 的 kids，保持源码顺序，避免反复搬移整段 vector。

节点由调用方 AstArena 分配，C 和 D 使用 AST 期间 arena 必须存活。解析失败返回 `{nullptr,false}`，已分配的部分节点仍归 arena 管理，不作为有效根交下游。

### 10.3 行列和数字原文

所有节点带 1 基行列。语句取起始关键字或左值位置，运算取运算符位置，Block 取左花括号位置，空 Program 取 EOF 位置。C 可据此报告错误，D 可展示源码关联。

IntLit 保留完整十进制词素和前导零。扫描器的整数值可能因范围警告已经饱和，所以不能用它替换原文。整数范围和计算行为由后续阶段按约定处理。

## 11. Token 三种表示为什么要分清

| 信息 | 加号的例子 | 用途 |
| --- | --- | --- |
| TokenKind | TokenKind::Plus | C++ 内部类别 |
| 文法名称 | PLUS | ACTION 列名、与 %token 对齐 |
| 显示文本 | + | dump、诊断与 AST 运算符 |
| lexeme | 实际匹配的原文 | 保留输入，标识符与数字节点需要它 |

PR #43 中 grammar_name 返回文法名称，to_string 返回显示文本，反向查询把声明名称转成类别。Eof 映射 `$`，Error 无合法 ACTION 名称。SymbolId 与 TokenKind 数字互相独立，靠名称对齐。

规则实验可能把原文 `-` 识别成 PLUS，语法和 TAC 应按加法处理，lexeme 仍保留 `-`。因此 Binary/Unary 使用类别的规范显示文本，标识符和数字继续使用词素。

PR #47 已实现 #23 的自定义名称和统一编号。内建 0–27 保留，自定义从 28 起按声明顺序编号，生成 token_kinds.gen.h 和 token_table.gen.cpp。生成器将同一 TokenTable 传给词法与语法生成，检查 .y 的终结符是否由 .lex 声明；运行时查询函数来自生成表。详细说明见 [自定义 Token](custom-tokens.md)。新增类别和小文法识别已验证，但增加一种运算并进入正式 AST/TAC/解释执行，仍要同步各阶段的语义处理。

## 12. 错误各归谁处理

| 阶段 | 例子 | 行为 |
| --- | --- | --- |
| 读文法 | 未定义符号、缺规则分号 | E9001，附规则位置，停止生成 |
| 建表 | 未允许的移进/归约或归约/归约 | 列出候选并拒绝生成可用表 |
| A 词法 | 非法字符、非法词素 | Scanner 诊断，解析器遇到 Error 或错误后停止 |
| B 语法 | 不匹配的 Token、缺结尾 | E3001 普通 Token 不匹配；E3002 意外 EOF |
| B 表一致性 | 产生式缺少 AST 归约动作、无效状态或 GOTO | E9001 |
| C 语义 | 未声明、重复声明等 | 使用 AST 位置报告，失败后不继续执行 |
| D 运行时 | 除零、输入读取失败等 | 按执行约定报告 |

PR #43 先扫描整份源码再走表，词法错误优先报告。警告在诊断未溢出时允许继续，错误和诊断溢出停止。语法在首错返回，没有多处错误恢复。

`write(x);` 语法可接受，但 x 是否声明仍由 C 检查。语法接受不代表整份程序可以执行。

## 13. 改规则会影响哪些人

| 修改 | 同步范围 |
| --- | --- |
| NUMBER 正则变化，类别不变 | A 重生成，核对分段和诊断；通常不改语法表 |
| `.y` 改动 | B 重建表、重编译，核对接受范围与 AST 动作 |
| 重排产生式 | 重生成表；签名绑定的动作仍对应相同规则 |
| 新增规则形状 | B 补 AST 动作和测试，必要时 C 扩展处理 |
| 新增取模等运算 | A 类别/规则，B 映射/文法/AST，C TAC，D 执行都要同步 |
| AST kids 改动 | B/C/D 同时核对所有访问方 |

生成器能为多种小文法计算表，正式 AST 驱动目前覆盖固定 mini-C 结构。教学工具用变更文法做接受性实验，不等同于 mc::parse 自动支持了新语言。

## 14. 仓库外教学材料的整合

原 lr-study 中的内容已整理到 [tools/learning](../tools/learning/README.md)，保留原目录，仓库内版本去掉固定磁盘路径、邻接目录和硬编码 exe 名称。

| 原内容 | 当前位置与处理 |
| --- | --- |
| study.cpp | [lr_reference.cpp](../tools/learning/lr_reference.cpp)，独立实现 FIRST/闭包/LR/LALR/建表，逐轮打印 FIRST |
| scan.cpp | [scan_tokens.cpp](../tools/learning/scan_tokens.cpp)，标准输入读源码，调用正式 Scanner |
| check.py | [check.py](../tools/learning/check.py)，独立读表识别，29 组 Token 输入和 5 份源码两版文法，共 39 次判定 |
| my_first.cpp、单独构建脚本 | 用现有 lr-debug 与可选 CMake 构建覆盖 |
| 构建缓存、exe、大型状态转储 | 由命令重新生成，不提交二进制和缓存 |

教学实现复用正式文法读取、数据类型、增广和格式化，核心集合构造独立实现，便于手算对照。正式 mc/mc-gen 继续调用 src/parsegen。对照结果相同有助于发现问题，共享部分仍需靠已有单测和手算结果验证。

### 14.1 运行方法

在仓库根目录，确保 CMake、C++17 编译器和 Python 3 可用。

```powershell
cmake -S . -B build/learning -DMC_BUILD_LEARNING_TOOLS=ON -DMC_WERROR=ON
cmake --build build/learning --config Release
ctest --test-dir build/learning -C Release --output-on-failure

.\build\learning\Release\lr-reference.exe tests/fixtures/lr/nullable.y --trace-first
.\build\learning\Release\lr-reference.exe tests/fixtures/lr/nullable.y --lr1
.\build\learning\Release\lr-reference.exe tests/fixtures/lr/nullable.y verbose
```

这是 Visual Studio 多配置路径。GCC/Clang 单配置一般去掉 Release 和 exe 后缀。已有构建目录用其原生成器，换生成器时新建空目录。教学开关默认关闭，日常构建入口保持原样。

lr-debug 显示正式算法的阶段结果；lr-reference 额外显示 FIRST 每轮变化，独立源码便于按顺序阅读。

### 14.2 文法变化实验

在独立副本中把 `write LPAREN Expr RPAREN SEMI` 改成 `write LPAREN IDENT RPAREN SEMI`。

| 源码 | 原文法 | 限制后 |
| --- | --- | --- |
| write(x); | 接受 | 接受 |
| write(1+x); | 接受 | 拒绝 |
| int x | 拒绝 | 拒绝 |

实验调用真实 Scanner，用 Python 独立执行输出的表，只验证语法接受性。x 是否声明不在此实验范围；AST、语义、TAC 与执行仍由正式测试及联调验证。

## 15. 正确性证据与 CI

证据按风险组织，数量以实际执行版本为准。

1. 文法读取检查符号编号、空产生式、前向引用与错误位置。
2. FIRST 检查可空前缀、纯空链、循环引用及无终结出口。
3. 项集与表对照 [手算基准](../tests/fixtures/lr/README.md)，核对闭包、展望符、边和接受动作。
4. LALR 用同心合并与合并新增冲突的反例验证。
5. AST 检查语句、优先级、括号、负号、nullptr 槽位和位置。
6. 接口检查 EOF、skip、名称映射与规则变化后的规范运算符。
7. 联调使用真实源码、TAC 与执行结果。

CI 在 Windows/MSVC、Linux/GCC、Linux/Clang、macOS/Clang 上构建测试，另做格式检查。它验证工程能否构建及行为是否一致，不属于 mc 分析用户源码的运行阶段。机器排队属于尚未运行，要与已运行失败区分。

### 本次整理的验证记录

2026-12-17 在上述 develop 基线加本文教学工具的分支上，使用 MSVC 19.44、C++17、Release 和 MC_WERROR=ON 完成构建。109 个基线单元用例通过，CTest 的 unit、lr_stages、learning_stages、learning_inputs 共 4 项全部通过，mc --selftest 的 7 项检查通过。另核对中文文法路径、20 个本地文档链接和两个教学 C++ 文件的 clang-format 23.1.5 格式。默认关闭教学工具时也完成构建，CTest 2/2 与自检 7/7 通过。

这些数量是初稿基线的历史记录。PR #43 和 #47 已合入；同步后的结果单独记录在本 PR 复验评论，远端其他系统的 CI 结果以最新提交的检查页面为准。

## 16. 答辩与阅读顺序

三分钟介绍可以按下面结构，展开时用小文法和代码说明。

> 我负责文法读取、LALR 表生成与 AST 解析。生成阶段把 .y 转成符号和规则，用迭代求 FIRST，构造带展望符的规范 LR(1) 状态，再合并同心状态生成 LALR 的 ACTION/GOTO。运行阶段接收扫描器的 Token，通过移进和归约完成识别，归约时构造约定的 AST。AST 交给语义和 TAC 模块，也用于展示模块画图。当前 mini-C 从 283 个状态合并到 84 个，允许一组明确的悬空 else 冲突，其余冲突拒绝。验证使用手算小文法、冲突反例、树形检查与全链路测试。

十分钟讲解依次展示 nullable.y 的 FIRST 更新、初态 closure、b 输入走表、第 3 节的 AST/TAC 交接、悬空 else 和错误输入。完整 mini-C 项集用于展示摘要，核心过程用小文法解释。

| 追问 | 回答要点 |
| --- | --- |
| 为什么保留左递归 | LR 能直接处理，左递归表达左结合 |
| FIRST 为什么能终止 | 信息有限、只增不减，最终一轮无变化 |
| closure 为什么不直接用 FOLLOW | 要保留后缀和当前项目的展望符上下文 |
| 为什么先 LR(1) 再合并 | 每步易验证和讲解，代价是中间状态数较多 |
| 为什么 LALR 仍可能冲突 | 同心合并把不同上下文的归约条件取了并集 |
| AST 与语法树的差别 | 省略标点和辅助层，保留语义与计算结构 |
| 谁负责 AST 图 | B 产生真实 AST，D 导出 DOT/SVG |
| 新 token 声明就可用吗 | #47 支持生成、扫描和小文法识别；新增正式语义仍需 AST/TAC/执行配合 |
| 怎样证明真实查表 | 展示生成表、栈上移进归约和独立走表实验 |
| 当前限制 | 固定 mini-C 语义动作、首错停止；页面步骤表 #24 尚未实现 |

第一遍看本文与 nullable.y；第二遍顺着 grammar.cpp、lr.cpp、automaton.cpp、table.cpp、parsegen.cpp；第三遍阅读 PR #43 的 parser.cpp 和 PR #47 的生成 Token 查询表，再对照 C 的 sema/tac 与 D 的 interp。准备时应能脱离代码说明 FIRST(A b)、FIRST(βa)、同心合并和 ε 归约不消耗输入这四件事。
