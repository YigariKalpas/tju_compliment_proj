# 03-ident-narrow

- **目的**：把 `IDENT` 收窄为 `[A-Za-z]+`，与 02 的原始规则对照，观察四个输入的差异。
- **规则副本**：`rules.lex` 只把 `IDENT [A-Za-z_][A-Za-z0-9_]*` 改为 `IDENT [A-Za-z]+`。
- **输入**：与 02 相同：`abc`、`abc1`、`_x`、`Abc` 各一行（见 `input.mc`）。
- **生成命令**：
  ```powershell
  .\build\mc-gen.exe experiments\lexgen\cases\03-ident-narrow\rules.lex specs\mini-c.y --out build\lex-experiments\03-ident-narrow
  ```
- **实际输出**：`output.txt`。

## 解释

- `abc`、`Abc`：仍然完整匹配为 `IDENT`（规则只含字母，大小写均可）。
- `abc1`：`IDENT` 最长只能匹配 `abc`，随后 `1` 落入 `NUMBER`，得到 `IDENT abc` + `NUMBER 1`，而不是一个 `IDENT`。
- `_x`：`_` 不属于字母，任何规则都不接受它，报 `E1001` 并产生 `Error` token；之后 `x` 继续按 `IDENT` 识别。这说明收窄规则会把原本合法的前缀切碎并引入诊断。
- 结论：标识符规则决定了“一个 token 的边界”；改动后必须同时检查 `IDENT` 起点、后续数字以及错误恢复行为。
