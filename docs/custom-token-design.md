# 自定义 token 声明与统一编号设计（#23 增强）

> 状态：设计稿，尚未实现。核心链路通过 #20 验收后按余量评估是否实施；本设计不改动当前冻结的 `Token`/`Scanner` 契约，也不改变 `specs/mini-c.lex`、`specs/mini-c.y` 与既有输出。

## 1. 背景与现状

当前 mini-C 的 token 体系分散在四处：

| 位置 | 现状 | 问题 |
|---|---|---|
| `src/front/token.h` | 固定的 `enum class TokenKind`（`KwInt`…`Semi`、`Eof`、`Error` 共 28 值） | 新 token 必须修改公共头文件 |
| `src/lexgen/codegen.cpp` | `token_kind_of()` / `keyword_kind_of()` 用硬编码表把规则名/关键字映射到枚举整数；未映射即 `E9001` | 生成器不能识别自定义 token；与运行时枚举重复维护 |
| `src/front/token.cpp` | `to_string()`、`keyword_kind()` 硬编码 switch/if | 与生成表可能漂移 |
| `src/parsegen/grammar.cpp` | 文法读取允许 `[A-Za-z_][A-Za-z0-9_]*` 的自定义符号名，文法 ID 与运行时 `TokenKind` **不相等** | 后续解析驱动需要显式映射，当前还没有共享名称/编号表 |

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
2. 编号完全确定：不依赖哈希遍历、文件系统顺序或构建机器。
3. 重复声明、非法名称、关键字与规则名冲突、`.y %token` 引用未知运行时名称都给出带位置的 `E9001` 诊断，且失败时不留下半成品生成物。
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

1. **内建段**：固定 0–27 的保留名称/编号，与当前 `TokenKind` 同名同值。生成器内置这张固定表，保证旧 token 的编号与格式不漂移。
2. **自定义段**：从 28 开始，按 `.lex` 自上而下的**首次声明顺序**分配：
   - 先处理 `%keyword` 行（单词按出现顺序）；
   - 再处理 `TOKEN <正则>` 规则行（跳过 `%skip` 规则）；
   - 已声明过的名称不重复分配；内建名称必须恰好在对应位置使用一次（规则行声明 `IDENT`/`NUMBER`/运算符名，`%keyword` 声明 `int` 等 6 个词），其他位置再次使用视为重复/冲突；
   - `%skip` 规则名只参与 `%skip` 完整性与规则存在性校验，不分配 token 编号。
3. 内建名与自定义名都必须是 `[A-Za-z_][A-Za-z0-9_]*`；`Eof`、`Error` 保留，声明即报错。
4. 同一份 `.lex` 重复生成、哈希表实现变化、不同机器上生成，名称→编号映射逐字节一致；生成文件中不写时间戳或指针值。

### 3.2 生成物

在现有 `gen/lexer.gen.cpp` 之外新增：

- `gen/token_kinds.gen.h`：由内建固定枚举 + 自定义追加枚举组成，供 `src/front/token.h` 包含。内建枚举保持原名原值；自定义枚举使用可预测的 `Custom_<名字>`（`<名字>` 本身已是合法标识符），避免与现有枚举/宏冲突。`TokenKind` 仍是 `enum class TokenKind`，`Token.kind` 的类型不变。
- `gen/token_table.gen.cpp`（或同内容的 `.gen.h`）：提供名称↔编号、关键字表以及计数的只读查询函数，供 `to_string`、`keyword_kind`、解析驱动共享。

建议的共享只读接口（实际名称由实现时与 B/D 对齐）：

```cpp
const char* token_name(TokenKind kind);                 // 现有 to_string 可委托给它
std::optional<TokenKind> token_kind_by_name(std::string_view name);
std::optional<TokenKind> keyword_kind(std::string_view text);
```

运行时 `token.cpp` 不再手写 switch/if：`to_string` 委托 `token_name`，`keyword_kind` 查生成关键字表；`lexgen` 代码生成器运行时使用自己解析出的动态 `TokenTable` 写入数字编号，不再包含 `token_kind_of()`/`keyword_kind_of()` 的硬编码映射。

### 3.3 生成期与运行时的分工

- **生成期（`mc-gen`）**：`lexgen` 从 `.lex` 建立动态 `TokenTable`（名称、编号、是否关键字、是否 skip、声明位置），用它生成 `lexer.gen.cpp` 与 token 表生成物；`parsegen` 生成分析表/解析驱动时接收同一张表，把 `.y` 的终结符名称映射为运行时编号，并生成对应的名称查表/常量。新 token/关键字在生成器进程内即可识别，不依赖编译进 `mc-gen` 的旧枚举。
- **运行期（被测程序/`mc`）**：编译 `gen/token_kinds.gen.h` 与 token 表；扫描器返回生成的 `TokenKind`；解析驱动按生成映射消费 token；`format`/诊断使用同一名称表。
- **接口传递**：`parsegen` 目前是 B 线的 `generate(grammarPath, outDir, diags)` 占位接口。实施时建议增加可选的共享 `TokenTable` 参数/重载（由 `mc-gen` 在 lexgen 后传入），或由 `mc-gen` 先写出共享 manifest 再由 parsegen 读取；**无论选哪种，都不在 parsegen 中硬编码第二份 token 表**。具体签名在实施前与 B 确认，避免破坏 #13/#14 的现有接口。

## 4. 诊断规则

所有声明/映射类生成器输入错误沿用既有 `E9001`（见 `docs/error-codes.md`），写 `DiagnosticSink`，位置尽量精确到 `.lex`/`.y` 的行与列；生成失败返回 `false`/`nullopt`，不写出或覆盖本次目标生成物，`mc-gen` 以非 0 退出。

| 场景 | 触发条件 | 位置 |
|---|---|---|
| 重复规则名 | 两条规则行使用相同 `TOKEN`（包括重复内建规则名） | 第二条规则行（列取 TOKEN 起点） |
| 重复关键字 | `%keyword` 中同一词出现两次 | 重复词所在行/列 |
| 名称冲突 | 关键字词与规则名相同；或规则/关键字使用 `Eof`/`Error` 等保留名；或同一内建名在非对应位置声明 | 后出现的声明处 |
| 非法名称 | 规则名或关键字词不匹配 `[A-Za-z_][A-Za-z0-9_]*` | 该词所在行/列 |
| 未知 `%skip` 规则 | `%skip` 引用了不存在的规则名 | 对应 `%skip` 声明（若无法精确到词，至少行号） |
| 规则/关键字未映射 | 规则名/关键字无法进入共享表（沿用现有 `E9001` 语义） | 规则行/关键字行 |
| `.y` 引用未知 token | `%token NAME` 在共享运行时表中不存在（例如拼错或只写了自定义规则但漏了对应关系） | `.y` 的 `%token` 声明处 |
| 普通文法声明错误 | `%token` 重复、产生式引用未声明符号等 | 沿用 `parsegen`/grammar reader 现有 `E9001` 行为 |

说明：`.y` 的 `%token` **不要求**与 `.lex` 的 token 集合完全相等（小文法可以只使用子集）；但用到的每个终结符都必须能在共享运行时表中找到名称。`.lex` 中未被任何文法使用的 token 合法（例如完整 mini-C 词法配一个只解析数字的小文法）。

## 5. 兼容性设计

- `specs/mini-c.lex`、`specs/mini-c.y` 不改；生成器为内建名称保留固定编号和 `to_string` 文案，因此 `gen/lexer.gen.cpp` 的 `kindByState`/`transition`/`keywords` 数值不变，现有 26 个终结符与 6 个关键字输出不变。
- `Token`/`Scanner`/`format` 契约保持不变；`Ident`、`Number`、`Error` 继续保留词素，关键字/运算符继续不重复词素。自定义普通 token 的显示名采用其声明名（不追加 `lexeme`，与现有运算符风格一致）；自定义关键字的显示名为关键字原文。此约定写入 `docs/error-codes.md` 相关说明与 `docs/custom-tokens.md`（实施时创建），并在黄金用例中固定。
- 生成的枚举使用 `Custom_<名字>` 追加，原有 C++ 代码中所有 `TokenKind::KwInt` 等符号继续可用；`mc-gen` 通过动态表生成新代码，不要求重新编译生成器才能识别新名称。
- 漂移测试：不仅检查 `lexer.gen.cpp`，也检查 `token_kinds.gen.h` 与 token 表生成物与每次重新生成的输出逐字节一致；`specs/mini-c.*` 的既有测试、黄金文件、规则实验脚本在自定义扩展后仍通过。

## 6. 新增一个 token 与一个关键字的验收样例（设计）

独立规则副本中：

```text
%keyword int if else while read write times
%skip WS COMMENT
IDENT       [A-Za-z_][A-Za-z0-9_]*
NUMBER      [0-9]+
PERCENT     %
...
```

对应小文法 `.y`：

```text
%start Expr
%token NUMBER PERCENT times
Expr : NUMBER PERCENT NUMBER
     | NUMBER times NUMBER
```

验收步骤：

1. 生成：`mc-gen` 成功产出 token 表、词法表和该小文法的分析表/驱动；`PERCENT`、`times` 获得 28 起的确定编号。
2. 扫描：`5%3` → `NUMBER 5`、`PERCENT %`、`NUMBER 3`；`5 times 3` 中 `times` 为关键字 token，`timesx` 仍为 `IDENT`；`format` 输出与约定一致。
3. 小文法识别：`5%3` 与 `5 times 3` 均识别为 `Expr`；改回原 mini-C 规则后所有既有测试与黄金输出不变。
4. 失败路径：重复 `PERCENT` 规则、重复 `times` 关键字、把 `times` 同时写成规则名、`.y` 写 `%token PERCENTX`，均在预期行列报 `E9001`，且不覆盖旧生成物。

## 7. 测试计划

- **token 声明/编号单元测试**：内建 28 值保持；自定义规则/关键字按首次声明顺序编号；重复声明、关键字/规则冲突、保留名、非法名称、未知 `%skip`、`.y %token` 未知名称的 `E9001` 与行列；`%keyword` 大小写敏感；同输入重复生成一致。
- **生成物漂移测试**：`lexer.gen.cpp` 与 token 表/枚举生成物均与重新生成结果一致；编译后的 `TokenKind` 与名字表互逆（`token_kind_by_name(token_name(k)) == k`）。
- **兼容回归**：现有 `mc_tests` 全量、黄金 token、规则变化实验脚本、`mc --selftest`、`mc-gen --version`；确认 `specs/`、`gen/lexer.gen.cpp` 数值无变化。
- **端到端小文法**：第 6 节的 `PERCENT` + `times` 样例，扫描输出与解析结果对照手算；验证新的关键字不会把 `timesx` 误判为关键字，新的 `%` 不会被拆成其他 token。
- **跨平台/格式**：Windows MSVC、Linux GCC/Clang、macOS Clang 的 CI 与 clang-format 23.1.5 检查通过。

## 8. 实施范围、顺序与风险

实施范围（仅 #23 获批后）：

- 新增共享 `TokenTable` 结构与 `.lex` 声明校验/编号（`src/lexgen` 或 `src/common`，具体归属与 A/B 分工确认）；
- 修改 `lexgen/codegen.cpp` 去掉硬编码映射并生成 token 表/枚举；新增生成物与 CMake 接入；
- 修改 `front/token.h`（包含生成枚举）、`front/token.cpp`（查询生成表）、`front/scanner.cpp`（使用生成的编号/关键字表）；
- 与 B 对齐 `parsegen` 共享表参数/映射，更新解析驱动使用共享编号；
- 测试、`docs/error-codes.md`、新的 `docs/custom-tokens.md`、README 与漂移检查更新。

风险与缓解：

- **枚举/生成物引导顺序**：生成头文件必须像 `gen/lexer.gen.cpp` 一样随仓库提交；首次实现先在本地用工具生成并提交，再编译验证；CMake Include 路径沿用现有 `src`/生成目录布局。
- **公共头文件变动影响 C/D**：`TokenKind` 类型和 `Token` 结构不变，只扩展枚举并在 C 的语义/IR 代码中使用现有枚举名；实施前在 #23 评论中通知 B/C/D 并请 D 复核 CLI/页面输出。
- **parsegen 接口变更**：采用重载/可选参数或共享 manifest，保留旧调用签名；与 B 的 #13/#14 合并窗口错开，避免接口冲突。
- **生成器不能依赖自身未生成的新枚举**：`mc-gen` 内始终用动态 `TokenTable` 完成名称→编号转换，生成的 `TokenKind` 仅供被编译的扫描器/解析器使用。
- **增强不阻塞核心**：本设计文档不进入 `src/`、`gen/` 或 `specs/`；核心验收前不实现代码，若时间不足则仅保留本设计供后续评估。

## 9. 需团队确认的开放问题

1. 是否接受“扩展 `TokenKind` 的生成枚举、保留内建数值/文案、`Token` 结构不变”的方案？（备选方案是固定枚举 + 通用 `Custom` kind，但会削弱强类型并影响现有 `to_string`/解析映射，不推荐。）
2. 自定义 token 的生成枚举命名采用 `Custom_<名字>` 是否可接受？
3. `parsegen` 共享表采用新增参数还是共享生成 manifest？（需 B 确认）
4. 所有声明错误统一使用 `E9001` 是否合适，还是需要登记新的生成器错误码？
5. 自定义普通 token 的 `format` 显示声明名是否可接受（与现有运算符展示风格一致）？

以上问题确认前，本文件只作为设计依据，不改动现有实现与契约。
