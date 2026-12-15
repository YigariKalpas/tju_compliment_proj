# 01-number-two-digits

- **目的**：把 `NUMBER` 从 `[0-9]+` 改为 `[0-9][0-9]`，观察 `123` 的匹配边界与剩余字符诊断。
- **规则副本**：`rules.lex` 与 `specs/mini-c.lex` 只差 `NUMBER [0-9]+` → `NUMBER [0-9][0-9]`（文件头注释已标明）。
- **输入**：`123` 一行、`42` 一行（见 `input.mc`）。
- **生成命令**：
  ```powershell
  .\build\mc-gen.exe experiments\lexgen\cases\01-number-two-digits\rules.lex specs\mini-c.y --out build\lex-experiments\01-number-two-digits
  ```
- **实际输出**：`output.txt`。

## 解释

- `123`：新规则只能接受恰好两位数字。DFA 在读到 `12` 时处于接受状态，再读 `3` 没有转移，回退到 `12`；因此第一枚 token 是 `1:1 NUMBER 12`。
- 扫描器继续从 `3` 开始，数字不属于其他任何规则，于是报 `E1001` 并产生 `Error` token（`1:3 <非法字符> 3`）。
- 剩下的 `3` 不会自动并入前一个 `NUMBER`，也不是语法层的“三位数字”；它是独立的词法错误。`42` 恰好两位，正常得到一个 `NUMBER`。
- 结论：把数字规则改成两位只改变词法接受的语言，词法器不会合并剩余字符，诊断位置在剩余字符起点。
