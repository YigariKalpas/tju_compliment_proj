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
g++ -std=c++17 -Wall -Wextra -Wpedantic -I src `
  experiments\lexgen\runner.cpp src\front\scanner.cpp src\front\token.cpp src\common\diagnostic.cpp `
  build\lex-experiments\<case>\lexer.gen.cpp -o build\lex-experiments\<case>\runner.exe
.\build\lex-experiments\<case>\runner.exe experiments\lexgen\cases\<case>\input.mc build\lex-experiments\<case>\output.txt
```

说明：当前 `mc-gen` 先生成 `lexer.gen.cpp`，随后 `parsegen::generate` 仍为 TODO 并以退出码 3 结束；实验只依赖已经写出的词法表，脚本以生成文件是否存在作为成功条件。`parsegen` 实现后退出码会恢复正常，无需改动本实验。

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

`specs/mini-c.lex` 第 8–11 行分别描述最长匹配（回退到最后接受态）与等长优先级（按规则声明顺序取先者），没有把两者混为一谈；技术文档 §4.1 的三条规则表述一致。因此不需要修改规则注释，核对结论同步记录在 `docs/lexgen.md` §8。05/06 用实际运行验证了同长度时确实由声明顺序决定。

## 工具辅助记录

实验驱动与脚本由 AI 辅助编写，规则改动、输入、输出与解释经实际运行核对；成员应能讲解最长匹配、规则顺序、NFA 接受规则编号和 DFA 最小化按接受规则分组这些关键点。
