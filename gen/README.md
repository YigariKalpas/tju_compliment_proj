# gen/ —— 生成物目录

`mc-gen` 把 `specs/` 的规则编成分析器源码，产物落在本目录。

## 约定

- 命名：`lexer.gen.cpp` / `parser.gen.cpp` / `token_kinds.gen.h` / `token_table.gen.cpp` 及各自的表数据。
- 每个生成文件首行写 `// GENERATED - DO NOT EDIT`，并附生成命令。
- 只通过 `mc-gen specs/mini-c.lex specs/mini-c.y --out gen` 重新生成，禁止手改；内建 0–27 保留，自定义 token/关键字从 28 起追加（#23，见 [custom-tokens.md](../docs/custom-tokens.md)）。
- `gen/` 随仓库提交；构建产物 `/build/` 不提交（`.gitignore` 已忽略）。

## 变更流程

`gen/` 有变动时，同一 PR 内给出 `specs/` 的对应改动与重新生成命令的输出。
