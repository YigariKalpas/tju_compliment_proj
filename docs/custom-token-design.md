# 自定义 token 声明与统一编号设计（#23 增强）

> 状态：#23 已按本设计实现，实际接口、生成物与验证见 [custom-tokens.md](custom-tokens.md)。本文件保留设计与评审依据；本设计不改动 `Token`/`Scanner` 契约，也不改变 `specs/mini-c.lex`、`specs/mini-c.y` 与既有输出。

## 1. 背景与现状

当前 mini-C 的 token 体系分散在四处：

| 位置 | 现状 | 问题 |
|---|---|---|
| `src/front/token.h` | 固定的 `enum class TokenKind`（`KwInt`…`Semi`、`Eof`、`Error` 共 28 值） | 新 token 必须修改公共头文件 |
| `src/lexgen/codegen.cpp` | `token_kind_of()` / `keyword_kind_of()` 已委托 `front/token.*` 的固定表；未映射即 `E9001` | 当前只支持内建名称，生成器不能识别自定义 token |
| `src/front/token.cpp` | 固定表已有 `grammar_name`（ACTION 列名）、`to_string`（显示文本）、`token_kind_by_name`、`keyword_kind` 查询（#42） | 表仍是编译期固定数组，未由 `.lex` 生成 |
| `src/parsegen/grammar.cpp` | 文法读取允许 `[A-Za-z_][A-Za-z0-9_]*` 的自定义符号名，文法 ID 与运行时 `TokenKind` **不相等** | 后续解析驱动需要显式映射，目前映射只覆盖内建 mini-C token |

`specs/mini-c.lex` 当前有 22 条规则（含 `WS`、`COMMENT` 两条 skip），6 个关键字（`int if else while read write`），1 个 `IDENT`，其余为运算符/界符；`specs/mini-c.y` 声明 26 个终结符，恰好与运行时 26 个 token（20 个非 skip 规则 + 6 个关键字）同名对应。`Eof`/`Error` 是内部 token，不进入 `.y` 的 `%token`。

现有声明方式（沿用、不新增重复语法）：

- `.lex` 的一行 `TOKEN <正则式>` 声明一个扫描规则及其 token 名；`TOKEN` 为 `%skip` 声明的规则名时为跳过 token，不产出运行时 token；
- `.lex` 的 `%keyword word ...` 声明关键字 token，token 名称取关键字原文（如 `int`）；
- `.y` 的 `%token NAME ...` 声明文法终结符名称；
- `Eof`、`Error` 为保留名称，不能在声明中使用。

**本设计决定的声明格式**：不新增第二套 `%token` 清单，继续以 `.lex` 的规则行/`%keyword` 作为运行时 token 的唯一声明来源；`.y` 的 `%token` 使用同名引用。这样“名称冲突/重复声明/未知名称”都有唯一可判定的来源，也保持现有两个 spec 文件不变。

## 2. 目标与不变量

目标：

1. 在 `.lex` 中新增一个规则名即可声明新 token；在 `%keyword` 中新增一个词即可声明新关键字；生成、扫描、格式化与后续小文法识别都使用同一套名称与编号。
2. 编号完全确定：按 `.lex` 文件的行列顺序，不依赖哈希遍历、文件系统顺序或构建机器。
3. 重复声明、非法名称、关键字与规则名冲突、`.y %token` 引用未声明的运行时名称都给出带位置的 `E9001` 诊断，且失败时不留下半成品生成物。
4. 已有 mini-C 行为与输出兼容：`specs/mini-c.lex`、`specs/mini-c.y` 不变，已有 token 输出、黄金文件、`Eof`/`Error`、skip 行为、`Token` 结构体形状不变。

不变量：

- `struct Token { TokenKind kind; std::string lexeme; int line, col; int ival; };` 不变；
- 现有 28 个 `TokenKind` 枚举名与数值不变（`KwInt=0` … `Semi=25`、`Eof=26`、`Error=27`）；
- 现有 `format(const Token&)` 输出不变（Ident/Number/Error 保留词素，关键字与运算符不重复词素）；
- `Scanner` 接口、`make_scanner`、`lexer_tables()` 形状不变；skip 仍是 `-2`，无接受态仍是 `-1`；
- skip 规则（`WS`、`COMMENT`）不获得 `TokenKind`，也不进入 `.y` 的终结符映射；
- 生成物可由 `mc-gen` 重建，重复生成逐字节一致。

## 3. 确定性编号与共享表

### 3.1 编号规则

1. **内建段**：固定 0–27 的保留名称/编号，与当前 `TokenKind` 同名同值。生成器内置这张固定表，保证旧 token 的编号与格式不漂移；不要求每份 `.lex` 都声明全部内建名称，只使用其中实际声明的名称。
2. **自定义段**：从 28 开始，按 `.lex` **源文件行、列统一顺序**首次声明分配（同一行从左到右）：
   - `%keyword` 行中的词按出现列顺序参与排序，规则行 `TOKEN <正则>` 按其 TOKEN 的列位置参与排序，因此两者可以交错；
   - `%skip` 规则名只参与 `%skip` 完整性与规则存在性校验，不分配 token 编号；
   - 已声明过的名称不重复分配；内建名称在 `.lex` 中声明时绑定其保留编号，再次以任何形式声明视为重复/冲突；
   - 只有实际声明的非 skip 名称可被 `.y` 的 `%token` 引用；未在本次 `.lex` 声明的内建名称（即使编号已保留）也不能被 `.y` 引用。
3. 内建名与自定义名都必须是 `[A-Za-z_][A-Za-z0-9_]*`；`Eof`、`Error` 保留，声明即报错。
4. 确定性示例：若 `PERCENT` 规则行位于 `%keyword times` 之前（按行列顺序更靠前），则 `PERCENT=28`、`times=29`；若 `%keyword times` 在前、`PERCENT` 规则在后，则 `times=28`、`PERCENT=29`。两份输入分别重复生成结果一致。
5. 同一份 `.lex` 重复生成、哈希表实现变化、不同机器上生成，名称→编号映射逐字节一致；生成文件中不写时间戳或指针值。

### 3.2 生成物与共享查询

在现有 `gen/lexer.gen.cpp` 之外新增：

- `gen/token_kinds.gen.h`：由内建固定枚举 + 自定义追加枚举组成，供 `src/front/token.h` 包含。内建枚举保持原名原值；自定义枚举**按编号生成安全名称**（例如 `Custom28`，不以双下划线或 `_ + 大写字母` 开头，避免 `_X`、`A__B` 等输入生成 C++ 保留标识符），原始声明名只保存在名称表中。`TokenKind` 仍是 `enum class TokenKind`，`Token.kind` 的类型不变。
- `gen/token_table.gen.cpp`（或同内容的 `.gen.h`）：提供名称↔编号、关键字表以及计数的只读查询函数，供 `to_string`、`keyword_kind`、解析驱动共享。
- 共享表必须**分别保存 `grammar_name` 和 `display_text`**，不能把两者合成一个函数；这与 #42 的当前 mini-C 固定表一致：

```cpp
const char* grammar_name(TokenKind kind);                 // ACTION 列名；Eof -> "$"；Error/无效 kind -> nullptr
const char* to_string(TokenKind kind);                    // dump/诊断显示文本（display_text）；Eof -> "<eof>" 等
std::optional<TokenKind> token_kind_by_name(std::string_view name);  // 按文法名反查，含 "$"；未知返回 nullopt
std::optional<TokenKind> keyword_kind(std::string_view text);         // 按关键字原文反查，大小写敏感
```

- `grammar_name`：普通终结符使用 `.y` 名称（如 `PLUS`、`ASSIGN`），`Eof` 单独映射为 `$`；`Error` 停止解析，不查询表；skip 不进表。
- `display_text`/`to_string`：现有 `format`/dump 继续使用显示文本（`PLUS` 显示 `+`、`ASSIGN` 显示 `=`，黄金输出不变）；自定义普通 token 显示其声明名（不追加 `lexeme`），`Token.lexeme` 仍保留源码原文；自定义关键字显示关键字原文。
- 运行时不再手写 switch/if：`to_string`、`keyword_kind`、`grammar_name`、`token_kind_by_name` 由生成的 token 表实现（`front/token.cpp` 只保留 `format`）；`lexgen` 代码生成器运行时使用自己解析出的动态 `TokenTable` 写入数字编号，不再包含硬编码映射。
- **生成物集合与替换粒度**：新增 `gen/token_kinds.gen.h`、`gen/token_table.gen.cpp`，与原有 `gen/lexer.gen.cpp`、`gen/parser.gen.cpp` 一起构成一套版本化生成物；整套文件的替换与失败回滚必须覆盖全套文件，不能只替换其中一部分，避免旧新版本混用。

### 3.3 生成期与运行时的分工

- **生成期（`mc-gen`）**：`lexgen` 从 `.lex` 建立动态 `TokenTable`（名称、编号、是否关键字、是否 skip、声明位置），用它生成 `lexer.gen.cpp` 与 token 表生成物；`parsegen` 生成分析表/解析驱动时接收同一张表，把 `.y` 的终结符名称映射为运行时编号，并生成对应的名称查表/常量。新 token/关键字在生成器进程内即可识别，不依赖编译进 `mc-gen` 的旧枚举。
- **运行期（被测程序/`mc`）**：编译 `gen/token_kinds.gen.h` 与 token 表；扫描器返回生成的 `TokenKind`；解析驱动按生成映射消费 token；`format`/诊断使用同一名称表。
- **接口传递（已确认）**：`parsegen` 采用**进程内传 `const TokenTable&` 的 `generate` 重载**，由 `mc-gen` 在 lexgen 后传入同一张表，用 `%token` 校验未知名称；保留现有三参数 `generate(grammarPath, outDir, diags)` 入口用于独立文法测试，不改变已有调用方。不引入共享 manifest，也不在 parsegen 中硬编码第二份 token 表。`mc-gen` 沿用 #42 的 ACTION 列名（`grammar_name`）口径。
- **失败写出顺序**：`mc-gen` 必须先在内存或临时目录完成 lexgen/parsegen 两端的校验与生成，全部成功后再替换目标目录；替换失败要能回滚。任何规则错误、文法错误、冲突或 `.y` 未知名称失败时，目标目录原有全套生成物（含 `token_kinds.gen.h`、`token_table.gen.cpp`）必须逐字节不变；逐文件替换不是跨文件原子事务，若替换或回滚不完整，必须保留 `.backup/` 中的唯一旧副本并在诊断中报告路径。该项与 #41 的生成器失败口径一致，由 #41 收口实现与回归。

## 4. 诊断规则

所有声明/映射类生成器输入错误统一沿用 `E9001`（见 `docs/error-codes.md`），带行列写入 `DiagnosticSink`；生成失败返回 `false`/`nullopt`，不覆盖旧生成物。退出码统一为：成功 `0`；规则/文法/声明/冲突/未知名称/读写等可诊断生成错误 `1`（并输出 `E9001` 等诊断）；未预期异常 `3`。任何失败（含 `.y` 未知名称）时目标目录内**全套**旧生成物（`lexer.gen.cpp`、`parser.gen.cpp`、`token_kinds.gen.h`、`token_table.gen.cpp` 等）必须逐字节不变；替换失败必须回滚，回滚不完整时保留备份并报告路径。

| 场景 | 触发条件 | 位置 |
|---|---|---|
| 重复规则名 | 两条规则行使用相同 `TOKEN`（包括重复内建规则名） | 第二条规则行（列取 TOKEN 起点） |
| 重复关键字 | `%keyword` 中同一词出现两次 | 重复词所在行/列 |
| 名称冲突 | 关键字词与规则名相同；或规则/关键字使用 `Eof`/`Error` 等保留名；或同一内建名在非对应位置声明 | 后出现的声明处 |
| 非法名称 | 规则名或关键字词不匹配 `[A-Za-z_][A-Za-z0-9_]*` | 该词所在行/列 |
| 未知 `%skip` 规则 | `%skip` 引用了不存在的规则名 | 对应 `%skip` 声明（若无法精确到词，至少行号） |
| `.y` 引用未知 token | `%token NAME` 在本次 `.lex` 已声明的非 skip 运行时名称表中不存在（拼错、未声明或被 skip） | `.y` 的 `%token` 声明处 |
| 普通文法声明错误 | `%token` 重复、产生式引用未声明符号等 | 沿用 `parsegen`/grammar reader 现有 `E9001` 行为 |

说明：`.y` 的 `%token` **不要求**与 `.lex` 的全部声明集合完全相等（小文法可以只使用子集）；但用到的每个终结符都必须属于本次 `.lex` 实际声明的非 skip 名称。`.lex` 中未被任何文法使用的已声明 token 合法。

## 5. 兼容性设计

- `specs/mini-c.lex`、`specs/mini-c.y` 不改；生成器为内建名称保留固定编号和 `to_string` 文案，因此 `gen/lexer.gen.cpp` 的 `kindByState`/`transition`/`keywords` 数值不变，现有 26 个终结符与 6 个关键字输出不变。
- `Token`/`Scanner`/`format` 契约保持不变；`Ident`、`Number`、`Error` 继续保留词素，关键字/运算符继续不重复词素。`grammar_name` 与 `display_text` 分离：`PLUS` 查 ACTION 的 `PLUS` 列、显示/黄金格式为 `+`；`Eof` 文法名 `$`、显示 `<eof>`；`Error` 停止解析，skip 不进表。
- **AST/解析驱动语义**：解析与下游以 `TokenKind` 为准；AST 运算符节点（如 `Binary`）必须取共享显示文本（`to_string(kind)`），不得直接使用 `token.lexeme`；`Ident`/`IntLit`/变量声明名等字面量/标识符仍保留源码词素。规则变化实验中拼写与显示文本不同的规则（如 `EQ`/`ASSIGN` 同形、`PLUS`/`MINUS` 交换）必须让 AST/TAC 跟随识别出的 `TokenKind`，不得因词素拼写改变语义。
- 自定义普通 token 的显示名采用其声明名（不追加 `lexeme`，与现有运算符风格一致），`Token.lexeme` 保留源码原文；自定义关键字的显示名为关键字原文。此约定写入 `docs/error-codes.md` 相关说明与 `docs/custom-tokens.md`（实施时创建），并在黄金用例中固定。
- 生成的枚举使用按编号的安全名称追加（如 `Custom28`），原有 C++ 代码中所有 `TokenKind::KwInt` 等符号继续可用；`mc-gen` 通过动态表生成新代码，不要求重新编译生成器才能识别新名称。
- 漂移测试：不仅检查 `lexer.gen.cpp`，也检查 `token_kinds.gen.h` 与 token 表生成物与每次重新生成的输出逐字节一致；`specs/mini-c.*` 的既有测试、黄金文件、规则实验脚本在自定义扩展后仍通过。

## 6. 新增一个 token 与一个关键字的验收样例（设计）

独立规则副本中（故意让 `PERCENT` 规则行位于 `%keyword times` 之前，以验证交错声明的编号顺序）：

```text
%keyword int if else while read write
%skip WS COMMENT
IDENT       [A-Za-z_][A-Za-z0-9_]*
NUMBER      [0-9]+
PERCENT     %
%keyword times
...
```

对应小文法 `.y`：

```text
%start Expr
%token NUMBER PERCENT times
Expr : NUMBER PERCENT NUMBER
     | NUMBER times NUMBER ;
```

验收步骤：

1. 生成：`mc-gen` 成功产出 token 表、词法表和该小文法的分析表/驱动；按源文件行列顺序，`PERCENT=28`、`times=29`。把 `%keyword times` 移到 `PERCENT` 规则之前，二者编号对调（`times=28`、`PERCENT=29`）。
2. 扫描与显示：
   - `5%3` 的扫描结果为 `Token(Number, "5")`、`Token(PERCENT, "%")`、`Token(Number, "3")`、`Eof`；`PERCENT` 的 `Token.lexeme` 保留原文 `"%"`。
   - `format` 文本为 `1:1 NUMBER 5`、`1:2 PERCENT`、`1:3 NUMBER 3`、`1:4 <eof>`（普通自定义 token 显示声明名、不追加词素，与 §5 一致）。
   - `5 times 3` 中 `times` 为关键字 token（`Token(times, "times")`，format 显示 `times`），`timesx` 仍为 `IDENT`。
3. 小文法识别：`5%3` 与 `5 times 3` 均识别为 `Expr`；改回原 mini-C 规则后所有既有测试与黄金输出不变。
4. 失败路径：重复 `PERCENT` 规则、重复 `times` 关键字、把 `times` 同时写成规则名、`.y` 写 `%token PERCENTX` 或引用本次 `.lex` 未声明的名称，均在预期行列报 `E9001` 并以退出码 1 失败；预置旧 `lexer.gen.cpp`、`parser.gen.cpp`、`token_kinds.gen.h`、`token_table.gen.cpp` 时失败前后哈希全部不变，替换失败可回滚。

## 7. 测试计划

- **token 声明/编号单元测试**：内建 28 值保持；自定义规则/关键字按 `.lex` 行列顺序统一编号（含 `PERCENT`/`times` 两种先后顺序）；内建子集 `.lex` 只暴露实际声明名称；重复声明、关键字/规则冲突、保留名、非法名称、未知 `%skip`、`.y %token` 未知名称的 `E9001` 与行列；`%keyword` 大小写敏感；同输入重复生成一致。
- **共享表与映射测试**：`grammar_name`/`display_text` 分离；26 个 mini-C 终结符逐项核对；`PLUS` 查 `PLUS` 列并显示 `+`、`Eof` 映射 `$`、`Error` 停止解析、skip 不进表；`token_kind_by_name(grammar_name(k)) == k`；未知名称返回 `nullopt`。
- **生成物漂移测试**：`lexer.gen.cpp`、`token_kinds.gen.h` 与 token 表生成物均与重新生成结果一致。
- **兼容回归**：现有 `mc_tests` 全量、黄金 token、规则变化实验脚本、`mc --selftest`、`mc-gen --version`；确认 `specs/`、`gen/lexer.gen.cpp` 数值无变化。
- **端到端小文法**：第 6 节样例的扫描与解析结果对照手算；验证 `timesx` 不被误判为关键字、`%` 不被拆成其他 token；区分 Token 种类+lexeme 与 `format` 显示文本。
- **失败写出与回滚**：规则/文法错误、冲突、`.y` 未知名称失败时退出码为 1、诊断含 `E9001`，且 `lexer.gen.cpp`、`parser.gen.cpp`、`token_kinds.gen.h`、`token_table.gen.cpp` 等全套旧生成物逐字节不变；替换失败可回滚（与 #41 联调）。
- **运算符语义回归**：AST 的运算符节点使用 `TokenKind` 的规范显示文本而非 `token.lexeme`；补充词素与显示文本不同的规则变化样例（如实验 05 的 `EQ`/`ASSIGN` 同形规则、`PLUS`/`MINUS` 交换），核对 AST/TAC 语义跟随 `TokenKind`，同时 `Ident`/`IntLit` 仍保留源码词素（与 #42/PR #43 口径一致）。
- **跨平台/格式**：Windows MSVC、Linux GCC/Clang、macOS Clang 的 CI 与 clang-format 23.1.5 检查通过。

## 8. 实施范围、顺序与风险

实施范围（仅 #23 获批后）：

- 新增共享动态 `TokenTable` 结构与 `.lex` 声明校验/行列排序编号（`src/lexgen` 或 `src/common`，具体归属与 A/B 分工确认）；
- 修改 `lexgen/codegen.cpp` 去掉硬编码映射并生成 token 表/枚举；新增生成物与 CMake 接入；
- 修改 `front/token.h`（包含生成枚举）、`front/token.cpp`（只保留 `format`，查询由生成表提供）、`front/scanner.cpp`（使用生成的编号/关键字表）；
- 与 B 对齐 `parsegen` 的 `const TokenTable&` `generate` 重载，保留三参数入口，更新解析驱动使用共享编号；
- 与 D 对齐 #41 的失败写出顺序：先在内存/临时目录完成两端校验与生成，全部成功后再替换并支持回滚；
- 测试、`docs/error-codes.md`、新的 `docs/custom-tokens.md`、README 与漂移检查更新。

风险与缓解：

- **枚举/生成物引导顺序**：生成头文件必须像 `gen/lexer.gen.cpp` 一样随仓库提交；首次实现先在本地用工具生成并提交，再编译验证；CMake Include 路径沿用现有 `src`/生成目录布局。
- **公共头文件变动影响 C/D**：`TokenKind` 类型和 `Token` 结构不变，只扩展枚举并在 C 的语义/IR 代码中使用现有枚举名；实施前在 #23 评论中通知 B/C/D 并请 D 复核 CLI/页面输出。
- **parsegen 接口变更**：采用 `const TokenTable&` 重载并保留三参数入口；与 B 的 #13/#14 合并窗口错开，避免接口冲突。
- **生成器不能依赖自身未生成的新枚举**：`mc-gen` 内始终用动态 `TokenTable` 完成名称→编号转换，生成的 `TokenKind` 仅供被编译的扫描器/解析器使用。
- **失败写出**：与 #41 协调，先用临时目录/内存生成再备份替换；覆盖 `lexer.gen.cpp`、`parser.gen.cpp`、`token_kinds.gen.h`、`token_table.gen.cpp` 全套生成物的替换与失败回滚（逐文件替换不是跨文件原子事务；回滚不完整时保留 `.backup/` 并报告路径），退出码按 0/1/3 统一，避免语法表失败时旧词法文件已被覆盖。
- **增强不阻塞核心**：本设计文档不进入 `src/`、`gen/` 或 `specs/`；实现分支基于已完成的解析器/Token 映射，待上游 PR 合并后同步 develop 复验，不改变主干冻结内容。

## 9. 评审确认结论（原开放问题已答复）

以下为 @fangluyang7-debug 在 PR #38 复核中的确认结果，以及 @mark03109 在 PR #38（`1aaa18b`）复核与 PR #43 评审中的补充确认：

1. 接受“扩展 `TokenKind` 的生成枚举、保留内建 0–27 数值/文案、`Token` 结构与 `Scanner` 契约不变”的方案。
2. 自定义枚举采用按编号的安全名称（如 `Custom28`），不直接用原始名称做 C++ 标识符，避免 `_X`、`A__B` 等产生保留标识符；原始名称保留在共享表中。
3. `parsegen` 采用进程内 `const TokenTable&` 的 `generate` 重载，保留三参数入口供独立文法测试；`mc-gen` 传表校验 `%token`，沿用 #42 的文法名口径，不增加共享 manifest。
4. 所有声明/映射错误沿用 `E9001`，带行列位置。
5. 自定义普通 token 的 `format` 显示声明名，`Token.lexeme` 仍保留源码原文；关键字显示原文。
6. 生成器退出码统一：成功 0；可诊断的生成错误 1（输出诊断）；未预期异常 3（与 #41 一致）。
7. `token_kinds.gen.h`、`token_table.gen.cpp` 等新增生成物与 `lexer.gen.cpp`、`parser.gen.cpp` 一并纳入替换与回滚测试：回滚完整时旧产物整套逐字节不变，回滚不完整时保留备份并报告路径。
8. 解析/下游 AST 语义以 `TokenKind` 为准：AST 运算符节点取规范显示文本（`to_string(kind)`），不直接使用 `token.lexeme`；`Ident`/`IntLit`/声明名仍保留源码词素。该口径与 PR #43 评审中 D 指出的规则变化场景一致。

本文件作为 #23 设计依据；实现按上述口径落地，实际接口、生成命令与验证结果见 [custom-tokens.md](custom-tokens.md)。
