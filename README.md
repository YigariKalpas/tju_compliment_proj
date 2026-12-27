# mini-C 编译器生成器

## 团队开发入口

工期为 **2026-12-13 至 2026-12-20，共 8 天**，内部交付 DDL 为 **12 月 21 日 24:00（北京时间）**。12 月 11—12 日不安排任务。按依赖与 DDL 推进，完成当前任务后可提前开展后续任务。

仅延长答辩材料与内部交付，开发节点不变。北京时间 12 月 21 日 24:00 即 22 日 00:00。个人 PPT、讲稿、按需演示文档与 PPT 合并按[交付清单 #22](https://github.com/YigariKalpas/tju_compliment_proj/issues/22)核对。

- [总进度与功能状态 #11](https://github.com/YigariKalpas/tju_compliment_proj/issues/11)
- [八天开发计划](docs/八天开发计划.md)与[协作流程](docs/协作与开发流程.md)
- [仓库工作规则](AGENTS.md)与[组内通知](docs/团队启动通知.md)
- [交付里程碑](https://github.com/YigariKalpas/tju_compliment_proj/milestone/1)
- [B 模块讲解与答辩指南](docs/B模块讲解与答辩指南.md)与[可选教学实验](tools/learning/README.md)

组员和开发工具从上述入口读取当前范围、负责人、DDL、阻塞关系与文档同步要求。核心目标包括本地源码输入、token、AST 图、TAC、执行结果和生成器详情展示，实际完成状态见 #11。

## 1. 基本架构流程

```
specs/mini-c.lex ──► [lexgen]  RE → NFA → DFA → 最小化 → 扫描器源码 ──┐
specs/mini-c.y   ──► [parsegen] CFG → 项集族 → LALR(1) 表 → 驱动器 ──┤
                                                                    ▼
samples/demo.mc ──► token 流 → AST → 语义检查 → TAC（四元式）──► 解释执行结果
                                                    └─► *.dot ──► dot -Tsvg ──► 图
```

演示程序 `samples/demo.mc` 覆盖课程要求的五类语句：**变量声明、赋值、条件分支、循环、输入输出**。


---

## 2. 实现方案

| 维度 | 选定 | 
|---|---|
| 语言 / 构建 | C++17 + CMake ≥ 3.20 |
| 测试 | 仓库自带 tinytest + CTest + 产物比对 |
| 图 | Graphviz（导出 DOT，`dot -Tsvg`） | 
| 词法 | RE → Thompson → 子集构造 → 划分细化最小化 → 表驱动扫描器（最长匹配 + 回退）|
| 语法 | **LALR(1)**：FIRST、LR 项集与展望符、分析表和冲突处理 |
| 中间代码 | TAC 四元式、短路回填、自写解释器和[可选优化](docs/tac-optimization.md) |
| 目标代码 | 导出 LLVM IR，支持[生成 Windows x64 可执行文件](docs/llvm-backend.md) |
| 文法扩展 | 一元负号 `-`、逻辑与 `&&`、逻辑或 `\|\|`（优先级分层实现） |
| 排期 | 8 天，按任务依赖推进，具体 DDL 见当前计划与 Issue |

---

**中间代码优化与对照**　支持常量折叠、局部公共子表达式消除和死代码消除。网页选择“优化对照：三地址代码”并运行，可并排查看两份 TAC。该样例的指令数从 10 条降至 5 条，输入 3 时两版均输出 30。

## 3. 快速开始

### 3.1 环境

| 依赖 | 版本 | 说明 |
|---|---|---|
| C++ 编译器 | g++ ≥ 10 / clang++ ≥ 12 / MSVC 2019+ | 需 C++17 |
| CMake | ≥ 3.20 | `cmake --build` 多配置 |
| Graphviz | ≥ 2.50 | 出图用 |
| Python 3（可选） | ≥ 3.8 | 运行 CLI 端到端、LR 阶段和辅助脚本 |

当前测试使用仓库自带的轻量测试框架，无需下载测试依赖。

### 3.2 生成器使用方式

`mc-gen` 从规则生成词法表和 LALR 分析表，重新构建后生效。详见[文法读取说明](docs/grammar-reader.md)与[从 FIRST 到 LALR 分析表](docs/lalr.md)。源码解析与 AST 构造见[解析器说明](docs/parser.md)。以下示例使用单配置构建目录，Visual Studio 的 Release 程序位于 `build/Release/`。

词法自动机图与状态数已提供独立 C++ 导出接口，调用方式、DOT 编码、实测状态数与 Graphviz 产物见[自动机图说明](docs/lexgen-automata.md)。

自定义 token 与关键字按 `.lex` 声明生成统一编号，`mc-gen` 一次生成 `gen/lexer.gen.cpp`、`gen/parser.gen.cpp`、`gen/token_kinds.gen.h`、`gen/token_table.gen.cpp`，成功后在临时目录备份旧文件并逐文件替换、失败回滚；回滚不完整时保留备份并报告路径。声明格式、编号与失败写出见[自定义 token 与关键字](docs/custom-tokens.md)。

```bash
# 规则 → 分析器源码（生成的 .cpp 落到 gen/，随仓库提交并标注 generated）
./build/mc-gen specs/mini-c.lex specs/mini-c.y --out gen/

cmake --build build --config Release
./build/lr-debug specs/mini-c.y --summary
./build/lr-debug tests/fixtures/lr/nullable.y verbose

# 单独从词法规则生成自动机 DOT
./build/mc --dump-nfa --dump-dfa --dump-min
dot -Tsvg out/dfa.dot -o out/dfa.svg
```

### 3.3 编译运行和 AST 导出

在仓库根目录执行。以下示例使用单配置构建目录，Visual Studio 用户将 `./build/mc` 换为 `./build/Release/mc.exe`。

```powershell
cmake -S . -B build
cmake --build build --config Release -j 4
'3' | ./build/mc samples/demo.mc
./build/mc tests/e2e/flow.mc --input tests/e2e/flow.in
./build/mc samples/demo.mc --dump-tokens --dump-ast --dump-tac --ast-svg --out out/demo
ctest --test-dir build -C Release --output-on-failure
```

前两次运行分别输出 `-6` 和两行 `10`、`1`。第三条 mc 命令只导出 `tokens.txt`、`ast.txt`、`tac.txt`、`ast.dot` 和 `ast.svg`。生成 SVG 需要 PATH 中有 Graphviz 的 `dot`，只需 DOT 时改用 `--ast-dot`。如需导出并执行，加 `--run` 并提供输入。完整选项、退出码和页面接入见 [CLI 说明](docs/cli.md)。

### 3.4 本地演示页（#19）

构建 `mc`、`lr-debug` 后，在仓库根目录启动服务。Graphviz 的 `dot` 可以放入 PATH，也可以通过 `--dot` 指定可执行文件路径。

```powershell
python3 web\server.py --mc build\mc.exe
# 浏览器打开 http://127.0.0.1:18765/
```

Windows 使用 MinGW 便携工具链时，先把 `.toolchain\msys64\ucrt64\bin` 加入 PATH；Visual Studio 多配置构建可传 `--mc build\Release\mc.exe`。首次打开会运行 demo.mc（输入 14，输出 105）。修改后按 Ctrl+Enter 重新编译。页面支持源码编辑、`read` 输入、正常/错误样例、真实 C++ 流程运行、阶段状态、token/AST 文本/DOT/SVG、TAC、执行结果、诊断、自动机图/状态数/LR 摘要与已保存规则实验产物。启动/演示步骤、测试记录和限制见 [web/README.md](web/README.md) 与 [web/TEST-RECORD.md](web/TEST-RECORD.md)。

### 3.5 环境与脚本

仓库根的 `.toolchain/`（不入库）是便携 MSYS2 工具链（gcc 16 + cmake + ninja + make + graphviz），无需系统安装或管理员权限。

```powershell
Set-ExecutionPolicy -Scope Process Bypass -Force   # 每个新会话一次，不改机器策略
.\tools\check-env.ps1      # 自检：缺什么逐条列出（退出码 1）
.\tools\build.ps1          # 配置 + 编译 + ctest + mc --selftest
. .\tools\activate.ps1     # 手动敲 cmake / g++ / dot 时
```

约定：

1. **生成器**：装了 Visual Studio 的机器用默认生成器（`cmake -B build`）；只有 GCC 的机器显式 `-G "MinGW Makefiles"`。Ninja 生成器在受限/沙箱会话中可能在 `Detecting CXX compiler ABI info` 处停住，与本项目无关。
2. **执行策略**：Windows 默认禁止运行 `.ps1`，用上面的 `Set-ExecutionPolicy -Scope Process`（不改机器策略）。
3. **文件编码**：含中文的 `.ps1` 存 UTF-8 with BOM；`.dot` / `.lex` / `.y` / `.cpp` 存无 BOM。

---

## 4. 目录结构

```
mini-c/
├─ CMakeLists.txt  .clang-format  .gitignore  README.md
├─ .github/               # PR 模板与 CI/CD 工作流
├─ config/                # 团队统一配置模板（jev-guard）
├─ specs/                 # 输入：规则文件（唯一真源）
│  ├─ mini-c.lex          #   词法规则（正规式）
│  └─ mini-c.y            #   语法规则（CFG，含 [扩展] 标注）
├─ src/
│  ├─ lexgen/             # RE 解析 / Thompson / 子集构造 / 最小化 / 扫描器代码生成   （A）
│  ├─ parsegen/           # 文法读入 / 项集族 / LALR 合并 / 表构造 / 驱动器代码生成    （B）
│  ├─ front/              # 扫描器运行时（A）/ 解析驱动与 AST（B）/ 语义检查（C）
│  ├─ ir/                 # TAC 发射与回填（C）/ TAC 解释器（D）
│  ├─ viz/                # DOT 导出（NFA/DFA/最小/AST/项集）                        （D）
│  └─ cli/                # mc / mc-gen 两个可执行入口                               （D）
├─ gen/                   # 生成物（提交进仓库，文件头写 "GENERATED - DO NOT EDIT"）
├─ tests/
│  ├─ unit/               # 每个算法一个测试文件
│  ├─ golden/             # cases/*.mc + *.expected.(tokens|ast|tac)
│  ├─ errors/             # 错误用例：断言 错误码 + 行号
│  └─ e2e/                # 端到端：解释执行结果 vs 期望
├─ samples/               # demo.mc 等演示源程序
├─ experiments/           # 规则变化实验（独立规则副本、输入、实际输出与解释）
├─ web/                   # 本地演示页、桥接服务与页面测试记录（#19）
├─ docs/                  # 设计文档、图、过程截图、测试报告
└─ tools/                 # 环境、本地 CI、出图与黄金文件比对脚本
```

基本约定：项目内容存在冲突时以`specs/` 为准
---

## 5. 四人模块分工

团队分工为 A（@YigariKalpas）、B（@fangluyang7-debug）、C（@iuii-8）、D（@mark03109）。下表列出各角色的开发责任与目标交付，具体 Issue 记录负责人、评审人、依赖、可先做事项与 DDL。

| 角色 | 负责目录 | 交付 | 交叉 review |
|---|---|---|---|
| **A 词法** | `src/lexgen/`、`src/front/token.*`、`src/front/scanner.*`、`src/front/lexer_tables.h` | 规则读取、RE→NFA→DFA→最小化、扫描器生成与运行时、词法诊断；与 D 配合导出自动机图及状态数 | B 评审词法算法，D 评审集成与测试 |
| **B 语法** | `src/parsegen/`、`src/front/parser.*`、`src/front/ast.*`、`src/front/ast_arena.*` | 文法读取、项集族、LALR 分析表、冲突报告、解析驱动、AST 构造与语法错误处理 | A 评审项集与建表，C 评审 AST 接口 |
| **C 语义与 TAC** | `src/front/sema.*`、`src/ir/tac.*`、`src/ir/quad.*` | 符号表、语义检查、表达式与语句的 TAC 生成、控制流回填、逻辑短路、四元式格式 | B 评审语义与 AST 遍历，D 评审 TAC 执行结果 |
| **D 运行与集成** | `src/ir/interp.*`、`src/cli/`、`src/viz/`、`tools/`、`.github/workflows/` | TAC 解释器、CLI、本地演示页、AST 可视化、端到端测试、CI、演示打包与材料汇总 | C 评审解释器，A 评审 CLI 与页面 |

**每人负责自己模块的单元测试、错误用例、实现说明和答辩讲解**，并使用自己的账号提交实际工作。D 维护公共测试流程、组织端到端验收、汇总设计文档和过程材料；各模块负责人提供对应测试结果、图表和协作记录。A 完成词法收尾后协助 B 验证项集与冲突处理。

公共接口（§6）按上述模块归属维护，D 协调接口版本与集成。调整 Token/Scanner 接口由 A、B 确认，调整 AST 接口由 B、C 确认，调整 TAC 格式与执行语义由 C、D 确认；改动当天通知全员，并在 PR 中记录受影响的调用方。

---

## 6. 数据契约

```cpp
struct Token { TokenKind kind; std::string lexeme; int line, col; int ival; };
struct AstNode { NodeKind kind; int line, col; std::vector<AstNode*> kids; std::string name; };
struct Diagnostic { Level level; std::string code, msg; int line, col; };   // code 形如 E2001
struct Quad { std::string op; std::string a1, a2, res; };                   // 三地址四元式
```

| 约定 | 说明 |
|---|---|
| 位置信息 | **每个 token、每个 AST 节点都必须带 `line/col`**（1 基）。没有位置信息的节点不允许进树 |
| token 形态 | 所有 token 保留 `lexeme`（原文）；解析只依赖 `kind`，`lexeme` 用于诊断与 dump |
| AST 纯净 | 不含文法变换痕迹（项集/合并产生的辅助结构不得出现在 AST 里） |
| AST 所有权 | 节点由 `AstArena` 统一分配与释放；解析器不手动 `delete`，指针在 arena 生命周期内稳定 |
| TAC 文本格式 | 由 `format(const Quad&)` 决定（`t1 = a + b`、`L1:`、`ifFalse t1 goto L2`），黄金文件按此比对 |
| 诊断 | 一律走 `Diagnostic`，禁止 `printf` 到 stderr 了事；**错误码见 §7** |
| 临时量与标号 | TAC 的 `t1..`、`L1..` 与用户标识符分命名空间 |

### 6.1 AST 子节点形状

解析器构造的 AST 与手工构造的 AST 使用相同的 `kids` 约定。`StatementList` 只存在于文法中，不作为 AST 节点：`Program` 和 `Block` 的 `kids` 直接按源码顺序保存语句；空程序或空块的 `kids` 为空。

| 节点 | `kids` 约定 |
|---|---|
| `Program`、`Block` | 直接保存语句节点，按源码顺序排列，不包一层列表节点 |
| `VarDecl` | 固定 1 项：初始化表达式；没有初值时该项为 `nullptr` |
| `Assign` | 固定 2 项：左值 `Ident`、右值表达式 |
| `If` | 固定 3 项：条件、then 语句、else 语句；没有 `else` 时第 3 项为 `nullptr` |
| `While` | 固定 2 项：条件、循环体 |
| `Read`、`Write` | 固定 1 项：变量 `Ident` 或表达式 |
| `Binary` | 固定 2 项：左、右操作数；运算符放在 `name` |
| `Unary` | 固定 1 项：操作数；一元负号 `-` 放在 `name` |
| `Ident`、`IntLit` | 没有子节点；标识符名或非负十进制数字原文放在 `name` |

只有明确标为可选的槽位允许为 `nullptr`，遍历孩子时必须检查空指针。负数字面表达式保留运算符结构，例如 `-5` 表示为 `Unary(name="-")`，其唯一孩子为 `IntLit(name="5")`，不合并为 `IntLit(name="-5")`。节点的 `line/col` 仍按上表前的 1 基位置约定填写。

```text
int x;       -> VarDecl(name="x", kids=[nullptr])
if (c) s;    -> If(kids=[c, s, nullptr])
-5           -> Unary(name="-", kids=[IntLit(name="5")])
```

这是 B 线解析器与 C 线语义/TAC 遍历的公共契约；接口核对 Issue 为 [#4](https://github.com/YigariKalpas/tju_compliment_proj/issues/4)。

### 6.2 解析器与 Token 映射

`mc::parse(source, diags, arena)` 已接入生成的 LALR 表并构造 AST，成功后用 `mc::dump(*result.root)` 输出文本。动作、诊断及测试见[解析器说明](docs/parser.md)。文法列名通过 `grammar_name` 查询，显示使用 `to_string`，接口、完整映射与 #23 生成的共享 token 表见[Token 名称说明](docs/parser-token-mapping.md)；自定义 token/关键字的声明与编号见[自定义 token 与关键字](docs/custom-tokens.md)。CLI 与图形显示见[运行说明](docs/cli.md)。

### 6.3 TAC 解释执行

`mc::interpret(program, in, out)` 执行手写或由 `mc::lower` 生成的四元式，支持赋值、四则运算、`neg`、比较、读写和控制流。每次调用独立保存变量、临时量和标号。解释器在首次读写前检查所有标号与跳转目标，按零为假、非零为真的约定执行分支、循环和短路跳转。成功返回 0，失败向标准错误流写入指令位置与原因并返回 1。样例和验证命令见[解释器说明](docs/tac-interpreter.md)。`mc` 使用该接口执行生成的 TAC。

---

## 7. 错误码约定

| 前缀 | 类别 | 例 |
|---|---|---|
| `E1xxx` | 词法错误 | `E1001` 非法字符、`E1002` 未闭合注释（块注释未实现，暂不可达） |
| `E2xxx` | 语义错误 | `E2001` 重复定义、`E2002` 使用未声明、`E2003` read 参数非标识符 |
| `E3xxx` | 语法错误 | `E3001` 期望 token 不匹配、`E3002` 意外文件结束 |
| `W2xxx` | 语义警告 | `W2001` 使用前未赋值、`W2002` 除零常量、`W2003` 未使用变量 |
| `E9xxx` | 生成器输入错误（构建期工具，不是源码诊断） | `E9001` 规则/文法文件语法错、token 声明/冲突/保留名或未知 `.y` token |

新增错误码要在 PR 里同时更新 `docs/error-codes.md`，并补一条 `tests/errors/` 并及时通知。

---

## 8. 协作规范

### 8.1 分支与合并

- 功能分支从最新 `develop` 创建，通过 PR 合入 `develop`；至少一位其他成员评审，CI 通过后合并。
- `main` 通过 PR 接收阶段验收版本，保持可构建和可演示。
- 分支使用 `feat/<模块>-<要点>`、`fix/<问题>`、`test/<对象>`、`docs/<章节>`。合并方式使用仓库允许的选项，保留作者署名和原 PR 记录。
- 每项任务按 DDL 和依赖推进，状态在开始、受阻、提交 PR 和验收完成时更新。验收通过并合入 `develop` 后，负责人记录结果并手动关闭 Issue。

### 8.2 Commit 说明及例子
```
feat(lexgen): 实现 Thompson 构造与 NFA 片段拼接
feat(parsegen): LALR 同 core 合并与展望符求并
fix(lexer): 修复最长匹配未回退导致 "<=" 被切成 "<" + "="
test(golden): 增加 8 条短路求值黄金用例
docs(ch3): 补冲突消解策略表与项集状态图
refactor(ir): 回填链改用指针数组，行为不变
```

一个 commit 只做一件事；**禁止** `update`、`fix bug`、`修改` 这类说明（过程管理分要看这个）。

### 8.3 PR 模板（贴进 `.github/pull_request_template.md`）

```
## 改了什么
## 为什么（关联 Issue #）
## 怎么测的（命令 + 输出摘要 / 截图）
## 影响面（接口/契约/生成物是否变化）
## 文档同步与完成记录
# 关联任务、实际验证、下游可用产物及文档更新见仓库 PR 模板。
```

### 8.4 合并前查项

- [ ] 有对应 Issue，PR 描述写清"改了什么/为什么/怎么测"
- [ ] 行为改动有对应验证，错误路径有测试；纯文档改动记录链接、日期与格式检查
- [ ] 代码改动的相关测试通过，完整构建与 CI 通过
- [ ] 契约（§6）若变动，三处（lexgen/parsegen/ir）同步，并通知全员
- [ ] 影响生成物时已用生成器重新生成并核对
- [ ] 相关文档段落已更新（里程碑当天完成，不留到最后）
- [ ] 没有提交密钥、`secrets.json`、`config.json`、构建产物

### 8.5 CI 与发布

- **CI**：`.github/workflows/ci.yml` 在 push / PR 时跑四组构建（Linux GCC、Linux Clang、macOS Clang、Windows MSVC）+ 格式门（clang-format 23.1.5，与 `.clang-format` 同一口径）。任一组红即不可合。
- **CD**：`.github/workflows/release.yml` 在推 `v*` 标签时构建、跑测试、打包 `mc` 与 `mc-gen` 并创建 GitHub Release。
- **本地对齐**：推送前跑 `.\tools\ci.ps1`（构建 + ctest + 自检 + 格式检查），`-Fix` 可先自动格式化。

---


## 9. 底线及处理方式

1. 不直接用 flex / bison / ANTLR 生成的分析器充当交付物（它们只作差分测试的 oracle）——任务要求是实现生成器本身。
2. 不整段复制 AI 生成的核心算法代码；核心算法（Thompson、子集构造、最小化、项集/合并、回填）需要理解并能够复述说明。
3. 不得提交密钥、`secrets.json`、`config.json`、`.env`、构建产物。
4. 不手改 `gen/` 里的生成物（改 `specs/` 后重新生成）。
5. 不得在 `main` 上直接提交。
6. 不得用"最后一天补文档/补 commit"的方式凑过程材料——截图与数据必须产出于对应里程碑当天。

---
