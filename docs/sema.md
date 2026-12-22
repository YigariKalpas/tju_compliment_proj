# 符号表与语义诊断实现说明（C 线 / Issue #15）

本文档记录语义检查模块（`src/front/sema.cpp`）的作用域规则、诊断行为与编译流水线调用约定，供 B（AST 产出）与 D（#18 CLI 流水线集成）对接。

## 1. 调用约定：语义失败时阻止 TAC 生成

- 入口：`void mc::check(const mc::AstNode& root, mc::DiagnosticSink& diags)`（不抛异常）。
- **下游流水线（#18）调用顺序**：
  ```cpp
  mc::check(*astRoot, diags);
  if (diags.hasErrors()) {
      // 存在 E2xxx 错误：直接中止，不调用 mc::lower，不生成 TAC。
      return 1;
  }
  mc::TacProgram tac = mc::lower(*astRoot, diags);
  ```
- `Level::Error`（`E2001`–`E2003`）会使 `diags.hasErrors()` 返回 `true`，阻止后续 TAC 生成；`Level::Warning`（`W2001`–`W2003`）不计入 `errorCount()`，不中断编译。

## 2. 作用域规则

- 遵循 `specs/mini-c.y` 当前语言定义（不支持块作用域、无函数与数组），使用单层全局符号表 `unordered_map<string, Symbol>`。
- `Block`（`{ ... }`）内的 `VarDecl` 登记到同一全局符号表；跨块同名声明按重复定义报 `E2001`。
- 带初值声明 `int x = expr;` 先检查初值表达式 `expr`，再把 `x` 登记进符号表，避免 `int x = x;` 漏报未声明。

## 3. 诊断规则与错误码

全部复用 `docs/error-codes.md` 已注册编码，无新增错误码：

| 码 | 级别 | 触发条件与行为 |
| --- | --- | --- |
| `E2001` | Error | 同一全局作用域重复定义变量；消息附带首次定义的行列号 |
| `E2002` | Error | 表达式、赋值左值或 `read` 参数使用了未声明标识符；同一标识符仅首次报错，不产生级联重复错误 |
| `E2003` | Error | `read` 的参数不是标识符（或缺失）；报错后继续检查后续语句 |
| `W2001` | Warning | 变量在必然未赋值前被读取；分支内可能赋值时保守不误报 |
| `W2002` | Warning | `/` 的右操作数可静态求值为常量 `0`；不中断编译 |
| `W2003` | Warning | 变量声明后从未被读取；在文件末尾按声明顺序汇总报告 |

## 4. AST 兼容性

严格遵循 `README.md` §6.1 约定（`Program`/`Block` 直接挂语句、`VarDecl` 固定 1 项且无初值为 `nullptr`、`If` 固定 3 项且无 `else` 为 `nullptr`），所有子节点访问均做空指针保护。
