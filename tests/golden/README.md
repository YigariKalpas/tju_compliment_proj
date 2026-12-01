# tests/golden/ —— 黄金文件用例（逐阶段快照）

一条用例 = `cases/<name>.mc` + 若干 `<name>.expected.<stage>`，`<stage>` 取
`tokens` / `ast` / `tac` 之一（每个阶段一个文件，缺哪个阶段就不比对哪个）。

## 约定

- 一个用例只突出一个特性（比如"最长匹配回退"或"短路求值"），不要一个文件塞十个考点。
- `.expected.tokens` 每行 `行:列 TOKEN 词素`；`.expected.ast` 用缩进树；`.expected.tac` 一行一条四元式。
- 期望文件必须由 `mc --dump-*` 产出后**人工核对**再入库，禁止"跑出什么就提交什么"。
- 行尾统一 `\n`（裸 CRLF 会让 diff 假红）。
- 新增用例要同时更新 `docs/程序设计文档_大纲.md` 的图表/用例清单（如果它列了总数）。

## 怎么跑

骨架阶段还没有比对脚本；第一步实现 `mc --dump-*` 后，在 `tools/` 加 `golden-diff.ps1`
（遍历 `cases/*.mc`，逐阶段 dump 后与 `.expected.*` 做差异比对，失败时打印首个差异点）。
