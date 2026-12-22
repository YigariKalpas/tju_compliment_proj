# A 线回归与冻结记录（#21 收口候选）

> 状态：2026-12-19 收口候选记录，快照为 `develop 1c03cc4`（PR #48 合入后）。
> 这不是 #21 的最终关闭记录：PR #50（#19 页面修复）与 PR #49（#41 测试）仍未合入；
> PR #50 合入后 `develop` 会再次前进，需要按同一口径重跑全量回归、更新冻结提交后再收口 #20/#21。
> 早期基线 `a5221c1` 的 84 用例记录见 #21 历史评论，本文件已升级为当前收口候选证据。

## 1. 快照与环境

- 快照提交：`develop 1c03cc4dd15a0f2f8e0e851b20c5888749e74cb4`（PR #48 合并提交）。
- 该提交已包含 #43/#45/#46/#47/#48；`web/` 已作为正式交付物进入 `develop`。
- 仍在评审/未合入：PR #49（#41 测试补充，head `e1818d7`）、PR #50（#19 页面修复，head `1a636d4`）。
- 环境：Windows、MinGW g++ 16.2.0、CMake 4.5.1、Graphviz 16.1.2、`-G "MinGW Makefiles" -DMC_WERROR=ON`。

## 2. 本次实际执行的验证

### 2.1 默认构建与测试（`build/issue21-1c03cc4`）

```powershell
cmake -S . -B build/issue21-1c03cc4 -G "MinGW Makefiles" -DMC_WERROR=ON
cmake --build build/issue21-1c03cc4 -j 4
.\build\issue21-1c03cc4\mc_tests.exe
ctest --test-dir build/issue21-1c03cc4 --output-on-failure
.\build\issue21-1c03cc4\mc.exe --selftest
```

- 配置/构建退出 0、零告警。
- `mc_tests`：**136/136**，0 失败。
- CTest：**10/10**，无跳过：`unit`、`cli_smoke`、`cli_pipeline`、`cli_errors`、`cli_svg`、`lr_stages`、`parser_rule_eq`、`parser_rule_swap`、`custom_tokens`、`mc_gen_e2e`。
- `mc --selftest`：**7/7**。
- `cli_svg` 实际运行并使用 Graphviz，未跳过。

### 2.2 教学工具构建（`build/issue21-1c03cc4-learning`）

```powershell
cmake -S . -B build/issue21-1c03cc4-learning -G "MinGW Makefiles" -DMC_WERROR=ON -DMC_BUILD_LEARNING_TOOLS=ON
cmake --build build/issue21-1c03cc4-learning -j 4
ctest --test-dir build/issue21-1c03cc4-learning --output-on-failure
```

- 配置/构建退出 0、零告警。
- CTest：**12/12**，增加 `learning_stages`、`learning_inputs`，无跳过。

### 2.3 生成器与规则实验

- `mc-gen specs/mini-c.lex specs/mini-c.y --out <临时目录>` 退出 0；四份生成物与仓库 `gen/` 逐字节一致：
  - `lexer.gen.cpp`：`38D00E0593AB5834`
  - `parser.gen.cpp`：`000C71D969DD4799`
  - `token_kinds.gen.h`：`8D08B98E1B69213B`
  - `token_table.gen.cpp`：`53E281BBF153265A`
- `experiments/lexgen/run.ps1 -McGen build\issue21-1c03cc4\mc-gen.exe`：**6/6** 通过。
- `parser_rule_eq` 输出 `1`；`parser_rule_swap` 输出 `9` 和 `-2`（CTest 已执行）。

### 2.4 #23 自定义 token 与关键字

- CTest `custom_tokens` 通过；直接运行 `build/issue21-1c03cc4/custom-tokens.exe` 输出：
  `custom token/keyword generation, scanning and small grammar accepted`。
- 当前快照包含 PR #47（合并提交 `4ea0227`）的共享 token 表、`PERCENT`/`times` 生成、扫描、`format` 和小文法识别实现；
  本次复验未改动其源码。
- 结论：#23 在当前快照上功能无新增缺口；其验收关闭仍按 Issue 约定等待 #20 完成。

### 2.5 页面回归（当前 `develop` 的 PR #48 页面）

- 使用 `build/issue21-1c03cc4/mc.exe` 启动 `web/server.py`（显式 `--dot`）后执行
  `python3 -B -X utf8 web/smoke_test.py http://127.0.0.1:18766`：**82 项通过、0 失败**。
- 该轮覆盖 PR #48 基础页；PR #50 的界面修复、`web_smoke` CTest 和用户界面评审支持已记录在 #19/#20。
  PR #50 合入后需以新的 `develop` 页面重新执行最终烟测（CTest `web_smoke` 90 项口径）。

## 3. 当前收口阻塞与可做事项

| 事项 | 当前进度 | 是否阻塞 #21 | 下一步 |
|---|---|---|---|
| #19 页面 / PR #50 | 用户界面评审通过、无需修改；PR #48 已合入 `1c03cc4`；PR #50 仍待评审合入 | 是（页面最终版本与提交会变化） | 评审并合入 PR #50；随后重新冻结并复验页面 |
| #41 / PR #49 | 已按 D 评审修正词法正则用例并推送 `e1818d7`，CI 5/5 通过 | 间接（测试最终集合与 #41 收口） | D 复审并合入；`docs/lalr.md` 旧说明仍由 #41 另行同步 |
| #20 联合验收 | 核心流水线与规则实验前置实测已通过；页面正式代码已入 `develop`，等待 PR #50 与最终冻结 | 是（#21 的验收依赖） | PR #50 合入后按验收清单完成最终记录并关闭 #20 |
| #23 自定义 token | 实现已合并，当前快照复验通过；按增强约定待 #20 后验收 | 否（增强项） | #20 关闭后更新验收记录并关闭 |

## 4. 收口顺序

1. 评审并合入 PR #49（#41）与 PR #50（#19）；确认 `docs/lalr.md` 旧限制说明完成同步。
2. 以新的 `develop` 提交为冻结候选，重新执行：干净构建（默认与教学工具）、`mc_tests`、CTest、自检、生成物再现、规则实验、页面 `web_smoke`。
3. 更新本记录中的冻结提交、命令和结果，并在 #21 发布最终回归记录；确认 #20 验收后关闭 #20、#23、#21，并同步 #11。
