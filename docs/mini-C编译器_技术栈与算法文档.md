# mini-C 编译器生成器 · 技术栈与算法文档

> 当前开发执行[八天开发计划](八天开发计划.md)和[协作流程](协作与开发流程.md)。本文保留原设计参考，涉及旧工期、角色或可选路线的安排以当前计划和任务为准。

> **文档定位**：本文件是《编译原理—期末项目（2026）：mini-C 语言的编译器实现》的**技术选型与算法说明文档**，用于回答"用什么技术、为什么、算法怎么跑"三个问题；它可以直接作为《程序设计文档》第 2、3 章（系统设计与系统实现）的素材，也可作为答辩讲稿的技术底稿。
>
> **来源**：全部要求点均来自课程 PDF《编译原理-期末项目(2026)》（6 页，含附录文法）。文中标注 `【PDF·要求】` 的内容为原文硬性要求，标注 `【建议】` 的为本文件给出的工程建议。
>
> **版本**：v1.1 ｜ 适用范围：mini-C（单文件、仅 `int`、无函数/数组/指针）
>
> **配套文件**：`docs/文档要求与目标产出分析.md`（交付层：每章要证明什么、要附什么证据）、`docs/21天工程进度表.md`（21 天逐日排期）、`docs/团队开发配置规范.md`（工具链配置口径）、`samples/demo.mc`（答辩演示源程序）、`config/jev-guard.config.json`（团队统一配置模板）。

---

## 目录

| # | 章节 | 你在答辩/评审中要它做什么 |
|---|------|--------------------------|
| 0 | 一页速览 | 30 秒讲清"我们做了什么" |
| 1 | 任务解读：把 PDF 要求翻译成工程清单 | 保证不漏项（交付物、评分、验收点） |
| 2 | 总体架构 | 画出流水线，说明模块边界与数据契约 |
| 3 | 技术栈选型 | 解释"为什么是这套技术"，含对比表 |
| 4 | 词法分析器生成器（Thompson / 子集构造 / 最小化） | 核心算法 1，占功能分权重最高 |
| 5 | 语法分析器生成器（LL(1) 与 LR/LALR） | 核心算法 2，含冲突报告与消解 |
| 6 | 语义分析 | 符号表、未声明/重复定义检查 |
| 7 | 中间代码生成（TAC 与 LLVM IR） | 两条路线都可交，本章给对照与代码 |
| 8 | 优化与目标代码生成（可选加分） | 常量折叠、数据流分析、LLVM pass |
| 9 | 工程实践：测试、可视化、性能 | 支撑"正确性/完备性/原创性"40% |
| 10 | 团队分工、Git 过程管理与答辩脚本 | 支撑过程管理 15% + 答辩 20% |
| 11 | 风险清单与里程碑 | 防止最后一周崩盘 |
| A | 附录：算法速查表 / 术语 / 参考 / 检查清单 / GenAI 模板 | 直接抄进文档与 PPT |

---

## 0. 一页速览（TL;DR）

**一句话**：我们不是"手写一个 minic 编译器"，而是**写两个生成器**——输入词法规则（正规文法）和语法规则（上下文无关文法），输出词法分析器与语法分析器；再用生成的编译器把 `.mc` 源程序编译成 TAC 中间代码，并可选择走 LLVM IR 拿到真实机器码。

```
┌────────────┐   ┌──────────────┐   ┌────────────┐   ┌──────────┐   ┌──────────┐   ┌──────────────┐
│ source.mc  │──►│  Lexer       │──►│  Parser    │──►│ Semantics│──►│  IR Gen  │──►│ TAC / LLVM   │
│ (源程序)    │   │ (生成物)      │   │ (生成物)    │   │ 符号表    │   │ 遍历 AST  │   │ IR → 机器码   │
└────────────┘   └──────┬───────┘   └─────┬──────┘   └────┬─────┘   └────┬─────┘   └──────┬───────┘
                        │                 │               │              │                │
                        │ tokens          │ AST           │ 诊断信息      │ 三地址码        │ lli / clang
                        ▼                 ▼               ▼              ▼                ▼
                   token 流(可视化)   AST(可视化)       错误列表        .tac 文本       可执行结果
                        ▲                 ▲
                        │                 │
              ┌─────────┴──────┐  ┌───────┴──────────┐
              │  lexgen        │  │  parsegen        │
              │ RE→NFA→DFA→min │  │ CFG→FIRST/FOLLOW │
              │ →代码/表        │  │ 或 LR 项集→ACTION │
              └────────────────┘  └──────────────────┘
```

**三条硬性验收**（缺一项就丢分）：

1. 生成器输入是**规则文件**，输出是**可运行的词法/语法分析器**（不是把规则写死在代码里）。
2. 必须能输出并展示：**单词符号内部表达（token 序列）** 与 **AST 可视化**。
3. 答辩源程序必须覆盖五类语句：**变量声明、赋值、条件分支、循环、输入输出**【PDF·要求】。

**算法主线**（背下来就能答）：
`正规式 →(Thompson)→ NFA →(子集构造)→ DFA →(等价状态/最小划分)→ 最小 DFA → 表驱动扫描器`
`CFG →(左递归消除/左公因子)→ FIRST/FOLLOW → LL(1) 分析表 → 递归下降代码`
`或：CFG →(LR(0) 项目集/closure/goto)→ SLR/LALR(1) ACTION-GOTO 表 → 移进-归约驱动`
`AST →(语法制导翻译)→ 四元式 TAC`，`AST →(IRBuilder/文本发射)→ LLVM IR →(opt/llc/clang)→ 机器码`

---

## 1. 任务解读：把 PDF 要求翻译成工程清单

### 1.1 交付物矩阵

| 交付物 | 形式 | 归属评分项 | 负责人（示例） | 截止 |
|---|---|---|---|---|
| 源代码 | Git 仓库（可访问链接，私有需授权） | 功能 40% | 全组 | 答辩周周三 23:59 |
| 《程序设计文档》 | Word 或 PDF | 文档 20% | 文档负责人 | 同上 |
| 答辩 PPT | PPT/PDF | 答辩 20% | 主讲 | 同上 |
| 过程佐证 | Contributors / Commit / Issues / PR 截图 | 过程管理 15% | PM | 同上 |
| GenAI 使用说明 | 文档末尾章节 | 文档规范 | 全组 | 同上 |

> 注意：**5% 是"答辩前按时提交资料"**——这是全组最容易白丢的分，用里程碑硬卡。

### 1.2 评分标准 → 工程杠杆（钱花在哪）

| 评分项 | 权重 | 能拉开差距的动作（低成本高回报） |
|---|---|---|
| 功能实现（正确性、完备性、**原创性**） | 40% | ① DFA 最小化后报告"状态数 12→7"；② 生成器**能检测并定位文法冲突**（FIRST/FIRST、移进-归约），并打印反例串；③ LR 冲突按优先级/结合性自动消解；④ 语法错误**恢复**后继续报多个错；⑤ AST 可视化交互式（折叠/展开）；⑥ 双 IR 路线（TAC + LLVM IR）都做 |
| 文档资料 | 20% | 结构对齐 PDF 建议的 6 条：整体方案、概要+详细设计、实现细节（关键代码截图）、测试（案例+结果）、过程管理、GenAI 说明 |
| 现场答辩 | 20% | 10 分钟讲稿 + 现场跑通一遍端到端（含一个**故意写错**的程序演示报错）；准备"如果现场环境崩了"的录屏兜底 |
| 过程管理 | 15% | 一开始就开 4 个里程碑 + Issue 标签 + PR 模板；每周合并节奏；截图留档 |
| 按时提交 | 5% | T-3 天冻结功能，T-1 天提交 |

### 1.3 PDF 附录文法的"坑"清单（重要，直接决定 5/7 章设计）

| 现象 | 位置 | 后果 | 处理 |
|---|---|---|---|
| **直接左递归** | `AddExpr → AddExpr + Term`、`Term → Term * Factor` | LL(1) 无法构造分析表（无限推导） | 消除左递归 `A→Aα\|β ⇒ A→βA', A'→αA'\|ε`；LR 无需处理 |
| **FIRST/FIRST 冲突** | `VarDecl → int IDENT ;` 与 `int IDENT = Expr ;` | LL(1) 表项重复 | 左公因子：`VarDecl → int IDENT VarDecl'` |
| **悬空 else** | `IfStmt → if (E) S` 与 `if (E) S else S` | LL(1) 表冲突；LR 移进-归约冲突 | LL：Matched/Unmatched 改写；LR：**冲突默认移进**（恰好等于"else 就近匹配"） |
| **无一元负号** | `Factor → IDENT \| NUMBER \| ( Expr )` | `-x` 语法非法，负数只能写 `0 - x` | 文档中显式声明该限制（或作为扩展项加分） |
| **无逻辑运算** | 只有 `< > == != <= >=` | 无 `&& \|\| !` | 条件表达能力有限；如需扩展，需引入短路求值的回填 |
| **无函数/数组/指针** | 全文 | 单文件、平坦符号表即可 | 符号表用哈希表，不需要作用域链（可选支持块作用域） |
| **`S → Program` 冗余** | 文法 (1) | 多一层推导 | 保留（无害）或在读入时折叠为起始符 `Program` |

---

## 2. 总体架构

### 2.1 三件事必须分清：生成器 / 生成物 / 驱动

```
              ┌──────────────────── 生成器（我们自己写的程序，开发期运行）────────────────────┐
  mini-c.lex  │  lexgen:  RE 解析 → Thompson → 子集构造 → 最小化 → 代码/表 生成              │──► lexer.c/.h
  (正规文法)   │                                                                              │
              │  parsegen: 文法读入 → 预处理 → FIRST/FOLLOW 或 LR 项集 → 表 生成 → 骨架代码   │──► parser.c/.h
  mini-c.y    │                                                                              │
  (CFG)       └──────────────────────────────────────────────────────────────────────────────┘
                                                    │ 编译期（一次性）
                                                    ▼
              ┌──────────────────── 生成物（生成的编译器，使用期运行）────────────────────────┐
  source.mc   │  lexer → tokens → parser → AST → sema → irgen → TAC / LLVM IR                  │──► 结果/机器码
              └──────────────────────────────────────────────────────────────────────────────┘
```

**答辩话术**：*"生成器是元程序（meta-program），它把'规则'编译成'分析器'；我们的工作是实现这个元程序里的算法（Thompson、子集构造、Hopcroft、LR 项集构造），而不是手写 if-else 判断关键字。"*

### 2.2 模块与数据契约（建议固定成 JSON，前后端解耦）

| 接口 | 生产者 → 消费者 | 结构要点 |
|---|---|---|
| 规则 → 自动化机 | lexgen 内部 | `RE AST`、`NFA(state, ε-edges, edges[label])`、`DFA(states, trans, accept[])` |
| 规则 → 分析表 | parsegen 内部 | `FIRST/FOLLOW: map<NT, bitSet<Term>>`、`ACTION[state][term]`、`GOTO[state][nt]` |
| token 流 | lexer → parser / 可视化 | `{type, lexeme, line, col, literalId}`；`type` 用枚举+符号名（`IF`/`IDENT`/`NUMBER`…） |
| AST | parser → sema / irgen / 可视化 | 统一 `Node{kind, line, col, children[], attr}`；表达式/语句子类 |
| 诊断 | 全流程 → 驱动 | `{level, code(E1001), msg, line, col, hint}`，**错误码化**便于测试断言 |
| 中间代码 | irgen | TAC：`op, arg1, arg2, result`，标签 `L1`，临时量 `t1` |
| 可视化 | 任意阶段 → webviz | 导出 DOT/JSON，前端渲染（见 9.2） |

> **工程建议**：每个阶段都实现 `--dump-<stage>`（`--dump-tokens/--dump-ast/--dump-nfa/--dump-dfa/--dump-tac/--dump-ir`）与 `--emit-json`。这一条几乎零成本，却同时服务**调试、文档截图、答辩演示、自动化测试**四件事。

### 2.3 目录结构（建议）

```
mini-c/
├─ generator/
│  ├─ lexgen/          # 正规式解析、Thompson、子集构造、最小化、代码生成
│  └─ parsegen/        # 文法解析、预处理、FIRST/FOLLOW、LR 项集、表构造、代码生成
├─ runtime/
│  ├─ ast.h/.c         # 节点定义 + 打印/DOT 导出
│  ├─ lexer.h          # 表驱动扫描器接口（实现可由 lexgen 生成）
│  ├─ parser.h         # 分析器接口（LL 递归下降 或 LR 表驱动 + 语义动作）
│  ├─ sema.c           # 符号表、检查
│  └─ irgen_tac.c / irgen_llvm.c
├─ driver/mc.c         # 命令行驱动：串起各阶段、参数解析、错误汇总
├─ specs/mini-c.lex    # 词法规则（正规文法）
├─ specs/mini-c.y      # 语法规则（CFG，直接抄 PDF 附录或改造版）
├─ tests/              # unit / golden / errors / fuzz
├─ webviz/             # AST & 自动机可视化前端
└─ docs/               # 本文档、设计图、答辩材料
```

---

## 3. 技术栈选型

### 3.1 候选方案对比

| 方案 | 语言 / 关键库 | 优势 | 风险 / 代价 | 适配条件 |
|---|---|---|---|---|
| **A 经典 C++17** | C++17、CMake、GoogleTest、Graphviz、LLVM C++ API | 性能好；与 LLVM 原生同语言（可直接 `IRBuilder` 调 API）；答辩"硬核感"强；表结构可用数组/位图，贴近教材 | 字符串/容器写法冗长；内存与错误处理成本高；Windows 下配 LLVM/CMake 有环境坑 | 组内有 1 名 C++ 熟手 |
| **B Python 3.11** | 标准库、pytest、`graphviz`、`rich` | 开发速度最快；算法中间态可直接打印/画图，**教学演示最优**；无编译等待 | 运行性能（对本作业规模无影响）；分发需打包（PyInstaller） | 4 人水平均衡、时间紧 |
| **C TypeScript + Web** | TS、Vite、React、d3 / Graphviz-WASM、Node CLI | 可视化天花板；答辩现场"浏览器里点一下出 AST 图"极具观赏性；易做在线 Demo | 前后端双栈工作量大；非编译课程主流，需解释 | 有前端同学 |
| **D Rust** | cargo、`petgraph`、`inkwell`(LLVM 绑定) | 安全 + 性能 + 现代工具链；enum+match 描述 AST/IR 极优雅 | 学习曲线；LLVM 绑定版本敏感；团队上手慢 | 想冲原创性分 |

### 3.2 推荐组合（4 人团队最优解）

> **核心算法层：C++17（或退化为 Python）；可视化层：TypeScript Web；两层通过 JSON/DOT 解耦。**

理由：
1. **"生成器"的产物要是可执行程序**，C++ 产出的 `mc.exe` 更符合"编译器"定位，也便于现场在任意机器上跑；
2. 表驱动算法（`ACTION[state][sym]`、位图 FIRST/FOLLOW）在 C++ 里性能与内存都可控，能演示"状态数、表大小、压缩率"这类**量化指标**——这是原创性加分点；
3. 可视化用 Web 实现成本最低、效果最好，且**不污染**核心仓库（`webviz/` 独立子包），组内前端同学可并行；
4. 若团队 C++ 只有 1 人，**果断全 Python**：本作业规模（DFA 状态数 < 200、文法产生式 < 40）性能完全不是瓶颈，开发速度与可演示性更重要。

**明确不做的事**：不直接用 flex/bison/ANTLR 生成分析器（违反"实现生成器"的任务要求）；它们只作为**对照基准**（差分测试的 oracle）与**文法调试**工具，且在 GenAI/第三方说明中如实申明。

### 3.3 工具链清单

| 用途 | 工具 | 备注 |
|---|---|---|
| 构建 | CMake ≥ 3.20 / Makefile；Python 用 `uv`/`pip` | 一键 `cmake -B build && cmake --build build` |
| 单测 | GoogleTest / CTest；pytest | 每个算法一个测试文件（Thompson、subset、minimize、first-follow、lr-items、tac） |
| 图可视化 | Graphviz（`dot -Tsvg`）；或前端 d3/elk | NFA/DFA/AST/CFG 都画 DOT |
| IR 与机器码 | LLVM 工具链：`clang`、`opt`、`llc`、`lli` | 建议 LLVM 15+（`opt -passes=...` 新 PM）；PDF 提到的是 LLVM 8 tutorial，仅作参考 |
| 静态检查 | `clang-tidy`、`-Wall -Wextra -Werror`；Python `ruff`/`mypy` | 答辩可展示"零告警" |
| CI | GitHub Actions / Gitee Go | `build + test + 覆盖率`，PR 必须绿 |
| 文档 | Markdown → PDF（本文档即此形态）、draw.io/mermaid | 截图统一分辨率与字体 |

**Windows 环境三个真实坑（提前写进 README）**：
1. PowerShell 默认禁止 `npm.ps1`，用 `npm.cmd` 或在当前会话 `Set-ExecutionPolicy -Scope Process Bypass`；
2. 控制台中文乱码：`chcp 65001` + 程序内 `SetConsoleOutputCP(CP_UTF8)`，源文件统一 UTF-8 无 BOM；
3. Graphviz 输出中文需指定字体（如 `fontname="Microsoft YaHei"`），否则方块。

### 3.4 技术栈一句话总结（答辩用）

> "**C++17 写元程序，标准库+位图实现自动机与 LR 项集；Graphviz/d3 出图；LLVM 工具链做后端；CMake+CTest+GitHub Actions 保质量；Markdown 出文档。**"

---
## 4. 词法分析器生成器（Lexer Generator）

### 4.1 输入：词法规则，两种等价表述

PDF 要求输入是"某语言的正规文法"。工程上两种写法等价，**建议以正规式（RE）作为输入，内部先转成 NFA**，因为正规文法（右线性）转 NFA 是平凡的三行代码，而正规式更符合使用者直觉：

| 形式 | 例子 | 到 NFA |
|---|---|---|
| 右线性文法 | `A → aB`、`A → a` | 每个非终结符一个状态，直接建边 |
| 正规式 | `[A-Za-z_][A-Za-z0-9_]*` | **Thompson 构造**（本节 4.2） |

**mini-C 的词法规则（建议写进 `specs/mini-c.lex`，自有格式，参考 flex 语法但由自己解析）**：

```
%keyword  int if else while read write
IDENT     [A-Za-z_][A-Za-z0-9_]*
NUMBER    [0-9]+
ASSIGN    =
EQ        ==          NE        !=
LT        <           LE        <=
GT        >           GE        >=
PLUS      +           MINUS     -
STAR      *           SLASH     /
LPAREN    (           RPAREN    )
LBRACE    {           RBRACE    }
SEMI      ;
WS        [ \t\r\n]+  (丢弃)
COMMENT   //[^\n]*    (丢弃，扩展项)
```

三条必须写进文档的规则：
1. **最长匹配（maximal munch）**：`<=` 不能被切成 `<` 和 `=`；`intx` 是一个 IDENT 而不是 `int` + `x`。
2. **规则优先级**：等长匹配时取**先声明者**；关键字必须在 IDENT 之前（或用"识别出 IDENT 后查关键字表"的方式，二者等价，后者更省状态）。
3. **无回溯**：DFA 扫描是 O(n)，绝不使用正则回溯引擎（避免 `a*a*a*` 类灾难性回溯）。

### 4.2 算法一：Thompson 构造（RE → NFA）

**思想**：为每个正则子表达式构造一个"单入口、单出口（接受态）"的 NFA 片段，再用 ε 边把片段串/并联起来。递归结构，天然对应 RE 的语法树。

| RE 形式 | NFA 片段（s 入口，f 出口） |
|---|---|
| `ε` | `s --ε--> f` |
| 字符 `a` | `s --a--> f` |
| 连接 `r1 r2` | `r1.s →...→ r1.f --ε--> r2.s →...→ r2.f` |
| 选择 `r1 \| r2` | 新 `s --ε--> r1.s`、`s --ε--> r2.s`；`r1.f --ε--> 新f`、`r2.f --ε--> 新f` |
| 闭包 `r*` | 新 `s`、`f`；`s--ε-->r.s`、`s--ε-->f`；`r.f--ε-->r.s`、`r.f--ε-->f` |
| 正闭包 `r+` | `r r*`（语法糖，不必新增算法） |
| 可选 `r?` | `r \| ε`（语法糖） |
| 字符类 `[a-z0-9]` | 一个状态对，边标签为**字符集合**（内部仍可在建 DFA 时拆成单字符） |

```
  a*  :            ┌──── ε ────┐
        s ──ε──►(A)             (B)──ε──► f
                   ▲   a    │
                   └──(C)◄──┘        （A --a--> C --ε--> A，C --ε--> B）
```

**数据结构与实现要点**

```cpp
struct NFAState { int id; bool accept;
                  vector<int> eps;                    // ε 边
                  unordered_map<unsigned char,int> trans; }; // 单字符边
struct Fragment { int start, accept; };                   // 片段必须单入口单出口
Fragment build(ReNode* r, Nfa& n);                        // 递归返回片段
```

- 状态数上界 **2·|r|**（每个运算符新增 ≤2 个状态）；`|r|` 取 RE 的语法树节点数。
- **ε 边必须建反向邻接表**（或预先算 ε-closure），否则子集构造要反复 DFS。
- 若 RE 带字符类/区间，边标签用 256 位位图，建 DFA 时按位图判断，不要展开成 256 条边。

### 4.3 算法二：子集构造（NFA → DFA，即"确定化"）

**思想**：DFA 的一个状态 = NFA 的一个状态集合；用 ε-closure 消化 ε 边，用 move 消化字符边。BFS 枚举所有可达集合。

```
ε-closure(T) = T ∪ { 所有从 T 经 ε 边可达的状态 }        // DFS/BFS，可记忆化
move(T, a)   = { δ(t, a) | t ∈ T }                       // T 中每个状态走 a
DFA.start    = ε-closure({NFA.start})
DFA.Accept   = { T | T ∩ NFA.accept ≠ ∅ }
worklist ← {start};  while worklist 非空:
    T = pop;  for a ∈ Σ:
        U = ε-closure(move(T,a));  if U 非空: 建边 T --a--> U; 若 U 是新集合则入队
```

**四个工程要点**

1. **状态用位集表示 + 哈希**：NFA 状态数 ≤ 数百时，`std::bitset<512>` 或两个 `uint64_t` 足够；DFA 集合表用 `unordered_map<bitset, int>` 去重，避免每次都线性比较。
2. **字母表压缩（强烈建议）**：不要真的对 256 个字符各建一列。先算**字符等价类**——若两个字符在所有 NFA 转移上的"响应"相同，就合并成一类（例如所有字母一类、所有数字一类、其余各自一类）。Σ 从 256 降到十几，DFA 表内存与前缀速度双赢，且能写进文档作为优化点。
3. **复杂度**：每个 DFA 状态做 |Σ| 次 move/closure，总代价 O(|NFA|·|Σ|·|DFA|)；最坏情况 DFA 状态数 **2^|NFA|**（这是正则语言的固有代价，不是实现 bug）。
4. **不可达/死状态**：BFS 天然只生成可达状态；"死状态"（无出边且非接受）可选保留以便错误定位。

### 4.4 算法三：DFA 最小化（等价状态法 / Hopcroft 划分）

**原理（Myhill–Nerode）**：两个状态 p、q **等价** ⟺ 对任意输入串 w，`δ(p,w)∈F ⟺ δ(q,w)∈F`。最小化 = 把等价状态合并。

**算法（划分细化，教材称"等价状态法"）**

```
1) 删除不可达状态（从 start 做 DFS）
2) 初始划分 P = { F, Q\F }                      // 接受态/非接受态必不等价
3) 重复直到稳定:
     对每个块 B ∈ P 与每个字符 a ∈ Σ:
         按 δ(x,a) 所属块号把 B 切成若干子块
     若所有块都切不动 → 停止
4) 每个块合并成一个状态，重建转移表与接受标记
```

- 朴素实现（Moore）O(|Q|²·|Σ|)；**Hopcroft** 用"待分割块队列 + 反向边"做到 O(|Q| log|Q|·|Σ|)，实现多约 40 行，值得做——文档里可以给出两者状态数相同、耗时对比的数据。
- **只合并不合并接受性不同**的状态（第 2 步已保证）。
- 产出的**报告**是加分项：`NFA 状态数 57 → DFA 21 → 最小 DFA 12（压缩 43%）`，答辩时是硬指标。

### 4.5 算法四：从 DFA 到可执行扫描器

| 方式 | 做法 | 优点 | 缺点 |
|---|---|---|---|
| **表驱动**（推荐默认） | `next[state][charClass]`、`accept[state]` 数组 + 循环 | 表可压缩、代码小、易验证 | 每次转移一次访存 |
| 直接编码（direct-coded） | 生成 `switch(state){case 0: switch(ch){...}}` | 无表访存，最快 | 代码膨胀，生成器要写代码打印器 |
| 表压缩（row displacement / 梳状向量） | 稀疏表压成 `base[]/check[]/next[]` | 内存可降 60%~80% | 实现与调试成本 |

**表驱动扫描器骨架（最长匹配 + 回退）**

```cpp
Token nextToken() {
  int state = dfaStart, lastAccept = -1; size_t lastPos = pos;
  while (state != DEAD && pos < src.size()) {
      if (accept[state] >= 0) { lastAccept = accept[state]; lastPos = pos; }  // 记最近接受点
      int cls = charClass[(unsigned char)src[pos]];
      state = next[state][cls]; ++pos;
  }
  if (accept[state] >= 0) { lastAccept = accept[state]; lastPos = pos; }
  if (lastAccept < 0) { /* 非法字符：报错 + 跳过 1 字节 */ }
  pos = lastPos;                       // 回退到最长匹配位置
  string lexeme = src.substr(startPos, lastPos - startPos);
  return makeToken(ruleIdOf(lastAccept), lexeme, line, col);
}
```

**关键字处理**：`IDENT` 规则命中后查关键字表（`unordered_map` 或完美哈希），命中则改 token 类型。好处：不必让关键字进入 DFA 状态，规则文件更干净；坏处：多一次哈希——本规模可忽略。

### 4.6 错误处理（词法级）

| 错误 | 检测 | 恢复 |
|---|---|---|
| 非法字符（如 `@`） | DFA 进入 DEAD 且无接受点 | 报 `E1001`，跳过一个字节继续 |
| 未闭合注释（若支持） | 扫到 EOF 仍在注释态 | 报 `E1002`，到行尾/文件尾结束 |
| 数字溢出 | 转 `int` 时检查 | 报 `W1003` 并按 0 处理（或截断） |
| 非法 UTF-8 / 中文标识符 | 字节 > 127 出现在标识符首部 | 报 `E1004`（mini-C 标识符限定 ASCII） |

**要求**：词法错误**不能中断**编译——至少产出 `ERROR` token 或跳过，让语法分析继续，这样一次运行能报多个错误（答辩演示"一次报 3 个错"很抓分）。

### 4.7 复杂度与陷阱

- 扫描：**O(n)**（每个字符一次转移，回退最多一次，均摊仍线性）。
- 建表：O(|RE|) 构造 NFA；O(2^|NFA|) 最坏 DFA；O(|Q|log|Q|) 最小化。
- 陷阱 1：**忘记回退**导致 `<=` 被切成 `<`，或 `intx` 被切成 `int` + `x`（最常见 bug）。
- 陷阱 2：ε-closure 里用递归导致深 RE 爆栈（RE 嵌套深时用显式栈）。
- 陷阱 3：字符类用 `char`（有符号）当下标，遇到中文注释字节变负数越界——统一 `unsigned char` 强转。
- 陷阱 4：生成器的规则文件里空格/制表符被当成分隔符吞掉，导致 WS 规则缺失 → 死循环。**生成器必须校验：每条规则都非空、能终止**。

### 4.8 自检：语言等价性测试（低成本高质量）

1. **随机串差分**：对每个 RE，生成 Σ 上的随机串（长度 0..8，每类 200 条），分别喂给 `RE→NFA→DFA` 全链路的匹配器与语言自带的正则库（Python `re`），断言结果一致。
2. **最小化正确性**：最小化前后 DFA 对同一批随机串接受性一致；再验证"任意两状态可区分"（对每对状态做 BFS 找区分串），失败即说明划分未收敛。
3. **最长匹配回归**：把 `<=`、`==`、`!=`、`>=` 与 `intx`、`if1` 等**边界词**固化成黄金用例。

这三条写在文档"系统测试"章里，比"我跑通了一个程序"有说服力得多，且实现成本不到一天。

---

## 5. 语法分析器生成器（Parser Generator）

### 5.1 文法预处理（LL 路线必做，LR 路线可只做诊断）

PDF 附录文法**是带左递归、带 FIRST/FIRST 冲突、带悬空 else 的文法**，直接喂给分析表构造必然冲突。预处理流水线：

```
读入 CFG → ① 消除不可达/不可推导符号 → ② 消除左递归 → ③ 提取左公因子 → ④ 二义性改写（悬空 else）
         → ⑤ 计算 FIRST/FOLLOW → ⑥ 构造分析表 → ⑦ 报告残余冲突
```

**① 左递归消除**（通用形式）

```
A → Aα1 | Aα2 | β1 | β2
⇒ A  → β1 A' | β2 A'
   A' → α1 A' | α2 A' | ε
```

对本文法（消去 `S→Program` 冗余后）：

```
AddExpr → Term AddExpr'
AddExpr'→ + Term AddExpr' | - Term AddExpr' | ε
Term    → Factor Term'
Term'   → * Factor Term' | / Factor Term' | ε
```

> **必须注意的语义陷阱**：消除左递归后推导变**右结合**，若语义动作照抄语法形状，`a-b-c` 会算成 `a-(b-c)`。**正确做法**是让语义动作"向左折叠"——在递归下降代码里用 while 循环累积左操作数：
> ```cpp
> Node* parseAdd() { Node* l = parseTerm();
>   while (peek is '+' or '-') { Tok op=eat(); Node* r=parseTerm(); l = binary(op,l,r); }
>   return l; }   // 得到 ((a-b)-c)，保持左结合
> ```

**② 提取左公因子**（解决 `VarDecl` 的 FIRST/FIRST 冲突）

```
VarDecl → int IDENT ;            ┐
VarDecl → int IDENT = Expr ;     ┘ ⇒ VarDecl → int IDENT VarDecl'
                                      VarDecl'→ ; | = Expr ;
```

**③ 悬空 else（本作业最经典的二义性）**

原文法 `IfStmt → if (E) S` 与 `if (E) S else S` 下，`if(a) if(b) x=1; else y=2;` 有两种派生：else 归内层或外层。PDF 备注 (3) 已规定"else 与最近的未匹配 if 配对"，即**取内层**。三种落地方式：

| 路线 | 做法 | 结果 |
|---|---|---|
| LL（教材改写） | 引入 `MatchedStmt`/`UnmatchedStmt` 消二义 | 语言唯一化，但仍**不是 LL(1)**（两者 FIRST 均含 `if`） |
| LL（实用写法） | `Stmt → if ( E ) Stmt ElsePart \| 其他语句`，`ElsePart → else Stmt \| ε` | 在 `else` 上出现 FIRST/FOLLOW 冲突 → **规定"优先选 `else Stmt`"**（等价于 LR 的移进优先），语义=就近匹配 |
| LR | 表构造时在 `else` 上产生**移进-归约冲突** | 冲突消解策略"**移进优先**"，自动得到就近匹配，与 PDF 备注一致 |

**答辩一句话**：*"悬空 else 在 LL 里是冲突消解策略，在 LR 里是移进优先——两者语义等价，都实现 PDF 备注 (3)。"*

**④ 预处理后的 LL(1) 文法（可直接写进文档附录）**

```
Program       → StatementList
StatementList → Statement StatementList | ε
Statement     → VarDecl | AssignStmt | IfStmt | WhileStmt | ReadStmt | WriteStmt | CompoundStmt
VarDecl       → int IDENT VarDecl'
VarDecl'      → ; | = Expr ;
AssignStmt    → IDENT = Expr ;
CompoundStmt  → { StatementList }
IfStmt        → if ( Expr ) Statement ElsePart
ElsePart      → else Statement | ε
WhileStmt     → while ( Expr ) Statement
ReadStmt      → read ( IDENT ) ;
WriteStmt     → write ( Expr ) ;
Expr          → RelExpr
RelExpr       → AddExpr RelExpr'
RelExpr'      → < AddExpr | > AddExpr | == AddExpr | != AddExpr | <= AddExpr | >= AddExpr | ε
AddExpr       → Term AddExpr'
AddExpr'      → + Term AddExpr' | - Term AddExpr' | ε
Term          → Factor Term'
Term'         → * Factor Term' | / Factor Term' | ε
Factor        → IDENT | NUMBER | ( Expr )
```

> `RelExpr → AddExpr RelExpr'` 与原文法等价且**天然禁止连续比较**（`a<b<c` 在解析出 `a<b` 后遇到 `<` 无处可去 → 报错），正好对应 PDF 备注 (2)。

### 5.2 LL(1) 路线：FIRST / FOLLOW / 预测分析表

**FIRST 与 FOLLOW（不动点迭代）**

```
FIRST(a)   = {a}                                    // 终结符
FIRST(A)  ⊇ FIRST(X1) 若 X1 可空则并入 FIRST(X2)... // 产生式 A → X1X2...Xn
FOLLOW(S) ⊇ { $ }                                   // 起始符
FOLLOW(B) ⊇ FIRST(β)\{ε}，A → αBβ
FOLLOW(B) ⊇ FOLLOW(A)，A → αB 或 A → αBβ 且 β 可空
```

实现：`map<NonTerm, BitSet<Term>>`，反复遍历全部产生式直到某轮无变化；产生式 < 40 条时毫秒级收敛。

**建表规则**（冲突即报错）

```
对每条 A → α：
  ∀ a ∈ FIRST(α)\{ε}:  M[A][a] = A→α
  若 ε ∈ FIRST(α):     ∀ b ∈ FOLLOW(A):  M[A][b] = A→α
表项已被占用 → 报告 FIRST/FIRST 或 FIRST/FOLLOW 冲突 + 冲突产生式对
```

**冲突报告要"能定位"**：给出冲突符号 `a`、两条产生式，并**用 BFS 生成一条最短反例串**（`a` 后接两条产生式都能推出的后缀）。这是很便宜的原创性亮点：老师问"你的生成器冲突时怎么办"，你直接给出反例串。

**驱动代码生成**：两种输出形态
- **表驱动**：输出 `int M[NT][T]` 数组 + 通用驱动（栈 + 查表），生成器不用写代码打印器；
- **递归下降（推荐用于演示）**：按每个非终结符输出一个函数，内部 `switch(peek)` 选产生式，直观、可断点调试、错误信息好写。表驱动与递归下降在语义上等价，建议**都实现**（切换开关），演示时对比"同一表、两种执行形态"。

### 5.3 LR 路线：LR(0) 项集族 → SLR / LR(1) / LALR(1)

**核心概念**

| 概念 | 定义 | 实现 |
|---|---|---|
| 增广文法 | 加 `S' → S`，使接受动作唯一 | 读入时自动加 |
| 项目（item） | 产生式 + 圆点位置，`A → α·β` | `{prodId, dot}` |
| closure(I) | `A→α·Bβ` 且 `B→γ` ⇒ 加入 `B→·γ` | 工作栈，反复直到不动 |
| goto(I, X) | `closure({A→αX·β})` | 对 I 中所有点前为 X 的项目 |
| 项集族 | start = closure({S'→·S})，BFS 展开 | 状态号 = 项集编号 |

**建表**

```
ACTION[I, a] = shift  goto(I,a)   若 A→α·aβ ∈ I
           = reduce A→β          若 A→α· ∈ I 且 a ∈ FOLLOW(A)      （SLR）
                                 且 a ∈ LR(1) 项目的展望符集          （LR(1)/LALR）
           = accept              若 S'→S· ∈ I 且 a = $
GOTO[I, A]  = goto(I, A)
```

**三条路线怎么选**

| 版本 | 展望符来源 | 能力 | 本项目适用性 |
|---|---|---|---|
| LR(0) | 无 | 太弱，表达式文法就冲突 | 仅作教学演示 |
| **SLR(1)** | `FOLLOW(A)`（粗，全局） | 对 mini-C 除悬空 else 外够用 | 实现最短，**推荐保底** |
| LR(1) | 每个项目独立展望符 | 最强，状态数可能翻倍 | 表大、合并前状态多 |
| **LALR(1)** | 合并同 core 状态，展望符取并 | 能力接近 LR(1)、表与 SLR 同量级 | **推荐主力**（工业标准，yacc/bison 同款） |

LALR 关键实现：状态先用 `core`（项目集去掉展望符）做哈希桶，同 core 的状态合并 → 展望符集**求并**，重建 ACTION；可能引入新的**归约-归约**冲突，必须在建表时检查并报告（教材经典反例 `S→aAd | bBd | aBe | bAe` 可写进单测）。

**LR 驱动骨架（含语义动作）**

```cpp
stack<int> states{0}; vector<Value> vals;
loop:
  s = states.top(); a = peek();
  act = ACTION[s][a];
  if (act == SHIFT) { states.push(act.next); vals.push(lexVal()); advance(); }
  else if (act is REDUCE k) {
      auto& p = prods[k];                              // A → β
      Value v = semanticAction[k](vals 顶部 |β| 个);    // ← 建 AST 节点就在这一步
      pop |β| states & vals;  states.push(GOTO[states.top()][p.lhs]);  vals.push(v);
  }
  else if (act == ACCEPT) return vals.top();
  else errorRecover();
```

**语义动作 = 归约时建树**：`semanticAction[k]` 从值栈取 |β| 个子节点，按产生式构造 AST 节点（例如 `A → A + T` ⇒ `Binary(ADD, $1, $3)`）。这就是"语法分析器生成器"与"编译器前端"的接缝——生成器把动作表的骨架生成出来，用户只填动作。

### 5.4 冲突与消解（写进文档的"策略表"）

| 冲突 | 出现位置（本项目） | 消解策略 | 依据 |
|---|---|---|---|
| FIRST/FIRST | `VarDecl` 两个候选 | 提取左公因子 | 消除歧义，不改变语言 |
| FIRST/FOLLOW | `ElsePart → else Stmt \| ε` | **优先非 ε 产生式** | PDF 备注 (3)：else 就近 |
| 移进-归约 | 悬空 else（LR 的 `else` 上） | **移进优先**（并记一条 warning 说明） | 与上一条语义等价 |
| 移进-归约 | 表达式歧义文法（若改用 `E→E+E`） | 声明优先级 + 结合性：`*` > `+`，均左结合 | 等价于原分层文法 |
| 归约-归约 | 一般不会出现；若出现必是文法缺陷 | **报错，不猜** | 猜错会静默改变语义 |

> 生成器要区分两类冲突：**可安全消解的**（打印消解策略说明），与**必须报错的**（直接失败，绝不猜测）。并在 `--verbose` 下打印冲突计数——这是"完备性/原创性"的体现。

### 5.5 语义动作与 AST 设计

```cpp
// 建议的节点种类（够覆盖 PDF 五类语句）
Expr  : Num, Var, Binary(op), Unary(op)            // Unary 为扩展
Stmt  : VarDecl(name, init?), Assign(name, expr),
        If(cond, then, else?), While(cond, body),
        Read(name), Write(expr), Block(stmtList)
Node  : kind, line, col, type(int), children...
```

三条设计约定：
1. **每个节点带源码位置**（行、列），错误信息才能精确到 `第 7 行第 12 列`；
2. **AST 不含文法变换痕迹**（消除左递归产生的 `AddExpr'` 节点不出现在 AST 里），否则 IR 生成与可视化会被污染；
3. 提供 `toDot()` 与 `toJson()` 两种导出，前者给 Graphviz，后者给 Web 前端（见 9.2）。

### 5.6 错误恢复（语法级）

| 路线 | 方法 | 效果 |
|---|---|---|
| LL(1) | **恐慌模式**：遇错跳到 `FOLLOW(A)` 中的 token；或用**同步集**（FIRST∪FOLLOW）丢弃 token 直到能继续 | 每个语句至少报 1 个错，跨语句不连锁 |
| LR | 错误表项：弹栈直到某状态对 `error` 可移进，丢弃输入直到同步 token，再弹栈继续 | 与 yacc 的 `error` 机制同思路 |
| 通用 | `maxErrors` 上限 + 错误码 + 恢复后"跳过整条语句" | 避免错误雪崩 |

**测试要求**：至少 10 个错误用例（缺分号、括号不配对、`if` 缺条件、`else` 悬空、未声明变量、非法 token），断言**错误码 + 行号**，而不是只断言"报错了"。

### 5.7 LL vs LR 选型建议（本作业）

| 维度 | LL(1) 递归下降 | LALR(1) 表驱动 |
|---|---|---|
| 实现工作量 | 小（不用项集族），但**必须做文法改造** | 中（项集族 + 表构造 + 驱动） |
| 直观性/可调试 | 高，代码即文法 | 低，需要"状态图"辅助 |
| 文法能力 | 弱（左递归、左公因子都不行） | 强（原文法可直接用） |
| 错误定位 | 好（在产生式入口就知道期望什么） | 一般（错误项需恢复机制） |
| 与 PDF 原文法契合 | 需改写（改写本身可以当亮点讲） | **直接可用**（左递归、优先级都是天然友好） |
| 风险 | 悬空 else 需人工策略 | 冲突消解策略需讲清楚 |

**建议**：**主力 LALR(1)**（与 PDF 原文法最贴合、实现通用、能吹"和 bison 同款算法"）；**LL(1) 作为第二条路线或备选**（若时间不足，LL 更快出可运行版本）。**两者都做**是最强形态：同一个生成器 `--parser=ll|lalr` 切换，表结构统一抽象，工作量只多 30%。

### 5.8 复杂度与陷阱

- 项集族规模最坏指数级，但 mini-C（~40 产生式）LALR 状态数通常 < 80；建表毫秒级。
- 陷阱 1：**项目集合相等判断**要按 `(prodId, dot[, lookahead])` 排序后比较/哈希，别用指针。
- 陷阱 2：**ε 产生式归约**（`StatementList → ε`）在 FOLLOW 驱动下会在很多状态触发 reduce，容易与 shift 撞车——先做 FOLLOW 再建表，别手写"特判"。
- 陷阱 3：**归约顺序**（右部长度）与值栈弹出必须严格一致，否则 AST 错位（表现为"树突然歪了"）。
- 陷阱 4：LR 语义动作在归约时执行，**空产生式也必须给动作**（返回 `nullptr`/空列表），否则值栈偏移。
- 陷阱 5：`read`/`write` 是关键字+括号，若词法把 `read` 识别为 IDENT，语法分析会把它当赋值语句——关键字表必须在词法层生效。

---

## 6. 语义分析（mini-C 的"薄"一层）

mini-C 无函数、无数组、类型只有 `int`，语义分析主要是**名字解析 + 少量静态检查**，但这一层是"完备性"最容易加分的地方。

**符号表设计**（单文件、可选块作用域）

```cpp
struct Symbol { string name; int line; bool initialized; int type; };
// 单层：unordered_map<string, Symbol>
// 支持块作用域：vector<unordered_map<string,Symbol>> scopes; 进入 { 压栈，离开 } 弹栈
```

| 检查 | 错误码 | 级别 |
|---|---|---|
| 变量重复定义（同一作用域） | E2001 | error |
| 使用未声明变量（含 `read(x)`、`write(x)` 中的 x） | E2002 | error |
| `read` 参数必须是已声明标识符 | E2003 | error |
| 使用前未赋值 | W2001 | warning（顺序近似：按语句顺序记录赋值） |
| 除零（常量折叠时发现 `x / 0`） | W2002 | warning |
| 未使用变量 | W2003 | warning（可选） |

**取舍说明（写进文档，避免被问倒）**：PDF 未规定块作用域。若实现单层符号表，需在文档中明确"mini-C 变量全局唯一，同名重复声明报错"；若实现块作用域，则是**加分项**（能演示 `{ int x; } { int x; }` 合法），但要注意 `while` 体内的声明在第二次迭代时重复定义的问题（作用域在块入口创建、块出口销毁即可）。

---

## 7. 中间代码生成

PDF 给两条路线【PDF·要求】：**三地址代码** 或 **LLVM IR**（参考 LLVM 8 Kaleidoscope 教程 `LangImpl03`）。两者共用 AST 与语义层，**增量成本很小，建议都做**：TAC 体现原理，LLVM IR 拿到真实机器码。

### 7.1 中间表示对比

| IR | 形态 | 优点 | 缺点 | 本项目定位 |
|---|---|---|---|---|
| 三元式 | `(op, a, b)`，结果用序号引用 | 紧凑 | 重排/优化时序号会变，改动困难 | 不推荐 |
| 四元式（推荐） | `(op, a1, a2, result)` | 结果有显式名字，便于重排、回填、优化 | 略冗余 | **TAC 主线** |
| 间接三元式 | 三元式 + 执行顺序表 | 兼顾紧凑与可重排 | 实现复杂 | 不需要 |
| SSA | 每个变量只赋值一次 + φ | 优化友好（常量传播/稀疏分析） | 需要 φ 与支配边界算法 | 由 LLVM 的 `mem2reg` 自动获得 |
| LLVM IR | 类型化、SSA、显式块 | 工业级后端、免费优化、真机器码 | 语法繁琐、需理解类型系统 | **第二路线/加分** |

### 7.2 表达式翻译（语法制导，边遍历边发码）

```
genExpr(Binary(op,l,r)):  a=genExpr(l); b=genExpr(r); t=newTemp(); emit(op,a,b,t); return t
genExpr(Num(n)):          return n            // 常量可直接进操作数
genExpr(Var(x)):          return x
```

`a = b + c * d` ⇒

```
t1 = c * d
t2 = b + t1
a  = t2
```

两条约定：
- **临时变量与用户变量分命名空间**：`t1,t2...` 不与用户标识符冲突（用户不能以 `t` + 数字 命名？更稳的做法：临时名用 `%t1` 或 `$t1`）。
- **常量折叠可以放在这里**（先做最小版）：`Num/Num` 直接算，且 `x*1`、`x+0` 化简——第 8 章再系统化。

### 7.3 控制流翻译：标号法 vs 回填

**方式 A：标号法（AST 已完整，推荐入门）**

```cpp
void genStmt(Node* s) {
  switch (s->kind) {
    case IF:
      int L1 = newLabel(), L2 = newLabel();
      string c = genCond(s->cond);              // 条件值 t
      emit("ifFalse", c, "", "goto L"+L1);
      genStmt(s->then);
      if (s->els) { emit("goto","","","goto L"+L2); }
      emitLabel(L1); if (s->els) { genStmt(s->els); emitLabel(L2); }
      break;
    case WHILE:
      int Lb = newLabel(), Le = newLabel();
      emitLabel(Lb);
      string c2 = genCond(s->cond);
      emit("ifFalse", c2, "", "goto L"+Le);
      genStmt(s->body); emit("goto","","","goto L"+Lb); emitLabel(Le);
      break;
  }
}
```

**方式 B：回填 backpatching（原创性/深度加分）**

单遍生成时跳转目标还不知道，于是先发**空目标跳转**，把它的位置挂到"链"上，等目标确定后统一回填：

```
makelist(i)      → 返回只含 i 的链
merge(p1,p2)     → 链接两条链
backpatch(p, t)  → 把链上所有指令的目标字段填成 t
```

布尔表达式短路求值（为扩展 `&&`/`||` 准备）：

```
E → E1 || E2 :  E.truelist = merge(E1.truelist, E2.truelist)
                E.falselist = E2.falselist;  backpatch(E1.falselist, E2.codeStart)
E → E1 && E2 :  E.truelist = E1.truelist;  backpatch(E1.truelist, E2.codeStart)
                E.falselist = merge(E1.falselist, E2.falselist)
```

> mini-C 没有 `&& || !`，但**讲清楚回填**能证明你懂"单遍翻译"的核心难点；若把逻辑运算作为扩展语法实现（`RelExpr → RelExpr && RelExpr`，短路 + 回填），是很好的加分演示。

**示例：`samples/demo.mc` 的 TAC 输出**（覆盖五类语句）

```
        read  n             (read,  n,  -,  -)
        sum = 0
        i   = 1
L1:     t1 = i <= n
        ifFalse t1 goto L3
        t2 = sum + i
        sum = t2
        t3 = i + 1
        i = t3
        goto L1
L3:     t4 = sum > 100
        ifFalse t4 goto L5
        write sum
        goto L6
L5:     t5 = 0 - sum
        write t5
L6:
```

（`0 - sum` 是因为文法**没有一元负号**——见 1.3，可作为扩展点写进"后续工作"。）

### 7.4 LLVM IR 路线：映射表 + 可运行样例

**映射规则**

| mini-C 构造 | LLVM IR |
|---|---|
| `int x;` | `%x = alloca i32` |
| `x = e;` | `store i32 <e>, i32* %x` |
| 读取 x | `%v = load i32, i32* %x` |
| `a + b` | `%t = add i32 %a, %b`（`sub/mul/sdiv`） |
| `a < b`（作条件） | `%c = icmp slt i32 %a, %b`（`sgt/sle/sge/eq/ne`） |
| `if` | `br i1 %c, label %then, label %else` + 基本块 + `br label %end` |
| `while` | `br label %cond; cond: ... br i1 %c, label %body, label %end` |
| `read(x)` | `call i32 (i8*, ...) @__isoc99_scanf(i8* getelementptr(...), i32* %x)`（Windows/MSVC 下是 `scanf`） |
| `write(e)` | `call i32 (i8*, ...) @printf(i8* getelementptr(...), i32 %e)` |

**样例（节选自 demo.mc，省略重复块）**

```llvm
@.fmt_out = private unnamed_addr constant [4 x i8] c"%d\0A\00"
@.fmt_in  = private unnamed_addr constant [3 x i8] c"%d\00"
declare i32 @printf(i8*, ...)
declare i32 @__isoc99_scanf(i8*, ...)

define i32 @main() {
entry:
  %n = alloca i32
  %sum = alloca i32
  %i = alloca i32
  %r = call i32 (i8*, ...) @__isoc99_scanf(i8* getelementptr inbounds ([3 x i8], [3 x i8]* @.fmt_in, i32 0, i32 0), i32* %n)
  store i32 0, i32* %sum
  store i32 1, i32* %i
  br label %while.cond

while.cond:
  %i1 = load i32, i32* %i
  %n1 = load i32, i32* %n
  %cmp = icmp sle i32 %i1, %n1
  br i1 %cmp, label %while.body, label %while.end

while.body:
  %s1 = load i32, i32* %sum
  %i2 = load i32, i32* %i
  %add = add i32 %s1, %i2
  store i32 %add, i32* %sum
  %i3 = load i32, i32* %i
  %inc = add i32 %i3, 1
  store i32 %inc, i32* %i
  br label %while.cond

while.end:
  ret i32 0
}
```

**关键决策**：用 `alloca + load/store` 的"内存式"写法而不是手写 φ 节点（SSA）。理由：**正确性优先**，再让 `opt -passes=mem2reg` 把内存式 IR 提升为 SSA——这正好是"优化"章的自然素材，答辩时能讲"我们的 IR 生成器不做 SSA 构造，把 SSA 交给成熟的 mem2reg pass"。

**工具链命令**

```bash
# 1) 直接解释执行
lli demo.ll                              # 或 lli -entry-function=main
# 2) 生成可执行文件（Linux/macOS）
clang demo.ll -o demo && ./demo
# 3) 落地优化再生成机器码
opt -passes=mem2reg,instcombine,dce -S demo.ll -o demo.opt.ll
llc -O2 demo.opt.ll -o demo.s
# 4) 对比：优化前后 IR 的行数/指令数（答辩数据）
```

> Windows：用 LLVM 官方预编译包（含 `clang.exe/opt.exe/llc.exe/lli.exe`），并注意 `scanf` 符号名差异（见上表）；`alloca` 在入口块是安全的。

### 7.5 两条路线怎么选/怎么组合

| | TAC（四元式） | LLVM IR |
|---|---|---|
| 体现课程原理 | 强（三地址码/回填/基本块） | 中（更多是"会用工具"） |
| 工作量 | 中（自己写发射器 + 可选解释器验证） | 中（写发射器 + 字符串格式化） |
| 可验证性 | 需自写 TAC 解释器或打印检查 | `lli` 直接跑，结果可见 |
| 加分点 | 可写 TAC 优化（常量折叠/CSE） | 可接真优化与真机器码 |
| 风险 | 语义/跳转易错 | 类型与符号名易错、环境依赖 |

**建议路线**：`AST → TAC` 作为**第一里程碑**（保证"中间代码"要求达标，且有可解释执行的验证闭环）；`AST → LLVM IR` 作为**第二里程碑**（用 `lli` 端到端验证语义，再用 `opt/llc` 展示优化与机器码）。两条路线通过 `--ir=tac|llvm` 切换，共用语义层。

---
## 8. 优化与目标代码生成（可选加分项）

PDF 把这一块列为"可选"，评分为"功能实现的完备性/原创性"。**投入产出比最高的做法：不做自研后端，但把"优化"作为可演示的量化对比**。

### 8.1 局部优化（在 TAC 上做，肉眼可见）

| 优化 | 规则 | 例子 |
|---|---|---|
| 常量折叠 | 两操作数均为常量 → 直接算 | `t1 = 2 * 3` ⇒ `t1 = 6` |
| 常量传播 | 变量已知常量 → 代入 | `x = 5; y = x + 1` ⇒ `y = 6` |
| 代数化简 | `x+0`、`x*1`、`x-0`、`x/1`、`x*0` | `t = x * 1` ⇒ `t = x` |
| 公共子表达式消除（CSE） | 相同 `(op,a1,a2)` 复用结果 | `t1=a+b; t2=a+b` ⇒ `t2=t1` |
| 复写传播 | `t = x` 后把 t 的用处换成 x | 减少临时量 |
| 死代码消除（DCE） | 结果从未被使用的赋值删除 | `t9 = ...` 无引用 ⇒ 删 |
| 强度削弱 | `x*2` ⇒ `x+x`；`x/2` ⇒ 移位（有符号需修正） | 后端常见 |

**实现建议**：基本块内做"局部值编号（local value numbering）+ 常量表 + 引用计数"，约 150~250 行，收益直观：

```
优化前                       优化后
t1 = 2 * 3                   x = 6
x  = t1                      y = 7
t2 = x + 1                   z = 1
y  = t2
t3 = 6
z  = t3
```

### 8.2 基本块与流图

- **首指令（leader）**：第一条指令、跳转目标、跳转的下一条。
- 由 leader 切出基本块，块间连边得**控制流图 CFG**。
- **DAG / 值编号**：块内表达式按"运算符 + 操作数值编号"建 DAG，同值节点合并——这就是 CSE 与 DCE 的统一实现。
- 答辩可以说："我们把 TAC 切成基本块 → 块内 DAG → 常量表 → 死代码删除，形成一条可观测的优化流水线，`--dump-cfg` 可出图。"

### 8.3 数据流分析框架（如果要做"全局"优化）

统一形式：`OUT[B] = gen_B ∪ (IN[B] − kill_B)`，沿 CFG 迭代到不动点。

| 分析 | 方向 | 交汇 | 用途 |
|---|---|---|---|
| 到达定值 | 前向 | 并 ∪ | 常量传播、复写传播、未初始化检测 |
| 活跃变量 | 后向 | 并 ∪ | 死代码消除、寄存器分配 |
| 可用表达式 | 前向 | 交 ∩ | 全局 CSE |
| 支配关系 | — | — | SSA 构造、循环识别 |

- 迭代算法复杂度 O(结点数 × 格高度)，本规模（< 500 条 TAC）毫秒级；用 worklist 比全表扫描快数倍。
- 支配树用 **Cooper-Harvey-Kennedy** 迭代法（20 行），比 Lengauer-Tarjan 好实现得多，够用。

### 8.4 直接复用 LLVM 的优化（最省力的加分）

```bash
opt -passes='mem2reg,instcombine,simplifycfg,gvn,dce' -S in.ll -o out.ll   # 指定 pass
clang -O2 out.ll -o prog                                                   # 或整体 -O2
```

可量化的答辩数据：**优化前后 IR 指令数、基本块数、`alloca` 数量、运行时间**（写一个小循环跑 1e7 次即可测出差异）。

### 8.5 目标代码生成（了解级，不必自研）

| 环节 | 经典算法 | 本项目做法 |
|---|---|---|
| 指令选择 | 树覆盖（tree tiling）/ 动态规划 | 交给 `llc` |
| 寄存器分配 | 图着色（Chaitin-Briggs）、线性扫描 | 交给 `llc`（可讲清原理） |
| 指令调度 | 表调度 | 交给 LLVM |
| 调用约定/栈帧 | ABI | 交给 LLVM |

**答辩话术**：*"我们实现了前端的两个生成器与中间代码生成，后端通过 LLVM 获得工业级优化和机器码——这让我们能把精力放在课程核心（自动机与 LR 构造），而不是重写一个后端。"* 若老师追问寄存器分配，能说出"图着色：冲突图 + 简化/溢出/着色三步"即可。

---

## 9. 工程实践：测试、可视化、性能

### 9.1 测试金字塔（对 40% 功能分最直接的保护）

| 层级 | 内容 | 数量 | 断言对象 |
|---|---|---|---|
| 单元 | Thompson（RE→NFA 状态数/语言）、子集构造（DFA 接受性）、最小化（前后等价 + 最小性）、FIRST/FOLLOW、LR 项集（与手工推演对照）、回填链 | 30+ | 结构 + 性质 |
| 集成（黄金文件） | `tests/cases/*.mc` → 期望 `*.tokens`、`*.ast`、`*.tac` | 20+ | 文本逐行/结构化 diff |
| 错误用例 | 语法/词法/语义错误各若干，断言**错误码 + 行列号** | 15+ | 诊断列表 |
| 端到端 | 编译 → `lli`/TAC 解释器 → 对比期望输出 | 10+ | stdout |
| 差分测试 | 同一 `demo.mc` 用 `gcc` 编译运行，比对 stdout | 5+ | Program output |
| 模糊测试 | **文法驱动随机生成**合法程序（递归按产生式生成），断言"不崩、不超时、语义自洽" | 持续 | 稳定性 |

三条提升可信度的做法：
1. **生成器自测**：把 `specs/mini-c.lex` 的每条 RE 与 Python `re` 差分（见 4.8）；
2. **不变量断言**：`最小化后状态数 ≤ DFA 状态数`、`LL 表无冲突`、`每个 AST 节点位置合法`；
3. **覆盖率**：`llvm-cov`/`coverage.py` 生成报告，目标行覆盖 ≥ 80%，贴进文档。

### 9.2 可视化（PDF 明确要求 AST 可视化）

| 对象 | 输出 | 工具 |
|---|---|---|
| NFA / DFA / 最小 DFA | DOT → SVG/PNG | Graphviz `dot -Tsvg` |
| AST | 交互式树（折叠、悬停显示行列/类型） | Web 前端（d3/React）或 DOT |
| LR 项集族（状态图） | 每个状态列出项目，边上标符号 | DOT，答辩杀手锏 |
| TAC / CFG / 优化前后 IR diff | 并排高亮新增删除 | 简单 HTML 双栏 |

**推荐架构**：编译器加 `--emit-json`，`webviz/` 单页读取 JSON 渲染——**零后端、可离线、可打包成单文件 HTML 交作业**。答辩时"输入源程序 → 点一下 → AST 图展开"的体验远胜静态截图。

### 9.3 CI 与性能预算

```yaml
# .github/workflows/ci.yml（示意）
on: [push, pull_request]
jobs:
  build-test:
    steps:
      - uses: actions/checkout@v4
      - run: cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
      - run: ctest --test-dir build --output-on-failure
      - run: python tests/run_golden.py
      - run: bash tests/diff_vs_gcc.sh
```

性能预算（写进 README，答辩可引用）：编译 1000 行 mini-C < 50 ms；DFA 构表 < 100 ms；LALR 建表 < 200 ms；内存 < 64 MB。

---

## 10. 团队分工、Git 过程管理与答辩

### 10.1 4 人分工（对应 PDF 的 5 项考核）

| 角色 | 主责模块 | 产出 | 对应考核 |
|---|---|---|---|
| A 词法负责人 | `lexgen`（RE 解析、Thompson、子集构造、最小化、表压缩、扫描器生成） | `lexer` 生成器 + 单测 + NFA/DFA 图 | a 算法、b 实现 |
| B 语法负责人 | `parsegen`（预处理、FIRST/FOLLOW、LR 项集、LALR 合并、冲突消解、表生成） | `parser` 生成器 + 冲突报告 + 状态图 | a 算法、b 实现 |
| C 语义与 IR | 符号表、检查、TAC 发射 + 回填、LLVM IR 发射、优化 | 端到端可编译 + IR 对比数据 | b 实现、c 工具使用 |
| D 驱动/前端/质量 | CLI 驱动、`--dump-*`、`webviz`、测试体系、CI、文档与 PPT | 可演示产品 + 文档 | b/c/d 文档与协作 |

规则：**每人对自己的模块写单测、写文档段落**；跨模块接口（token/AST/诊断 JSON）由 D 统一维护并冻结版本；每周一次 30 分钟站会 + 一次合并评审。

### 10.2 Git 过程管理（15% 分值，几乎全靠"痕迹"）

| PDF 要求 | 具体动作 | 截图位置 |
|---|---|---|
| a. 贡献者统计 | 每人独立 GitHub 账号提交，避免"一台电脑一个账号" | Insights → Contributors |
| b. Commit 历史 | **Conventional Commits**：`feat(lexgen): 实现 Thompson 构造`、`fix(parsegen): 修正悬空 else 冲突消解`、`test: 增加 8 个错误用例`、`docs:`；粒度小、说明有信息量 | Commits 列表 + 每周节奏 |
| c. Issues/看板 | 每个模块拆 Issue（含验收标准），标签 `lexgen/parsegen/ir/test/docs`，里程碑 M1-M5；用 Projects 看板列 To Do/Doing/Done | Issues + Kanban |
| d. PR/MR 评审 | 分支 `feat/xxx` → PR（附截图/测试结果）→ 至少 1 人 review（提意见并被修改）→ squash merge | PR 页面 + review 评论 |

**分支模型**：`main`（可发布）+ `feat/*`（< 3 天）+ `fix/*`；保护 main，禁止直接 push；PR 模板要求"改了什么 / 怎么测的 / 截图"。

### 10.3 答辩脚本（10 分钟演讲 + 5 分钟问答）

| 时间 | 内容 | 屏幕 |
|---|---|---|
| 0:00-0:40 | 一句话目标 + 团队分工 | 架构图 |
| 0:40-2:30 | **词法生成器**：输入 `.lex` → NFA 图 → DFA → 最小化（状态数 57→21→12）→ 扫描 demo 输出 token 流 | 终端 + SVG 图 |
| 2:30-5:00 | **语法生成器**：文法冲突报告（含反例串）→ 消除左递归/左公因子 → LALR 状态图 → 分析表 → AST 图 | 表 + 图 |
| 5:00-6:30 | **端到端 demo**：`demo.mc`（声明/赋值/if/while/read/write）→ token → AST → TAC → 运行结果 | 一条命令跑完 |
| 6:30-7:40 | **LLVM 路线**：`.ll` → `lli` 结果 → `opt -O2` 前后对比 | 对比数据 |
| 7:40-8:30 | 错误处理演示：故意写错 3 处 → 一次性报 3 条带行列号的诊断 | 终端 |
| 8:30-9:20 | 过程管理：Contributors/Commit/Issue/PR 截图 + 里程碑 | 截图 |
| 9:20-10:00 | GenAI 使用说明 + 不足与后续（一元负号、`&&`/`\|\|`、数组与函数） | 一页 |

**问答准备（15 问，背答案而不是背稿）**

1. **为什么不用 flex/bison？** 任务要求是实现**生成器**，flex/bison 只是我们的对照 oracle 与文法调试工具，最终产物由自研生成器生成。
2. **子集构造为什么最坏指数？** DFA 状态是 NFA 状态集合，不同集合最多 2^n 个；语言族 `(0|1)*1(0|1)^{n-1}` 可迫使 DFA 有 2^n 个状态。
3. **最小化为什么等价？** 合并的都是 Myhill–Nerode 意义下不可区分的状态，接受语言不变；最小性是划分收敛的必然结果。
4. **左递归为什么 LL 不能处理？** 递归下降会无限递归；表构造里 `A ⇒+ Aα` 使 FIRST 计算与表项自引用，无法终止。
5. **消除左递归会不会改变结合性？** 会（变成右结合），所以语义动作用 while 循环向左折叠来恢复左结合。
6. **悬空 else 怎么处理？** LL：`ElsePart → else Stmt | ε` 上规定优先非 ε；LR：`else` 上的移进-归约冲突按"移进优先"消解；两者都实现 PDF 备注 (3)。
7. **LR(1) 和 LALR(1) 差别？** 后者合并同 core 状态的展望符集，表更小；合并可能产生新的归约-归约冲突，需检测报告。
8. **FIRST/FOLLOW 怎么算？** 位图 + 不动点迭代，直到一轮无变化。
9. **TAC 的临时变量和标签怎么分配？** 全局计数器 `t1..`、`L1..`；临时量用独立命名空间避免与用户变量冲突。
10. **回填解决什么问题？** 单遍生成时跳转目标未知，用链 + `backpatch` 事后填空；短路求值的 truelist/falselist 也靠它。
11. **LLVM IR 为什么不用 φ 节点？** 先发内存式 `alloca/load/store` 保证正确，再由 `mem2reg` 提升为 SSA——把 SSA 构造交给成熟 pass。
12. **错误恢复能做到一次报几个错？** 词法错误跳字节、语法错误用同步集/error 恢复、上限 N（默认 10），保证不雪崩。
13. **怎么保证生成器本身是对的？** 三层：算法单测、语言等价性随机差分（DFA vs `re`、最小化前后）、端到端与 gcc 差分。
14. **性能如何？** 扫描 O(n)；mini-C 规模下 LALR 状态 < 80、建表 < 200 ms、编译 1000 行 < 50 ms。
15. **用了哪些 GenAI 工具、用在哪？** 如实列：用于查 API、写测试用例骨架、润色文档；核心算法（Thompson/最小化/项集构造/回填）由成员手写并逐行能讲。

### 10.4 演示源程序（`samples/demo.mc`，覆盖五类语句）

```
int n;
int sum;
int i;

read(n);
sum = 0;
i = 1;

while (i <= n) {
    sum = sum + i;
    i = i + 1;
}

if (sum > 100) {
    write(sum);
} else {
    write(0 - sum);
}
```

> 解说词：*"`int n;` 声明、`sum = 0;` 赋值、`while` 循环、`if/else` 分支、`read/write` 输入输出——五类语句全覆盖；负数用 `0 - sum` 表示，因为文法未定义一元负号，这是我们文档中写明的限制与后续工作。"* 输入 `10` 时 `sum = 55`，不满足 `sum > 100`，走 else 分支输出 `-55`（若输入 `200`，则 `sum = 20100 > 100`，输出 `20100`——一次演示覆盖 if 的两个分支）。

### 10.5 现场风险预案

| 风险 | 对策 |
|---|---|
| 现场机器没环境 | 提前编译好 `mc.exe`（静态链接）+ 自带笔记本；准备 `webviz` 单文件 HTML（离线可用） |
| LLVM 未安装 | 演示 `lli` 前先跑 TAC 路径；准备 `demo.ll` 与录屏 |
| 中文乱码 | `chcp 65001`；终端与 PDF 都用 UTF-8；Graphviz 指定中文字体 |
| 网络不可用 | 所有依赖离线预装；不用 CDN 资源 |
| 演示出错 | 保留"黄金输出"文件夹，出问题直接展示已生成结果并说明 |

---

## 11. 风险清单与里程碑

### 11.1 技术风险

| 风险 | 概率 | 影响 | 对策 |
|---|---|---|---|
| 表构造/项集实现反复出错 | 高 | 高 | 先 SLR 跑通再上 LALR；用"项集手工推演 + 单测"对照 |
| 文法冲突被误"消解"导致语义静默改变 | 中 | 高 | 只允许策略表里列出的消解；其余必报错；差分测试兜底 |
| LLVM 环境/符号名差异 | 中 | 中 | 文本发射 + 平台宏；优先 `lli` 验证；Windows 用 MSVC 版 LLVM |
| 可视化拖垮进度 | 中 | 中 | 可视化放第二阶段，先 `--emit-json` + Graphviz 兜底 |
| 最后一周集成爆炸 | 高 | 高 | 每周可运行；T-3 周冻结接口；T-1 周冻结功能 |
| 过程佐证缺失（15%） | 中 | 中 | 第一周就建 Issues/PR 模板，每周留截图 |

### 11.2 里程碑（按 16 周课期排，日期自行替换）

| 里程碑 | 目标 | 退出标准（可验收） |
|---|---|---|
| M1（第 4 周） | 规则文件格式 + RE 解析 + Thompson | 输入 RE 输出 NFA 并出图；单测通过 |
| M2（第 7 周） | 子集构造 + 最小化 + 扫描器生成 | 生成扫描器能切分 demo.mc；`<=`/`intx` 边界用例通过 |
| M3（第 10 周） | 文法预处理 + FIRST/FOLLOW + LL(1) 或 SLR | 能解析 demo.mc 出 AST 图；冲突报告可用 |
| M4（第 13 周） | LALR + AST 语义动作 + 错误恢复 | 错误用例一次报多错；AST 正确 |
| M5（第 15 周） | TAC + （可选）LLVM IR + 优化对比 | 端到端跑通；优化前后数据成形 |
| 提交（第 16 周周三前） | 源码/文档/PPT/过程佐证 | 检查清单（附录 D）全绿 |

> 若按"21 天冲刺"排期（含周末、4 人并行），直接用 `docs/21天工程进度表.md` 的逐日表替代上表；两者里程碑口径一致（M0 契约冻结 / M1 词法可交付 / M2 前端可交付 / M3 功能冻结 / 提交）。

---

## 附录 A：算法速查表（答辩前 10 分钟看这个）

| 算法 | 输入 | 输出 | 复杂度 | 在本项目的位置 |
|---|---|---|---|---|
| Thompson 构造 | 正规式 | ε-NFA（单入单出） | O(\|r\|) 状态 ≤ 2\|r\| | `lexgen/thompson` |
| ε-closure | 状态集 | 闭包状态集 | O(\|Q\|+\|E\|) 每次，可记忆化 | `lexgen/subset` |
| 子集构造 | NFA | DFA | O(\|Σ\|·\|NFA\|·\|DFA\|)，最坏 2^\|NFA\| | `lexgen/subset` |
| 字符等价类 | NFA 转移 | 字符类划分 | O(\|Σ\|·\|Q\|) | `lexgen` 优化 |
| DFA 最小化（Moore） | DFA | 最小 DFA | O(\|Q\|²·\|Σ\|) | `lexgen/minimize` |
| DFA 最小化（Hopcroft） | DFA | 最小 DFA | O(\|Q\|log\|Q\|·\|Σ\|) | `lexgen/minimize`（推荐） |
| 表压缩（位移） | 稀疏表 | 紧凑数组 | O(\|Q\|·\|Σ\|) 预处理 | `lexgen/codegen` |
| 最长匹配扫描 | 字符流 | token 流 | O(n) | `runtime/lexer` |
| 消除左递归 | CFG | 无左递归 CFG | O(\|P\|) | `parsegen/preprocess` |
| 提取左公因子 | CFG | 无左公因子 CFG | O(\|P\|) | `parsegen/preprocess` |
| FIRST/FOLLOW | CFG | 位图集合 | 不动点，O(迭代×\|P\|) | `parsegen/firstfollow` |
| LL(1) 表构造 | FIRST/FOLLOW | M[NT][T] | O(\|P\|·\|T\|) | `parsegen/ll` |
| LR(0) 项集族 | 增广 CFG | 状态集 + goto | 最坏指数，实测 < 百 | `parsegen/lr` |
| LALR 合并 | LR(1) 项集 | LALR 表 | 同 core 哈希合并 | `parsegen/lalr` |
| 移进-归约驱动 | 表 + token | AST | O(n) | `runtime/parser` |
| 恐慌模式恢复 | 错误点 + 同步集 | 继续解析 | O(跳过的 token 数) | `runtime/parser` |
| 语法制导翻译 | AST | TAC | O(AST 节点数) | `runtime/irgen_tac` |
| 回填 | 跳转链 | 已填目标 | 每次 emit O(1) | `runtime/irgen_tac` |
| 基本块划分 | TAC | CFG | O(n) | `irgen/opt` |
| 块内值编号/DAG | 基本块 | 等价表达式类 | O(n log n) | `irgen/opt` |
| 数据流迭代 | CFG + gen/kill | IN/OUT | O(n·h)（worklist） | `irgen/opt` |
| 支配树（CHK） | CFG | idom | O(n²) 实践够用 | `irgen/opt` |
| 线性扫描寄存器分配 | 活跃区间 | 寄存器映射 | O(n log n) | 了解级（LLVM 代劳） |
| 图着色寄存器分配 | 冲突图 | 寄存器映射 | NP-hard，启发式 | 了解级（LLVM 代劳） |

## 附录 B：术语中英对照

| 中文 | English | 一句话解释 |
|---|---|---|
| 正规式/正规文法 | regular expression / regular grammar | 描述词法层的规则 |
| 不确定有限自动机 | NFA (Nondeterministic Finite Automaton) | 可有 ε 边、同一字符多条出边 |
| 确定有限自动机 | DFA | 每个状态每字符唯一出边 |
| 子集构造 | subset construction | NFA→DFA 的标准算法 |
| 等价状态法/最小化 | DFA minimization | 合并不可区分状态 |
| 上下文无关文法 | CFG | 描述语法层的规则 |
| 推导/归约 | derivation / reduction | 生成/识别句子的两个方向 |
| 预测分析表 | LL(1) parsing table | 非终结符×终结符 查表 |
| 活前缀 | viable prefix | LR 栈中内容始终是活前缀 |
| 项目 | item | 产生式 + 圆点 |
| 项集闭包 | closure | 圆点后可推导出的项目集合 |
| 移进-归约 | shift-reduce | LR 的两个动作 |
| 中间代码 | IR (Intermediate Representation) | 与机器无关的中间形式 |
| 三地址码 | three-address code (TAC) | 每条指令至多一个运算 |
| 回填 | backpatching | 事后填跳转目标 |
| 基本块 | basic block | 单入单出、顺序执行的指令序列 |
| 活跃变量 | live variable | 之后还会被使用的变量 |
| 支配 | dominance | 所有路径必经的结点 |

## 附录 C：参考资料

1. Aho, Lam, Sethi, Ullman. *Compilers: Principles, Techniques, and Tools*（龙书，第 2 版）—— 3.7 Thompson/子集构造、3.9 最小化、4.4 LL、4.6-4.7 LR、6.2 三地址码、8.4 回填、9 数据流。
2. LLVM 官方 Kaleidoscope 教程（PDF 指定）：`https://releases.llvm.org/8.0.1/docs/tutorial/LangImpl03.html`（表达式代码生成），后续章节含控制流与 φ。
3. LLVM Language Reference Manual（`ll` 语法权威）：`https://llvm.org/docs/LangRef.html`。
4. Hopcroft, J. E. *An n log n algorithm for minimizing states in a finite automaton*, 1971.
5. DeRemer, F., Pennello, T. *Efficient Computation of LALR(1) Look-Ahead Sets*, 1982.
6. Cooper, Harvey, Kennedy. *A Simple, Fast Dominance Algorithm*, 2001.
7. Cooper, K., Torczon, L. *Engineering a Compiler*（第二版）—— 更工程化的自动机与 SSA 讲解。
8. flex / bison 手册——只作输入格式与冲突消解策略的**对照**，不作为实现。
9. Crenshaw, J. *Let's Build a Compiler*——递归下降入门读物。
10. Graphviz 文档（DOT 语言）：`https://graphviz.org/doc/info/lang.html`。

## 附录 D：提交前检查清单

**功能**
- [ ] `.lex` 规则文件 → 生成器 → 可运行词法分析器（**不是硬编码**）
- [ ] NFA/DFA/最小化 三张图 + 状态数对比数据
- [ ] FIRST/FOLLOW、分析表（LL 或 LR）可导出
- [ ] 冲突检测 + 冲突报告（含冲突产生式对，最好含反例串）
- [ ] token 序列输出（含类型、词素、行列）
- [ ] AST 可视化（截图/交互）
- [ ] TAC 输出（四元式）或 LLVM IR（`.ll` 可被 `lli` 跑通）
- [ ] 错误：词法/语法/语义各至少 3 例，一次运行能报多个，带行列号与错误码
- [ ] demo.mc 覆盖五类语句，输出正确（输入 10 → `-55`；输入 200 → `20100`）

**文档**
- [ ] 整体方案、概要设计、详细设计、实现细节（关键代码截图）
- [ ] 测试：用例设计表 + 结果 + 覆盖率
- [ ] 团队协作与过程管理（Contributors/Commit/Issue/PR 四类截图 + 对应关系说明）
- [ ] GenAI 使用情况说明（工具 + 用途 + 边界）
- [ ] 限制与后续工作（一元负号、逻辑运算、数组/函数）

**答辩**
- [ ] 10 分钟讲稿 + 计时演练 ≥ 2 次
- [ ] 离线兜底：录屏、静态 exe、单文件 HTML 可视化
- [ ] 五个经典问题能脱口而出（见 10.3）

## 附录 E：GenAI 使用情况说明（模板，按实情填写）

```
一、使用的工具
  - <工具名/版本>（如 Cursor / GitHub Copilot / ChatGPT-4o / DeepSeek）
二、使用范围
  - 代码：<用于生成什么，例如 "生成 GoogleTest 用例骨架、DOT 输出函数样板、JSON 序列化" >
          <明确说明：Thompson 构造 / 子集构造 / Hopcroft 最小化 / LR 项集与表构造 /
           回填算法 由团队成员独立实现，未使用生成代码>
  - 文档：<润色、排版、生成测试用例清单>
  - 调试：<解释编译器报错、查询 LLVM 语法>
三、审查方式
  - 所有 AI 生成代码经 <双人 review / 单元测试 / 逐行讲解> 后方可合入；
  - 关键算法逻辑保证每位成员能脱离代码讲清推导过程。
四、声明
  本组理解并遵守课程"禁止直接复制粘贴大模型生成的核心算法代码"的规定，
  核心算法逻辑由团队成员理解并自主实现。
```

## 附录 F：本文档与《程序设计文档》章节目录的映射

| 《程序设计文档》建议章节（PDF） | 取本文档哪几节 |
|---|---|
| （1）解决方案整体介绍 | 0、2、3 |
| （2）系统设计（概要 + 详细） | 2.2、2.3、5.1、5.5、6、7.1 |
| （3）系统实现（关键代码截图） | 4.2-4.5、5.2-5.3、7.2-7.4、8.1 |
| （4）系统测试 | 4.8、9.1、附录 D |
| （5）过程管理与团队合作 | 10.1、10.2（配截图） |
| （6）GenAI 使用情况说明 | 附录 E |
| 附录（文法与算法清单） | 1.3、5.1④、附录 A/B |

---

*本文件为技术/算法说明文档，可作为课程《程序设计文档》的技术底稿直接裁剪使用。*

