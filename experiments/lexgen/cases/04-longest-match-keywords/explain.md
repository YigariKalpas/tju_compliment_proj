# 04-longest-match-keywords

- **目的**：用原始规则验证最长匹配与关键字改判，特别是关键字前缀。
- **规则副本**：`rules.lex` 的规则部分与 `specs/mini-c.lex` 完全相同。
- **输入**：`int intx`、`if1 if`、`< <=`、`= ==` 各一行（见 `input.mc`）。
- **生成命令**：
  ```powershell
  .\build\mc-gen.exe experiments\lexgen\cases\04-longest-match-keywords\rules.lex specs\mini-c.y --out build\lex-experiments\04-longest-match-keywords
  ```
- **实际输出**：`output.txt`。

## 解释

- `int` 先由 `IDENT` 扫描为 `int`，再经关键字表改判为 `KwInt`（`[kind=KwInt]`）。
- `intx` 由 `IDENT` 最长匹配整体吞下；关键字表只做整词精确匹配，`intx` 不在表中，因此是 `IDENT intx`，不会切成 `int` + `IDENT x`。
- `if1` 同理是 `IDENT`；单独的 `if` 才改判为 `KwIf`。
- `<` 后跟空格时只匹配 `Lt`；`<=` 在读取第二个字符后到达更长的接受状态，按最长匹配返回 `Le`，不会回退成 `Lt` + `Assign`。
- `=` 与 `==` 的对比：前者 `Assign`，后者 `Eq`。输入 `==` 时长度为 2 的 `EQ` 由最长匹配直接胜出，与 `EQ`/`ASSIGN` 的声明先后无关；只有两条规则匹配长度相同时才比较声明顺序（见 05/06；把 `ASSIGN` 移到 `EQ` 前再跑 04，输出仍逐字节不变）。
