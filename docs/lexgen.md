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

核对 `specs/mini-c.lex` 第 9–10 行：最长匹配（回退到最后接受态）与等长优先级（按规则声明顺序）分别描述，未混淆；技术文档 §4.1 的三条规则表述一致。本轮无需修改，仅记录核对结论。
