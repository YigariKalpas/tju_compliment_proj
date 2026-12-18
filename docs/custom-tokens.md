# 自定义 token 与关键字（#23 实现）

本文件说明 #23 的实际实现、生成物、接口和验证方式；设计依据见
[自定义 token 声明与统一编号设计](custom-token-design.md)。本次不修改
`specs/mini-c.lex`、`specs/mini-c.y` 和既有 mini-C 行为。

## 1. 声明与编号

运行时 token 的唯一声明来源仍是 `.lex`：

- 规则行 `TOKEN <正规式>` 声明普通 token；
- `%keyword word ...` 声明关键字 token（名称就是关键字原文）；
- `%skip NAME ...` 引用的规则不产出 token，也不进入编号表；
- `.y` 的 `%token NAME ...` 使用同名引用，不新增第二套声明语法。

编号规则：

1. 内建 0–27 的名称、数值和显示文本保持不变（`KwInt=0` … `Semi=25`、
   `Eof=26`、`Error=27`）。`.lex` 可以只声明其中实际使用的子集。
2. 自定义 token 从 28 起，按 `.lex` **源文件行、列**统一顺序首次声明编号；
   `%keyword` 的多个词按列顺序参与，`%keyword` 与规则行可交错。
   例如 `PERCENT` 规则行在 `%keyword times` 之前时 `PERCENT=28`、`times=29`；
   交换两行后编号对调。
3. 名称必须匹配 `[A-Za-z_][A-Za-z0-9_]*`；`Eof`、`Error` 保留，不能声明；
   内建名称必须出现在对应位置（内建关键字只能放 `%keyword`，内建规则名只能
   放规则行），且不能作为 skip 规则。
4. `Token.lexeme` 仍保留源码原文。自定义普通 token 的 `format`/`to_string`
   显示声明名（不追加词素），自定义关键字显示关键字原文；`Ident`、`Number`、
   `Error` 的既有显示规则不变。
5. 只有本次 `.lex` 实际声明的非 skip 名称可以出现在 `.y` 的 `%token` 中；
   未声明的内建名称也不能引用。

## 2. 生成物与运行时查询

`mc-gen` 一次生成四份文件，并在全部校验通过后备份旧文件、逐文件替换：

| 文件 | 内容 |
|---|---|
| `gen/lexer.gen.cpp` | 最小化 DFA 的表；`kindByState` 和 `keywords` 使用共享编号 |
| `gen/parser.gen.cpp` | LALR 分析表；ACTION/GOTO 保留 `grammar_name` 列名 |
| `gen/token_kinds.gen.h` | `enum class TokenKind`：内建 0–27 固定枚举名，自定义按编号追加安全名称（如 `Custom28`） |
| `gen/token_table.gen.cpp` | `grammar_name`、`to_string`、`token_kind_by_name`、`keyword_kind` 的共享实现 |

- `front/token.h` 包含生成的 `gen/token_kinds.gen.h`；`Token` 结构体形状、
  `Scanner` 接口、`make_scanner`、`lexer_tables()` 与 `format` 文本格式不变。
- 运行时 `front/token.cpp` 只实现 `format`；名称/编号/显示查询统一由
  `gen/token_table.gen.cpp` 提供。`grammar_name(Eof)` 返回 `$`，
  `grammar_name(Error)` 返回 `nullptr`，skip 不进入查询表。
- 内建 0–27 的 `grammar_name`/`to_string` 始终保留固定文案；但
  `token_kind_by_name`、`keyword_kind` 只反查**本次实际声明**的名称
  （`token_kind_by_name("$")` 仍返回 `Eof`）。
- 生成期 `src/common/token_table.h` 定义动态 `TokenTable`。`lexgen` 用它在
  生成器进程内完成声明校验和名称→编号映射，不再包含硬编码的内建映射；
  `mc_lexgen` 不再链接 `mc_front`，因此生成器可以识别未编译进生成器的新名称。
- `parsegen` 新增
  `generate(grammarPath, outDir, const TokenTable& tokens, DiagnosticSink& diags)`
  重载（原三参数入口保留给独立文法测试）。`mc-gen` 在 lexgen 后把同一张表传入，
  校验所有 `.y %token` 都是本次 `.lex` 实际声明的名称。分析表继续沿用 #42 的
  名称列口径；运行时解析驱动通过生成的共享表 `grammar_name(kind)` 取得列名，
  不再依赖生成器侧的固定枚举或第二份映射。
- 新生成物必须随仓库提交；`.gitattributes` 对 `gen/*.gen.h` 与 `gen/*.gen.cpp`
  固定 LF，保证不同平台逐字节漂移检查一致。

## 3. 诊断与失败写出

声明/映射类输入错误统一使用 `E9001`，带 1 基行列（`%keyword`/`%skip` 的列取
具体词起点，规则行列取 `TOKEN` 起点）：

| 场景 | 位置与示例 |
|---|---|
| 非法名称 | 该名称起点，例如 `%keyword 1bad` 的 `1bad` |
| 重复规则名 | 第二条规则行 |
| 重复关键字 | 第二次出现的词 |
| 关键字与规则名冲突 | 后出现的声明 |
| 使用 `Eof`/`Error` 或内建名称放错位置 | 该声明起点 |
| 未知 `%skip` 规则 | `%skip` 行中对应词 |
| `.y %token` 引用未声明名称 | `.y` 的 `%token` 声明处 |

`mc-gen` 先在目标目录同级的临时目录中完成 lexgen 与 parsegen 的全部校验和
生成；规则错误、冲突、`.y` 未知名称或写出失败（包括关闭输出流时才发现写出失败）
不会改动目标目录。全部新文件生成成功后，`mc-gen` 将目标目录已有的四份旧生成物
备份到临时目录的 `.backup/`，再按 `src/common/artifact_writer.cpp` 的顺序逐文件
`rename` 替换；任一替换失败时逆序移除已移入的新文件并恢复旧文件。

需要明确：**逐文件替换不是跨文件原子事务**。在极短的替换窗口内，并发读者可能观察到
新旧文件混合；因此必须由失败回滚保证最终一致性，而不是把四个 `rename` 称为原子操作。
若回滚时移除新文件或恢复旧文件也失败（例如目标路径被占用或出现同名目录），
`mc-gen` 不删除临时目录，保留 `.backup/` 中未恢复的旧生成物，并在 `E9001` 诊断中
给出备份路径；此时应停止继续生成，人工从该路径恢复旧文件后再重试。只有回滚完整
成功或尚未开始替换时才清理临时目录。退出码：成功 `0`；可诊断生成错误 `1`（输出
`E9001` 等诊断）；未预期异常 `3`；命令行用法错误仍为 `2`。

## 4. 验收样例

独立规则副本见
[`tests/fixtures/custom-tokens/rules.lex`](../tests/fixtures/custom-tokens/rules.lex)
和
[`grammar.y`](../tests/fixtures/custom-tokens/grammar.y)：在完整 mini-C 规则后
加入 `PERCENT %`，再追加 `%keyword times`，小文法为：

```text
%start Expr
%token NUMBER PERCENT times
Expr : NUMBER PERCENT NUMBER
     | NUMBER times NUMBER ;
```

预期：

- `PERCENT=28`、`times=29`；生成 `TokenKind::Custom28`/`Custom29` 及对应共享表项。
- `5%3` 扫描为 `NUMBER "5"`、`PERCENT "%"`、`NUMBER "3"`、`Eof`；
  `format` 为 `1:1 NUMBER 5`、`1:2 PERCENT`、`1:3 NUMBER 3`、`1:4 <eof>`。
- `5 times 3` 中 `times` 为关键字，`format` 为 `1:3 times`；`timesx` 仍为
  `IDENT`。
- `5%3` 与 `5 times 3` 均被小文法接受；`%token PERCENTX` 或其他未声明名称
  报 `E9001`，退出码 1，旧生成物不变。

复现（MinGW 示例，路径按本机工具链替换）：

```powershell
.\build\mc-gen.exe tests\fixtures\custom-tokens\rules.lex tests\fixtures\custom-tokens\grammar.y --out build\custom-tokens\gen
.\build\custom-tokens.exe
ctest --test-dir build --output-on-failure
```

## 5. 测试与验证

- `tests/unit/test_artifact_writer.cpp`：用可注入的替换前钩子验证整套替换成功、
  中途替换失败后完整回滚、回滚不完整时保留 `.backup/` 且诊断含备份路径、
  非普通目标文件不修改其他旧文件；覆盖 D 复核指出的删除/恢复错误被忽略问题。
- `tests/unit/test_token_table.cpp`：mini-C 内建 26 项固定映射；自定义
  `PERCENT`/`times` 两种先后顺序编号；内建子集只暴露实际声明名称；重复、冲突、
  保留名、非法名称、未知 `%skip` 的 `E9001` 行列；自定义生成确定性与安全枚举名。
- `tests/unit/test_parsegen.cpp`：四参数 `generate` 校验 `.y` 未声明 token
  的 `E9001` 位置并保持旧 `parser.gen.cpp`；三参数入口继续兼容。
- `tests/unit/test_lexgen.cpp`：`lexer.gen.cpp`、`token_kinds.gen.h`、
  `token_table.gen.cpp` 与仓库生成物逐字节比对。
- `tests/integration/custom_tokens.cpp`（CTest `custom_tokens`）：使用独立生成的
  token 表、扫描器表和小文法 LALR 表，验证 `PERCENT`/`times` 生成、扫描、
  format、lexeme、关键字表和小文法识别。
- `tests/e2e/mc_gen.py`（CTest `mc_gen_e2e`）：验证真实 `mc-gen` 生成物、失败
  时旧四份文件逐字节不变、临时目录清理、目标为目录时的回滚以及退出码。

本机验证（Windows、g++ 16.2.0、CMake 4.5.1、MinGW Makefiles、
`-DMC_WERROR=ON`，已同步 #18/#43/#45 后的新构建目录 `build/issue23-fix`）：
`mc_tests` **136/136**（含 4 项 artifact writer 回滚测试），CTest **10/10**
（`unit`、`cli_smoke`、`cli_pipeline`、`cli_errors`、`cli_svg`、`lr_stages`、
`parser_rule_eq`、`parser_rule_swap`、`custom_tokens`、`mc_gen_e2e`），
`mc --selftest` **7/7**；规则变化实验 6/6 通过；`mc-gen` 重建仓库四份生成物与提交
文件逐字节一致，`gen/lexer.gen.cpp`/`gen/parser.gen.cpp` 与既有 mini-C 输出无差异；
clang-format 23.1.5 与 `git diff --check` 通过。

## 6. 已知限制

- 自定义枚举名按编号生成为 `CustomN`，C++ 侧代码不能直接写 `TokenKind::PERCENT`；
  需要名称查询时使用 `token_kind_by_name("PERCENT")` 或 `grammar_name`。
- 解析表仍使用名称列（沿用 #42），生成期已完成名称校验，运行期用共享表
  `grammar_name` 查列；未改变 `ParserTables` 的字符串键结构。
- 只支持 `[A-Za-z_][A-Za-z0-9_]*` 名称和现有 mini-C 正则/文法子集；块注释、
  多字符关键字以外的词法语法扩展仍按既有范围管理。
- 生成器 `mc-gen` 的 Windows 宽字符参数由 #18 的改动统一；#23 不改变 argv
  处理，路径测试使用可被当次构建正确解析的路径。
- 与 #41 的失败写出/退出码口径已在本分支实现并测试；后续 #41 合入时以同一
  口径合并，不重复定义另一套行为。
