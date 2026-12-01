# gen/ —— 生成物目录

`mc-gen` 把 `specs/` 的规则编成分析器源码，产物落在本目录。

## 约定

- 命名：`lexer.gen.cpp` / `parser.gen.cpp` 及各自的表数据，具体文件由 A/B 线约定。
- 每个生成文件首行写 `// GENERATED - DO NOT EDIT`，并附生成命令。
- 只通过 `mc-gen specs/mini-c.lex specs/mini-c.y --out gen` 重新生成，禁止手改。
- `gen/` 随仓库提交；构建产物 `/build/` 不提交（`.gitignore` 已忽略）。

## 变更流程

`gen/` 有变动时，同一 PR 内给出 `specs/` 的对应改动与重新生成命令的输出。
