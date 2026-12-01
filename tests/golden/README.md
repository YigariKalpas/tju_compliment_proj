# tests/golden/ —— 黄金文件用例

一条用例 = `cases/<name>.mc` + 若干 `<name>.expected.<stage>`，`<stage>` 取 `tokens` / `ast` / `tac`。

## 用例约定

- 一个用例只覆盖一个特性（如最长匹配回退、短路求值），不把多个考点塞进同一个文件。
- `.expected.tokens` 每行 `行:列 TOKEN 词素`；`.expected.ast` 用缩进树；`.expected.tac` 一行一条四元式。
- 期望文件由 `mc --dump-*` 产出后人工核对再入库。
- 行尾统一 `\n`。

## 执行

`tools/` 下的比对脚本遍历 `cases/*.mc`，逐阶段 dump 后与 `.expected.*` 比对，失败时打印首个差异点。
