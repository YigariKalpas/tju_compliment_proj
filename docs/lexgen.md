# 词法模块说明（lexgen + scanner）

本文件描述 `src/lexgen/` 与 `src/front/{token,scanner,lexer_tables}.*` 的当前实现、接口与测试，供 B/D 对接与评审使用。文法以 `specs/mini-c.lex` 为唯一真源。

## 1. 数据流

```
specs/mini-c.lex
  └─ parse_spec → LexSpec{rules, keywords, skips}（保留声明行列号）
       ├─ build_token_table → 动态 TokenTable（内建 0–27 保留，自定义从 28 按行列统一编号）
       └─ parse_regex → Re AST（连接、|、* + ?、括号、字符类与转义）
            └─ build_nfa（Thompson：ε 边 + 字符集边，每规则一个接受态并记规则号）
                 └─ subset_construct（BitSet 状态集、ε 闭包、toHex 去重）
                      └─ minimize（Moore 划分：先按接受规则分组，再按转移签名细化）
                           └─ emit_scanner → gen/lexer.gen.cpp（kindByState / transition / keywords）
       └─ emit_token_kinds / emit_token_table
            ├─ gen/token_kinds.gen.h（内建枚举 + CustomN）
            └─ gen/token_table.gen.cpp（共享名称/显示/关键字查询）
front/scanner.cpp（TableScanner）读表执行：最长匹配、skip、关键字改判、数字与诊断
front/token.h 包含生成枚举；front/token.cpp 只保留 format，查询由 gen/token_table.gen.cpp 提供
```

## 2. 生成物与一致性

- `gen/lexer.gen.cpp`、`gen/token_kinds.gen.h`、`gen/token_table.gen.cpp` 由 `mc-gen specs/mini-c.lex ... --out gen` 生成（与 `gen/parser.gen.cpp` 同一套写入），首行 `GENERATED - DO NOT EDIT`；只由生成器重建，不手改。
- `tests/unit/test_lexgen.cpp` 会现场重生成并与仓库生成物逐字节比对（漂移检查）；中文目录/文件名路径使用 `std::filesystem::u8path`。
- 生成器输出确定性（不含时间戳），同一规则文件重复生成结果一致。
- `mc-gen` 先在目标目录同级临时目录完成全部生成，再备份旧文件并逐文件替换、失败回滚（逐文件替换存在短暂的混合窗口，不是跨文件原子事务；回滚不完整时保留 `.backup/` 并在诊断给出路径）。自定义 token/关键字的声明、编号、诊断与验收样例见 [custom-tokens.md](custom-tokens.md)。

## 3. 表结构（`front/lexer_tables.h`）

| 字段 | 含义 |
|---|---|
| `stateCount` / `startState` | 最小化 DFA 的状态数与起点 |
| `kindByState` | 每状态：`TokenKind` 整数值、`kNoAcceptState(-1)` 或 `kSkipState(-2)` |
| `transition` | `stateCount * 256` 的扁平表，`-1` 表示无转移 |
| `keywords` / `keywordCount` | 关键字表（文本 → `TokenKind` 整数） |

## 4. 运行时语义（当前实现）

- 最长匹配：扫描到最后一个接受态；失败时回退 `pos/line/col` 到该接受点。
- skip：`%skip` 声明的 token（当前 `WS`、`COMMENT`）不产出 token，循环继续。
- 关键字：IDENT 命中关键字表后改判为 `Kw*`；大小写敏感。
- 数字：`NUMBER` 解析为 `ival`；溢出饱和 `INT_MAX` 并报 `W1003`。
- 位置：1 基、按 UTF-8 码点计列；tab 记 1 列；仅 `\n` 计行（CRLF 正常，孤立 `\r` 不计行）。
- 错误：ASCII 非法字符报 `E1001`，非 ASCII 报 `E1004`；每个码点一条 `Error` token，扫描继续。
- 注释：仅 `//` 行注释（`COMMENT` 规则）；块注释未实现，`E1002` 当前不可达。
- 路径：规则文件与生成物读写使用 `u8path`，支持中文目录/文件名。

## 5. 命令

```powershell
# 一次生成四份分析器/Token 生成物；成功退出 0，可诊断输入错误退出 1
.\build\mc-gen.exe specs\mini-c.lex specs\mini-c.y --out gen

# 构建与测试
.\tools\ci.ps1
ctest --test-dir build --output-on-failure
```

## 6. 测试

- `tests/unit/test_scanner.cpp`：基本 token/位置、最长匹配、注释与空白、关键字、非法字符、非 ASCII、数字溢出、Eof 重复、dump 去重、`intx` 前缀、EOF 无换行注释。
- `tests/unit/test_golden_tokens.cpp`：遍历 `tests/golden/cases/*.mc`，与 `.expected.tokens` 逐行比对，失败打印首个差异行。
- `tests/unit/test_lexgen.cpp`：规则解析/生成确定性、CRLF、中文路径、诊断位置，以及 `lexer.gen.cpp` 与两份 token 生成物的漂移检查。
- `tests/unit/test_token_table.cpp`：内建/自定义声明编号、顺序、子集、冲突与非法声明诊断、生成确定性。
- `tests/integration/custom_tokens.cpp`、`tests/e2e/mc_gen.py`：真实生成物的自定义 token/关键字扫描与小文法识别；`mc-gen` 失败写出、备份替换与回滚。
- `tests/unit/test_artifact_writer.cpp`：可注入钩子覆盖中途替换失败完整回滚、回滚不完整保留备份并报告路径。

## 7. 已知限制与口径

- 块注释不支持；`E1002` 保留但不可达。
- 字母表为 256 字节：非 ASCII 不能作为标识符字符。
- 文本格式已冻结（见 `tests/golden/README.md`，改动需全员通知）；其余匹配语义（等长优先级、字母表、行列、Error/Eof 等）如需调整，按 Issue 流程确认后同步 `specs` 注释、`tests/golden/README.md` 与本文件。

## 8. 规则注释核对（#6）

`specs/mini-c.lex` 原注释第 10 行把“`==` 必须在 `=` 之前声明”归因于等长优先级，多字符运算符段标题也写了“必须先于单字符声明”，这不准确：`==` 长度为 2，按最长匹配已经胜过 `=`，与声明顺序无关；声明顺序只在匹配长度相同的规则之间生效（由 `05`/`06` 实验验证）。已修正这些误导性注释，正式规则内容与声明顺序未改，`experiments/lexgen/` 的 6 个规则副本已同步；技术文档 §4.1 的“等长时取先声明者”原则与实现一致。

## 9. 规则变化实验（#6）

独立规则副本、输入、实际输出与解释保存在 [`experiments/lexgen/`](../experiments/lexgen/README.md)。`specs/mini-c.lex` 仅修订了两处误导性注释，正式规则内容与声明顺序不变，6 个规则副本同步。实验由 `experiments/lexgen/run.ps1` 复现：每个用例先清空 `build/lex-experiments/<case>`，再调用 `mc-gen` 重新生成词法表（只接受退出码 0 或已知的 parsegen 占位退出码 3，且要求本次新生成 `lexer.gen.cpp`），然后用 `experiments/lexgen/runner.cpp` 链接实验表并实际运行 `front/scanner`，核对提交的 `output.txt`。

| 用例 | 规则变化 | 实际结果摘要 |
|---|---|---|
| `01-number-two-digits` | `NUMBER` 改为 `[0-9][0-9]` | `123` 得 `NUMBER 12`，剩余 `3` 报 `E1001`；`42` 正常 |
| `02-ident-baseline` | 原 `IDENT [A-Za-z_][A-Za-z0-9_]*` | `abc`/`abc1`/`_x`/`Abc` 均为 `IDENT` |
| `03-ident-narrow` | `IDENT` 改为 `[A-Za-z]+` | `abc1` → `IDENT abc` + `NUMBER 1`；`_x` → `E1001` + `IDENT x` |
| `04-longest-match-keywords` | 原规则 | `int` 为关键字而 `intx` 为 `IDENT`；`<`/`<=` 与 `=`/`==` 按最长匹配 |
| `05-order-eq-first` | `EQ`/`ASSIGN` 均匹配 `=`，`EQ` 在前 | `=` → `Eq` |
| `06-order-assign-first` | 同 05 但 `ASSIGN` 在前 | `=` → `Assign` |

验证（2026-12-14，Windows，g++ 16.2.0，MinGW Makefiles 构建的 `mc-gen`）：`run.ps1` 6 个用例全部通过，`output.txt` 与重新运行结果一致；详细命令与现象见实验目录 README。这是 `parsegen` 尚未实现时的历史记录：当时 `mc-gen` 在写出 `lexer.gen.cpp` 后以退出码 3 结束；当前 `mc-gen` 已一次生成全部四份产物并在临时目录备份旧文件后逐文件替换、失败回滚，脚本仍保留对旧占位退出码 3 的兼容检查，并要求本次确实新生成 `lexer.gen.cpp`，生成失败返回非零且不会在 `-Update` 下更新基准。

## 10. 自定义 token 与共享编号表（#23）

`src/common/token_table.h` 定义动态 `TokenTable`；`src/lexgen/token_table.cpp` 按 `.lex` 源文件行列统一分配编号（内建 0–27 保留，自定义从 28 起），并校验重复、冲突、保留名、非法名称和未知 `%skip`。`lexgen` 生成 `lexer.gen.cpp`、`token_kinds.gen.h`、`token_table.gen.cpp`；`parsegen` 新增接收同一张 `TokenTable` 的重载，由 `mc-gen` 校验 `.y %token` 后统一写出。运行时 `front/token.h` 包含生成枚举，`front/token.cpp` 只保留 `format`，名称/显示/反查由生成表提供。完整说明、接口和验收样例见 [custom-tokens.md](custom-tokens.md)，设计依据见 [custom-token-design.md](custom-token-design.md)。
