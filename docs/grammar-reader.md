# 文法读取接口（#7）

本模块把 `.y` 文本读成符号表与产生式列表，供 #13 的 FIRST 集和 LR/LALR 建表使用。实现位于 `src/parsegen/grammar.cpp`，公开接口见 `src/parsegen/grammar.h`，链接目标为 `mc_parsegen`。

## 输入语法

```text
%start Expr
%token NUMBER PLUS

Expr : Expr PLUS NUMBER
     | NUMBER
     | /* empty */ ;
```

- 声明位于所有产生式之前，每条声明独占一行；`%start` 必须且只能出现一次，后接一个非终结符。
- `%token` 可分多行声明，每行至少一个名称。重复声明同名终结符报错。
- 名称遵循 `[A-Za-z_][A-Za-z_0-9]*`，大小写敏感。可以使用自定义名称，不绑定 mini-C 的 `TokenKind` 枚举。
- 产生式为 `左部 : 候选式 | 候选式 ;`，可以跨行，也可以同一行写多个以分号结束的产生式组。
- 允许前向引用、左递归及分多组定义同一左部。全部左部收集完成后再检查右部引用。
- `/* empty */` 表示 epsilon，标记内的空白可以跨行，必须独占一个候选式；也接受 `S : ;` 或 `S : A | ;` 的空候选式。普通 `/* 注释 */` 不支持。
- `#` 到行末为注释。支持 LF、CRLF、CR、文件开头的 UTF-8 BOM，以及末行无换行。
- 不支持 `%%`、带引号的字面终结符、语义动作、`%left` 等 yacc 扩展；标点终结符使用命名 token 声明。

## 数据结构与约定

| 字段 | 含义 |
| --- | --- |
| `Grammar::symbols` | 所有符号；`SymbolId` 是此数组下标，从 0 开始 |
| `GrammarSymbol::terminal` | `true` 为 `%token` 声明的终结符，`false` 为产生式左部定义的非终结符 |
| `GrammarSymbol::location` | 终结符声明位置，或非终结符首次作为左部的位置 |
| `Grammar::start` | 开始符号的 ID；一定指向具有产生式的非终结符 |
| `Grammar::productions` | 按文件顺序展开的所有候选式；数组下标是产生式编号 |
| `Production::lhs/rhs` | 左部 ID 与有序右部 ID 列表；`rhs.empty()` 表示 epsilon |
| `Production::location` | 候选式首符号或 `/* empty */` 的位置；裸空候选式取结束它的 `\|` 或 `;` 位置 |
| `Production::rhsLocations` | 与右部符号一一对应的位置；epsilon 时为空 |

终结符先按声明顺序编号，非终结符再按左部首次出现顺序编号。不会因哈希表遍历顺序改变编号。修改符号顺序可能改变 ID，所以 ID 仅在同一份读入结果内有效。符号位置为 1 基行列，制表符算一列。

**文法 ID 不等于运行时 `TokenKind`。** #13/#14 接入解析驱动时需要显式映射名称，不能直接将 ID 转成 `TokenKind`。当前模块不添加 EOF、增广开始符号或 epsilon 符号；这些建表约定由后续模块定义。接受自定义名称也不代表词法生成器已支持任意新 token。

## 调用与错误处理

```cpp
#include "parsegen/grammar.h"

mc::DiagnosticSink diags;
auto grammar = mc::parsegen::read_grammar_file("specs/mini-c.y", diags);
if (!grammar) {
    // 调用方统一显示 diags.all()，停止后续建表。
    return;
}
for (const auto& production : grammar->productions) {
    const auto& lhs = grammar->symbols.at(production.lhs);
    // 根据 lhs、production.rhs 计算 FIRST 或构造项集。
    (void)lhs;
}
```

`read_grammar(source, diags)` 直接读取内存文本；`read_grammar_file(path, diags)` 使用 UTF-8 路径，二进制读取后调用同一解析逻辑。返回 `std::optional<Grammar>`，失败为 `nullopt`，不会返回部分文法，也不会清空调用方已有诊断。失败判断以返回值为准，即使诊断容器已达上限也不会误报成功。

格式、名称解析及文件读取错误使用 `E9001`，一次读取遇到第一个错误即停止。扫描阶段先于语法及符号检查，所以多处同时出错时不保证按最小源位置报告。文本错误包含行列；文件无法打开或读取失败使用 `0:0`，消息中包含路径。缺分号定位在检测到不合法后续内容处，或 EOF。

实现分为三个阶段：扫描名称/分隔符并保留位置；读取声明与候选式；收集终结符和全部左部后解析右部 ID。无需为前向引用或左递归递归展开文法。该模块不计算可达性、可生成性、FIRST、项集或冲突。

## 验证与当前边界

`tests/unit/test_grammar.cpp` 接入现有 CTest `unit` 测试，覆盖：

- 小文法的完整符号编号、类别、候选式顺序、内容与位置；前向引用、重复左部及空产生式。
- LF/CRLF/CR、BOM、有无末尾换行等输入的结构等价。
- 实际 `specs/mini-c.y` 的 26 个终结符、17 个非终结符、41 条产生式，逐条核对右部内容。
- 缺少/重复开始符号、重复 token、未定义符号、终结符充当左部、缺少分隔符、非法字符和空产生式混写的错误码及位置。
- 文件读取、嵌套中文目录及中文文件名、文件不存在、重复独立调用和诊断上限。
- 裸空候选式和多行 empty 标记的位置，以及后续符号、错误的行列。错误定位覆盖 tab、BOM 和 CR-only 输入。

本阶段仅提供可独立使用的读取接口。`parsegen::generate()` 和源程序解析仍为待实现入口，`mc-gen` 尚不能生成完整 LALR 表和驱动器；没有改动 AST 契约或 `gen/` 生成物。

2026-12-13 本地验证使用 Windows MSVC 19.44、Release 和 `MC_WERROR=ON`。当次 CTest 通过，共 58 个单元用例，其中本模块新增 9 个。7 项自检、版本冒烟和 clang-format 23.1.5 全库检查通过。当次完整回归使用英文目录入口，lexgen 中文路径故障的后续修复和独立验证见 [PR #31](https://github.com/YigariKalpas/tju_compliment_proj/pull/31)。文法读取接口的中文路径验证独立于该修复。PR #31 的合并状态以其页面为准。

2026-12-14 根据 A 的评审意见增加 4 组回归，覆盖裸空候选式定位、tab/BOM/CR-only 错误位置、多行 empty 标记及嵌套中文路径，并明确未闭合块注释的诊断含义。PR #30 已合并（终态提交 `81cb2ab`，合并提交 `b6e00fb`）；合并后复核：43 个符号（26 终结符 + 17 非终结符）、`start=26`（Program）、41 条产生式、错误码 `E9001`，与评审记录一致；grammar 13 条用例，合并时全量 70 条、当前 `develop` 75 条均通过。2026-12-13 记录的 58 条为历史快照。

工具辅助记录：本次使用 AI 编程辅助完成接口草案、读取实现、测试与文档，并执行构建和调试。成员理解核对及 A 的独立评审已在 PR #30 完成；本记录不替代课程要求的自主理解与讲解。后续 FIRST、LR/LALR 核心算法不属于本次实现。
