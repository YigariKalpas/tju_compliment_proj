# 词法模块说明（lexgen + scanner）

本文件描述 `src/lexgen/` 与 `src/front/{token,scanner,lexer_tables}.*` 的当前实现、接口与测试，供 B/D 对接与评审使用。文法以 `specs/mini-c.lex` 为唯一真源。

## 1. 数据流

```
specs/mini-c.lex
  └─ parse_spec → LexSpec{rules, keywords, skips}
       └─ parse_regex → Re AST（连接、|、* + ?、括号、字符类与转义）
            └─ build_nfa（Thompson：ε 边 + 字符集边，每规则一个接受态并记规则号）
                 └─ subset_construct（BitSet 状态集、ε 闭包、toHex 去重）
                      └─ minimize（Moore 划分：先按接受规则分组，再按转移签名细化）
                           └─ emit_scanner → gen/lexer.gen.cpp（kindByState / transition / keywords）
front/scanner.cpp（TableScanner）读表执行：最长匹配、skip、关键字改判、数字与诊断
```

## 2. 生成物与一致性

- `gen/lexer.gen.cpp` 由 `mc-gen specs/mini-c.lex ... --out gen` 生成，首行 `GENERATED - DO NOT EDIT`；只由生成器重建，不手改。
- `tests/unit/test_lexgen.cpp` 会现场重生成并与仓库生成物逐字节比对（漂移检查）；中文目录/文件名路径使用 `std::filesystem::u8path`。
- 生成器输出确定性（不含时间戳），同一规则文件重复生成结果一致。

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
# 生成分析器表（parsegen 未实现，mc-gen 会先写 lexer 表后以非 0 退出）
.\build\mc-gen.exe specs\mini-c.lex specs\mini-c.y --out gen

# 构建与测试
.\tools\ci.ps1
ctest --test-dir build --output-on-failure
```

## 6. 测试

- `tests/unit/test_scanner.cpp`：基本 token/位置、最长匹配、注释与空白、关键字、非法字符、非 ASCII、数字溢出、Eof 重复、dump 去重、`intx` 前缀、EOF 无换行注释。
- `tests/unit/test_golden_tokens.cpp`：遍历 `tests/golden/cases/*.mc`，与 `.expected.tokens` 逐行比对，失败打印首个差异行。
- `tests/unit/test_lexgen.cpp`：规则解析/生成确定性、CRLF、中文路径、诊断位置。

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

验证（2026-12-14，Windows，g++ 16.2.0，MinGW Makefiles 构建的 `mc-gen`）：`run.ps1` 6 个用例全部通过，`output.txt` 与重新运行结果一致；详细命令与现象见实验目录 README。`mc-gen` 当前会因 `parsegen` 尚未实现而以退出码 3 结束，词法表在此之前已经写出；脚本每次清空用例构建目录，同时检查退出码（0 或占位 3）和本次新生成物，生成失败返回非零且不会在 `-Update` 下更新基准。`parsegen` 实现后占位退出码 3 的兼容逻辑可再收紧。
