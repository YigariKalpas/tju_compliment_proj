# 05-order-eq-first

- **目的**：构造同长度重叠规则，验证等长匹配时由规则声明顺序决定。
- **规则副本**：`rules.lex` 把 `EQ ==` 改成 `EQ =`，`ASSIGN` 仍为 `=`；此时 `EQ` 在 `ASSIGN` 之前声明（见文件内 `EQ`/`ASSIGN` 两行）。
- **输入**：单个 `=`（见 `input.mc`）。
- **生成命令**：
  ```powershell
  .\build\mc-gen.exe experiments\lexgen\cases\05-order-eq-first\rules.lex specs\mini-c.y --out build\lex-experiments\05-order-eq-first
  ```
- **实际输出**：`output.txt` 中为 `1:1 ==  [kind=Eq]`。

## 解释

- 两条规则的自动机都接受单字符 `=` 且接受长度相同（1），因此最长匹配无法区分；子集构造时状态集合同时包含两个接受态，代码取规则号最小者，即先声明的规则。
- 这里 `EQ` 先声明，因此扫描结果是 `TokenKind::Eq`（`[kind=Eq]`）。注意 `format(Token)` 对运算符输出的是 `to_string(kind)` 的规范拼写 `==`，而实际消耗的源码词素是单个 `=`；实验附加的 `[kind=...]` 才是区分依据。06 交换声明顺序后同一输入得到 `Assign`，两例合起来验证了规则顺序。
