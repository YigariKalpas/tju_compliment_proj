# 06-order-assign-first

- **目的**：与 05 对照，交换两个同长度重叠规则的声明顺序。
- **规则副本**：`rules.lex` 中 `ASSIGN =` 在前，`EQ =` 在后（两条规则都匹配单个 `=`），其余规则与原文件相同。
- **输入**：单个 `=`（见 `input.mc`）。
- **生成命令**：
  ```powershell
  .\build\mc-gen.exe experiments\lexgen\cases\06-order-assign-first\rules.lex specs\mini-c.y --out build\lex-experiments\06-order-assign-first
  ```
- **实际输出**：`output.txt` 中为 `1:1 =  [kind=Assign]`。

## 解释

- 输入与 05 完全相同、两条规则也都能匹配且长度相同，唯一差异是 `ASSIGN` 声明在前；子集构造取最小规则号（先声明者），所以得到 `TokenKind::Assign`。
- 05（`EQ` 在前）得到 `Eq`，06（`ASSIGN` 在前）得到 `Assign`，说明同长度重叠时确实是声明顺序决定，而不是哈希、字符序或最小化过程决定。
- 同样注意 `format(Token)` 显示的是 token 的规范拼写；本实验真正看的是 `[kind=...]`。
