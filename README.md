# mini-C 编译器生成器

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
| 测试 | GoogleTest + CTest + 比对脚本 | 
| 图 | Graphviz（导出 DOT，`dot -Tsvg`） | 
| 词法 | RE → Thompson → 子集构造 → 划分细化最小化 → 表驱动扫描器（最长匹配 + 回退）|
| 语法 | **LALR(1)**：LR(0) 项集族 + 同 core 状态合并 + 冲突消解策略  |
| 中间代码 | **只做 TAC 四元式**（标号法 + 回填），自写解释器验证 |
| 文法扩展 | 一元负号 `-`、逻辑与 `&&`、逻辑或 `\|\|`（优先级分层实现） |
| 排期 | 21 天冲刺（W1 词法 / W2 语法 / W3 IR 与收尾） |

---

## 3. 快速开始

### 3.1 环境

| 依赖 | 版本 | 说明 |
|---|---|---|
| C++ 编译器 | g++ ≥ 10 / clang++ ≥ 12 / MSVC 2019+ | 需 C++17 |
| CMake | ≥ 3.20 | `cmake --build` 多配置 |
| Graphviz | ≥ 2.50 | 出图用 |
| Python 3（可选） | ≥ 3.8 | 只给 `tools/` 里的覆盖率/脚本用作辅助 |

GoogleTest 走 CMake `FetchContent`（首次构建需联网）。

### 3.2 生成器使用方式

```bash
# 规则 → 分析器源码（生成的 .cpp 落到 gen/，随仓库提交并标注 generated）
./build/mc-gen specs/mini-c.lex specs/mini-c.y --out gen/

# 单独看图
./build/mc samples/demo.mc --dump-nfa --dump-dfa --dump-min --dump-lr0
dot -Tsvg out/dfa.dot -o out/dfa.svg
```

### 3.3 环境与脚本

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
├─ docs/                  # 设计文档、图、过程截图、测试报告
└─ tools/                 # 环境、本地 CI、出图与黄金文件比对脚本
```

基本约定：项目内容存在冲突时以`specs/` 为准
---

## 5. 四人模块分工

团队按 A、B、C、D 四个角色分工，具体成员与 GitHub 账号待组内确认后补充。下表列出各角色的开发责任与目标交付，具体任务按阶段建立 Issue，并记录负责人、评审人、依赖和验收条件。

| 角色 | 负责目录 | 交付 | 交叉 review |
|---|---|---|---|
| **A 词法** | `src/lexgen/`、`src/front/token.*`、`src/front/scanner.*`、`src/front/lexer_tables.h` | 规则读取、RE→NFA→DFA→最小化、扫描器生成与运行时、词法诊断；与 D 配合导出自动机图及状态数 | B 评审词法算法，D 评审集成与测试 |
| **B 语法** | `src/parsegen/`、`src/front/parser.*`、`src/front/ast.*`、`src/front/ast_arena.*` | 文法读取、项集族、LALR 分析表、冲突报告、解析驱动、AST 构造与语法错误处理 | A 评审项集与建表，C 评审 AST 接口 |
| **C 语义与 TAC** | `src/front/sema.*`、`src/ir/tac.*`、`src/ir/quad.*` | 符号表、语义检查、表达式与语句的 TAC 生成、控制流回填、逻辑短路、四元式格式 | B 评审语义与 AST 遍历，D 评审 TAC 执行结果 |
| **D 运行与集成** | `src/ir/interp.*`、`src/cli/`、`src/viz/`、`tools/`、`.github/workflows/` | TAC 解释器、CLI 流水线、DOT 导出与 AST 可视化、端到端测试、CI、演示打包与材料汇总 | C 评审解释器，A 评审 CLI 与 CI |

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
| token 形态 | `IDENT/NUMBER` 保留 `lexeme`；关键字与运算符只保留 `kind` |
| AST 纯净 | 不含文法变换痕迹（项集/合并产生的辅助结构不得出现在 AST 里） |
| AST 所有权 | 节点由 `AstArena` 统一分配与释放；解析器不手动 `delete`，指针在 arena 生命周期内稳定 |
| TAC 文本格式 | 由 `format(const Quad&)` 决定（`t1 = a + b`、`L1:`、`ifFalse t1 goto L2`），黄金文件按此比对 |
| 诊断 | 一律走 `Diagnostic`，禁止 `printf` 到 stderr 了事；**错误码见 §7** |
| 临时量与标号 | TAC 的 `t1..`、`L1..` 与用户标识符分命名空间 |

---

## 7. 错误码约定

| 前缀 | 类别 | 例 |
|---|---|---|
| `E1xxx` | 词法错误 | `E1001` 非法字符、`E1002` 未闭合注释 |
| `E2xxx` | 语义错误 | `E2001` 重复定义、`E2002` 使用未声明、`E2003` read 参数非标识符 |
| `E3xxx` | 语法错误 | `E3001` 期望 token 不匹配、`E3002` 意外文件结束 |
| `W2xxx` | 语义警告 | `W2001` 使用前未赋值、`W2002` 除零常量、`W2003` 未使用变量 |
| `E9xxx` | 生成器输入错误（构建期工具，不是源码诊断） | `E9001` 规则/文法文件语法错或规则名未映射 |

新增错误码要在 PR 里同时更新 `docs/error-codes.md`，并补一条 `tests/errors/` 并及时通知。

---

## 8. 协作规范

### 8.1 分支与合并

- `main` 受保护：**禁止直接 push**，只能走 PR；PR 至少 1 人 review（不是自己），CI 绿才可合。
- 分支：`feat/<模块>-<要点>`、`fix/<问题>`、`test/<对象>`、`docs/<章节>`，存活 ≤ 3 天。
- 合并方式：squash merge，合完删分支。
- 每天至少一次合并到 `main`；`main` 必须随时可构建、测试可跑（**不许红着过夜**）。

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
## 自查：`- [ ]` 单元测试 `- [ ]` 全量 ctest `- [ ]` 文档已同步
```

### 8.4 合并前查项

- [ ] 有对应 Issue，PR 描述写清"改了什么/为什么/怎么测"
- [ ] 新增或修改的行为有单测；错误路径有 `tests/errors/` 用例
- [ ] `ctest` 全绿；`mc --selftest` 通过
- [ ] 契约（§6）若变动，三处（lexgen/parsegen/ir）同步，并通知全员
- [ ] `gen/` 已用 `mc-gen` 重新生成（不是手改的）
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
