# 02-ident-baseline

- **目的**：保留原始 `IDENT [A-Za-z_][A-Za-z0-9_]*` 规则，作为 03 的对照基线。
- **规则副本**：`rules.lex` 的规则部分与 `specs/mini-c.lex` 完全相同（仅文件头增加实验说明注释）。
- **输入**：`abc`、`abc1`、`_x`、`Abc` 各占一行（见 `input.mc`）。
- **生成命令**：
  ```powershell
  .\build\mc-gen.exe experiments\lexgen\cases\02-ident-baseline\rules.lex specs\mini-c.y --out build\lex-experiments\02-ident-baseline
  ```
- **实际输出**：`output.txt`。

## 解释

四个输入都按最长匹配被完整识别为 `IDENT`：允许以下划线开头、首字符后可含数字，大小写都接受（`Abc` 不是关键字，仍然只是 `IDENT`）。这是后续规则变化实验的对照基线。
