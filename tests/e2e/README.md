# tests/e2e/ —— 端到端（解释执行结果 vs 期望）

一条用例 = `<name>.mc` + `<name>.out`（+ 可选 `<name>.in` 作为 `read` 的输入）。

- 判定标准：解释执行 stdout 与 `.out` **逐字节一致**；退出码为 0。
- `.in` 每行一个整数，按 `read` 调用顺序消费；EOF 后继续 `read` 视为运行时错误。
- 行尾统一 `\n`（Windows 上提交前检查，别让 CRLF 把整份 diff 打红）。
- 至少要有一条覆盖 `samples/demo.mc` 的五类语句（声明/赋值/分支/循环/输入输出）。

骨架阶段还没有 harness；实现 TAC 解释器后，在 `tools/` 加 `e2e.ps1`：
遍历 `*.mc` → 有 `.in` 就当 stdin → 比对 stdout → 汇总失败清单（CI 用退出码）。
