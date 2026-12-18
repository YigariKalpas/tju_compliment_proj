# 词法规则变化实验（#6）

本目录保存 mini-C 词法规则的变化实验。`specs/mini-c.lex` **始终不改**；每个实验使用独立规则副本，由 `mc-gen` 重新生成表，再实际运行 `front/scanner` 扫描输入并保存输出与解释。

## 目录

- `cases/<name>/rules.lex`：实验规则副本（与 `specs/mini-c.lex` 仅差注释中说明的改动）。
- `cases/<name>/input.mc`：实验输入。
- `cases/<name>/output.txt`：**实际运行输出**（由 `run.ps1` 生成并复核）。
- `cases/<name>/explain.md`：目的、规则改动、观察与解释。
- `runner.cpp`：实验扫描驱动；`make_scanner` 来自 `front/scanner`，输出 token 与诊断。
- `run.ps1`：批量生成表、编译驱动、运行并核对 `output.txt`。

## 输出格式

```
1:1 NUMBER 12  [kind=Number]
1:3 <非法字符> 3  [kind=Error]
...
-- diagnostics --
1:3 error E1001: 非法字符 '3'
```

`format(Token)` 仍是冻结契约 `行:列 TOKEN [词素]`；`[kind=...]` 是实验附加的 `TokenKind` 枚举名，用于区分显示文本相同的 token（例如 05/06 中 `Eq` 的规范拼写是 `==`，但实验输入实际是单个 `=`）。诊断按 `Diagnostic::format()` 输出。

## 复现

```powershell
# 先构建仓库（生成 build/mc-gen.exe）
.\tools\build.ps1
# 运行全部实验并核对提交的 output.txt（默认严格按 LF 比较，CRLF 会被归一化）
.\experiments\lexgen\run.ps1
# 若规则或输入有意变更，重新生成 output.txt
.\experiments\lexgen\run.ps1 -Update
```

`run.ps1` 对每个用例执行的核心命令如下（`<case>` 替换为目录名）：

```powershell
.\build\mc-gen.exe experiments\lexgen\cases\<case>\rules.lex specs\mini-c.y --out build\lex-experiments\<case>
g++ -std=c++17 -Wall -Wextra -Wpedantic -I src -I . `
  experiments\lexgen\runner.cpp src\front\scanner.cpp src\front\token.cpp src\common\diagnostic.cpp `
  gen\token_table.gen.cpp build\lex-experiments\<case>\lexer.gen.cpp -o build\lex-experiments\<case>\runner.exe
.\build\lex-experiments\<case>\runner.exe experiments\lexgen\cases\<case>\input.mc build\lex-experiments\<case>\output.txt
```

说明：`run.ps1` 每次先清空 `build/lex-experiments/<case>` 再调用 `mc-gen`，只接受退出码 0（保留对旧版本占位退出码 3 的兼容检查），且要求本次确实新生成 `lexer.gen.cpp`；生成失败不会复用旧表，也不会在 `-Update` 下改写基准，脚本返回非零。当前 `mc-gen` 一次生成 `lexer.gen.cpp`、`parser.gen.cpp`、`token_kinds.gen.h` 与 `token_table.gen.cpp`，先在临时目录完成全部生成，成功后备份旧文件并逐文件替换、失败回滚；回滚不完整时保留备份并报告路径（#23/#41 口径）。实验 runner 与正式前端共享 `gen/token_table.gen.cpp` 提供名称/显示查询。

## 用例索引

| 用例 | 改动 / 目的 | 关键现象 |
|---|---|---|
| `01-number-two-digits` | `NUMBER` 改为 `[0-9][0-9]` | `123` 先得 `NUMBER 12`，剩余 `3` 报 `E1001`；`42` 正常 |
| `02-ident-baseline` | 保留原 `IDENT [A-Za-z_][A-Za-z0-9_]*` | 四个输入均为 `IDENT` |
| `03-ident-narrow` | `IDENT` 改为 `[A-Za-z]+` | `abc1` 变为 `IDENT abc` + `NUMBER 1`；`_x` 先报 `E1001` 再得 `IDENT x` |
| `04-longest-match-keywords` | 规则同原文件 | `int` 关键字、`intx`/`if1` 为 IDENT；`<`/`<=`、`=`/`==` 按最长匹配切分 |
| `05-order-eq-first` | `EQ` 与 `ASSIGN` 都匹配 `=`，`EQ` 在前 | `=` 得到 `Eq` |
| `06-order-assign-first` | 同 05，但 `ASSIGN` 声明在前 | `=` 得到 `Assign` |

## 规则注释核对

`specs/mini-c.lex` 原注释第 10 行把“`==` 必须在 `=` 之前声明”作为等长优先级的推论，多字符运算符段标题也写了“必须先于单字符声明”，这不准确：`==` 长度为 2，在最长匹配阶段已经胜过 `=`，声明顺序只影响匹配长度相同的规则（`05`/`06` 实验验证）。已仅修改这些误导性注释，正式规则内容与顺序不变，6 个规则副本同步。核对与修正结论同步记录在 `docs/lexgen.md` §8。

## 工具辅助记录

实验驱动与脚本由 AI 辅助编写，规则改动、输入、输出与解释经实际运行核对；成员应能讲解最长匹配、规则顺序、NFA 接受规则编号和 DFA 最小化按接受规则分组这些关键点。
