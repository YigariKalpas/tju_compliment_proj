# C 模块设计与实现文档：符号表、语义诊断与 TAC 控制流回填

- **角色 / 负责人**：C 线 / `@iuii-8`
- **对应任务**：#8（顺序 AST → TAC，已验收关闭）、#15（符号表与基本语义诊断，已验收关闭）、#16（`if`/`while` 与逻辑短路 TAC 回填，已验收关闭）
- **实测基线**：`develop` @ `6e0cac02614b3060e932e6f7532ca3820abad289`（2026-12-19）

---

## 1. 模块定位与接口契约

C 模块位于编译器流水线中段，承接 B 线解析器产出的 AST，向 D 线解释器与 CLI 输出经语义校验的线性三地址四元式（TAC）：

```mermaid
flowchart LR
    AST["AST（B 线 parser）<br/>README §6.1 固定槽位"] --> SEMA["语义检查 mc::check（C）<br/>src/front/sema.cpp"]
    SEMA -->|"hasErrors() == true"| STOP["中止编译，不生成 TAC"]
    SEMA -->|"无 Error（允许 Warning）"| LOWER["TAC 翻译 mc::lower（C）<br/>src/ir/tac.cpp"]
    LOWER --> TAC["TacProgram / Quad<br/>src/ir/quad.cpp"]
    TAC --> INTERP["TAC 解释执行（D）<br/>src/ir/interp.cpp"]
```

### 对外公开入口
- `void mc::check(const mc::AstNode& root, mc::DiagnosticSink& diags)`（[src/front/sema.h](../../src/front/sema.h)）：遍历整棵 AST 收集错误与警告，不抛异常。下游（#18 CLI）调用后检查 `diags.hasErrors()`：存在 `E2xxx` 错误时阻止调用 `mc::lower`，仅含 `W2xxx` 警告时继续生成 TAC。
- `mc::TacProgram mc::lower(const mc::AstNode& root, mc::DiagnosticSink& diags)`（[src/ir/tac.h](../../src/ir/tac.h)）：将语义合法的 AST 翻译为线性四元式序列；遇到非法 AST 或保留名冲突时写诊断并返回空 `TacProgram{}`，不抛异常。
- `std::string mc::format(const mc::TacProgram&)` 与 `mc::format(const mc::Quad&)`（[src/ir/quad.cpp](../../src/ir/quad.cpp)）：输出统一文本格式，供黄金比对与演示页展示。

---

## 2. 符号表与语义诊断设计（`src/front/sema.cpp`）

### 2.1 作用域与符号表结构
- 遵循 `specs/mini-c.y` 语言定义（不支持块作用域、无函数与数组），采用单层全局符号表 `std::unordered_map<std::string, Symbol>`，记录 `name`、首次定义 `line/col`、`initialized` 与 `used`，并用 `declOrder_` 保存声明顺序以保证 `W2003` 输出顺序确定。
- `Block`（`{ ... }`）内的 `VarDecl` 登记到同一全局符号表，跨块同名声明报 `E2001`。
- `VarDecl` 带初值（`int x = expr;`）时，**先检查 `expr` 再登记 `x`**，从而能准确捕获 `int x = x;` 这类未声明自引用错误。

### 2.2 错误与警告规则

| 编码 | 级别 | 触发条件与实现要点 |
| --- | --- | --- |
| `E2001` | Error | 重复定义（含跨块同名声明），诊断消息附带首次定义的行列号 |
| `E2002` | Error | 表达式、赋值左值或 `read` 参数使用未声明变量；通过 `reportedUndeclared_` 去重，同一未声明标识符仅首次报错，避免级联刷屏 |
| `E2003` | Error | `read` 的参数不是标识符；报错后继续检查后续语句 |
| `W2001` | Warning | 必然未赋值前被读取；`if`/`while` 分支做初始化状态快照并按“任一分支可能赋值即保守不报”合并，避免误报 |
| `W2002` | Warning | `/` 的右操作数可静态求值为常量 `0`；不中断编译，留给运行期报除零 |
| `W2003` | Warning | 变量声明后从未被读取；文件末尾按 `declOrder_` 汇总报告 |

### 2.3 常量求值整数溢出防护（PR #32）
- 为支持 `W2002`，`tryEvalConst` 对纯常量表达式做轻量 `int64_t` 求值。
- 针对 PR #27 合并后复查提出的 P1 风险（`INT64_MIN / -1` 在 MSVC 下引发硬件整数溢出崩溃 `0xC0000095`），在 PR #32 中为 `IntLit` 解析、`checkedNeg`、`checkedAdd`、`checkedSub`、`checkedMul`、`checkedDiv` 全部补齐运算前溢出检查（含 `-INT64_MIN` 与 `INT64_MIN / -1`），溢出时安全返回 `std::nullopt`，不触发未定义行为。

---

## 3. AST → TAC 翻译与回填算法（`src/ir/tac.cpp`）

### 3.1 顺序翻译与命名空间约定
- **操作数约定**：`IntLit` 与 `Ident` 直接作为四元式操作数（不产生多余复制）；无初值 `VarDecl`（`kids = {nullptr}`）不发码，由 D 的解释器在读取未赋值变量时报运行时错误；带初值 `VarDecl` 与 `Assign` 发 `x = v`；`Read` 发 `read x`（目标在 `res`）；`Write` 发 `write v`（值在 `a1`）。
- **求值顺序**：`Binary`（`+ - * / < > <= >= == !=`）严格按左子树先、右子树后递归求值，结果写入新分配的临时量 `tN`；一元负号 `Unary -` 发 `tN = -v`（`op = "neg"`）。
- **命名空间隔离**：临时量按 `t1, t2, ...` 递增，标号按 `L1, L2, ...` 递增；用户标识符若匹配 `^t[0-9]+$` 或 `^L[0-9]+$`，在 `lower` 阶段报 `E2004` 并返回空程序（普通前缀如 `t`、`temp`、`t_1` 合法）。

### 3.2 回填原语与控制流翻译
使用经典拉链回填结构：
- `PatchList = std::vector<std::size_t>` 保存待回填跳转四元式的下标；
- `makeList(idx)` 创建单元素待回填链，`mergeLists(a, b)` 合并两条链；
- `backpatch(list, label)` 统一填写目标标号（`goto` 写入 `a1`，`if`/`ifFalse` 写入 `res`）。

控制流翻译策略：
- **简单条件**（不含 `&&`/`||`）：`if` 发射 `ifFalse cond goto <待回填>`，then 结束后按是否有 `else` 回填到 `L_else` 或 `L_end`（有 `else` 时 then 末尾补 `goto L_end`）；`while` 顶部发 `L_start:`，条件假出口回填到 `L_end:`，循环体末尾发 `goto L_start`。
- **布尔短路（`&&` / `||`）**：`lowerCond` 返回 `BoolPatches{trueList, falseList}`：
  - `E1 && E2`：发射 `L_rhs:` 回填 `E1.trueList`，再翻译 `E2`，返回 `{E2.trueList, merge(E1.falseList, E2.falseList)}`；
  - `E1 || E2`：发射 `L_rhs:` 回填 `E1.falseList`，再翻译 `E2`，返回 `{merge(E1.trueList, E2.trueList), E2.falseList}`；
  - **值上下文短路**（如 `y = (x != 0) && (10 / x > 1);`）：同样调用 `lowerCond`，再通过 `L_true: t = 1; goto L_end; L_false: t = 0; L_end:` 物化为 `0/1`，**不发射 `&&`/`||` 四元式**，确保在任何上下文中都能跳过右侧除零。

---

## 4. 过程证据与实测结果

### 4.1 代码提交、PR 与任务闭环

| 任务 / PR | 提交 SHA | 内容摘要 | 评审与状态 |
| --- | --- | --- | --- |
| #8 / PR #26 | `322d039`、`555e307`（合入 `7bc78ff`） | 第一阶段顺序 AST → TAC 翻译、§6.1 槽位对齐、单测与 `docs/tac-lowering.md` | B、D 双人 Approve，5/5 CI 绿，#9 联调 `3 → 7` 后已验收关闭 |
| #15 / PR #27 | `3c3f0d4` | 单层全局符号表、`E2001`–`E2003`、`W2001`–`W2003`、单测与 `docs/sema.md` | B Approve，5/5 CI 绿，已合入 |
| #15 / PR #32 | `2965821`（合入 `d3c867d`） | 修复 PR #27 合并后复查 P1：`tryEvalConst` 全量 `int64_t` 溢出保护 + 回归单测 | B 用 30,605 组大整数对照探针复测并 Approve，5/5 CI 绿，#15 已验收关闭 |
| #16 / PR #33 | `c61bfc7` | `if/else`、`while`、6 种关系运算、`&&`/`||` 短路回填、跳转有效性校验与单测 | 5/5 CI 绿，#17 联调短路跳过除零通过后 #16 已验收关闭 |

### 4.2 跨模块评审记录（`@iuii-8`）
- **PR #25**（B 协作规则与 AST §6.1 契约）：核对固定槽位与 `ast.cpp::dump` 兼容性，Approve。
- **PR #36**（D #9 顺序解释器）：核对四元式字段与溢出处理、本地 macOS 84/84 复跑，Approve。
- **PR #43**（B #14/#42 解析器与 AST）：两轮复审 41 条产生式与 `TokenKind` 运算符映射、本地 126/126 复跑，Approve。
- **PR #44**（D #17 控制流与短路解释器）：核对标号预检与短路跳过除零联调、本地 109/109 复跑，Approve。
- **PR #47**（A #23 自定义 token 生成）：首轮复核 C 线兼容性并跟进修复，次轮复跑 136/136 后 Approve。
- **PR #48**（A #19 本地演示页）：核对 `derive_stages` 对 `E2001`–`E2004` 的阶段区分及 macOS 实启联测，Approve。

### 4.3 当前基线实测结果（`develop` @ `6e0cac0`）
- **环境**：macOS 26.4 (Apple Silicon)，Apple clang 21.0.0，CMake 4.4.2，clang-format 23.1.5，Release + `-DMC_WERROR=ON`。
- **结果**：构建 0 告警；`mc_tests` **136/136 通过**（含 `test_sema.cpp` 6 组、`test_tac_lower.cpp` 10 组、`test_interp.cpp` 含 #8/#16 联调）；CTest 全部执行项 **9/9 通过**（`cli_svg` 因本机未装 Graphviz 跳过）；`mc --selftest` **7/7 通过**。

---

## 5. 已知限制与后续方向

1. **作用域**：遵循 `specs/mini-c.y` 未支持块作用域，若后续文法扩展块级局部变量，可将 `symbols_` 改为作用域栈 `vector<unordered_map<string, Symbol>>`。
2. **语言特性**：当前仅支持 `int` 标量，不含数组、函数调用与逻辑非 `!`。
3. **优化**：`lower` 生成直白可读的四元式（便于教学展示与黄金比对），未做公共子表达式消除、常量传播或死代码消除等后端优化。

---

## 6. 答辩讲稿与高频问答（供 3 分钟展示）

### 6.1 讲稿要点
1. **定位（20s）**：我负责编译器中段——符号表、语义诊断与 TAC 中间代码生成，位于 B 的 AST 和 D 的解释器之间。
2. **语义检查（50s）**：基于单层全局符号表检查重复定义（`E2001`，带首次定义行列号）、未声明变量（`E2002`，去重防级联）、`read` 非标识符（`E2003`），并补充 `W2001`–`W2003` 三个警告。遇到错误级诊断时通过 `diags.hasErrors()` 明确阻止生成 TAC，保证错误不向下游泄漏。合并后复查还补齐了常量除零检查中 `INT64_MIN / -1` 等全量 `int64_t` 溢出防护。
3. **TAC 与回填（70s）**：顺序表达式按左到右递归求值，变量/常量直用作操作数、运算结果落 `t1, t2...`，并拦截与 `tN`/`LN` 冲突的用户变量名。控制流与 `&&`/`||` 采用 `makeList`/`mergeLists`/`backpatch` 拉链回填：无论是 `if (x != 0 && 10 / x > 1)` 还是赋值里的 `y = (x == 0) || (10 / x > 1)`，都不发射 `&&`/`||` 指令，而是用条件跳转直接跳过右侧除零，值上下文再物化为 `0/1`。
4. **联调与证据（40s）**：先用 `AstArena` 手工 AST 独立验收 #8/#15/#16，再与 D 的 #9/#17 解释器及 B 的 #14 真实解析器全链路联调通过（`x*2+1` 输入 3 输出 7，`x=0` 短路跳过 `10/x`），全部 3 个任务均已验收关闭。

### 6.2 高频问答
- **Q1：为什么不在值上下文中直接发射 `t1 = a && b` 四元式？**
  - A：如果先算 `a` 和 `b` 再算 `&&`，当 `a == 0` 且 `b` 是 `10 / a` 时仍会触发除零。统一走 `lowerCond` 短路回填并在真/假出口赋值 `1/0`，才能保证条件上下文和值上下文都严格短路。
- **Q2：`int x;` 为什么不生成 `x = 0`？**
  - A：mini-C 未规定变量默认初始化为 0。不发码可以配合 D 的解释器在运行期准确检出“读取未初始化变量”，同时 `sema` 在编译期也能给出 `W2001` 警告。
- **Q3：为什么单层符号表里 `int x = x;` 不会漏报？**
  - A：处理 `VarDecl` 时先对初值表达式 `kids[0]` 调用 `checkExpr`，再把 `x` 登记进 `symbols_`，因此右侧 `x` 查表失败，准确报 `E2002`。
- **Q4：如果用户自己声明了 `int t1;` 会怎样？**
  - A：四元式契约规定 `tN`/`LN` 属于保留命名空间。`tac.cpp` 的 `isReservedTacName` 会拦截 `^t[0-9]+$` 和 `^L[0-9]+$` 并报 `E2004`，返回空程序，避免覆盖临时量或标号；但 `t`、`temp`、`t_1` 等普通名字不受影响。

---

## 7. GenAI 使用说明（如实记录）

- **使用工具**：Antigravity 编程助手（辅助设计方案核对、边界用例构造、代码实现与格式化自检、跨平台复跑与文档整理）。
- **人工主导与核验**：接口契约核对（#4、§6.1 槽位对齐）、算法逻辑审查（单层符号表、溢出边界修复、`makeList`/`mergeLists`/`backpatch` 短路物化）、全部本地与 CI 测试验证、跨模块 PR 评审与验收关单均由本人（`@iuii-8`）确认执行并负责答辩讲解。
