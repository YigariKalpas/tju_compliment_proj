# tests/golden/ —— 黄金文件用例

一条用例 = `cases/<name>.mc` + 若干 `<name>.expected.<stage>`，`<stage>` 取 `tokens` / `ast` / `tac`。

## 用例约定

- 一个用例只覆盖一个特性（如最长匹配回退、短路求值），不把多个考点塞进同一个文件。
- `.expected.tokens` 每行 `行:列 TOKEN 词素`；`.expected.ast` 用缩进树；`.expected.tac` 一行一条四元式。
- 期望文件由 `mc --dump-*` 或 `format(Token)` 生成后**人工核对**再入库（当前 CLI 尚无 dump 开关，tokens 阶段用测试内的 `format` 生成）。
- 行尾统一 `\n`。

## 文本格式（当前约定，口径待 Issue 冻结）

三种期望文件都由代码产出：

| 阶段 | 行格式 | 产出函数 |
|---|---|---|
| tokens | `行:列 TOKEN [词素]` | `mc::format(const Token&)` |
| ast | 两空格缩进的树，节点行 `Kind [name] (行:列)` | `mc::dump(const AstNode&)` |
| tac | 一行一条四元式，见下表 | `mc::format(const Quad&)`、`mc::format(const TacProgram&)` |

TAC 各形态：

| 形态 | 写法 |
|---|---|
| 标号 | `L1:` |
| 无条件跳转 | `goto L1` |
| 条件跳转 | `if t1 goto L1` / `ifFalse t1 goto L1` |
| 读 / 写 | `read n` / `write t1` |
| 赋值 | `t2 = t1` |
| 一元负号 | `t1 = -a` |
| 二元运算 | `t1 = a + b`（运算符集合见 `specs/mini-c.lex`） |

## 执行

`mc_tests` 的 `golden_token_cases_match` 遍历 `cases/*.mc`，用 `make_scanner` 扫描并逐行与同名 `.expected.tokens` 比对；失败时打印用例名与首个差异行（或行数差异）。`ctest --test-dir build --output-on-failure` 会执行该用例。
