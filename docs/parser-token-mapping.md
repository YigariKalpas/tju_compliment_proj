# Token 文法名称与显示文本（#42）

状态为已实现；内建 0–27 的行为保持兼容，自定义 token/关键字由 #23 扩展为按 `.lex` 声明生成的共享表（见 [custom-tokens.md](custom-tokens.md)）。

## 公共查询

查询声明在 front/token.h，实现由生成物 gen/token_table.gen.cpp 提供；生成器进程内使用 src/common/token_table.h 的动态 TokenTable。

- grammar_name(kind) 返回 ACTION 列名。Eof 返回 $，Error 或无效 kind 返回 nullptr。
- token_kind_by_name(name) 按文法名反查本次 `.lex` 实际声明的 kind，包含 $。未知名称返回 nullopt。
- to_string(kind) 返回诊断及 dump 的显示文本，format(token) 继续使用它。
- keyword_kind(text) 大小写敏感，只查询本次声明并标记为关键字的项。
- Token.lexeme 保存原文。Ident、Number、Error 的 format 文本附带词素；自定义普通 token 显示声明名、不追加词素。

PLUS 查分析表的 PLUS 列，显示为 +，黄金格式仍为 `1:2 +`。D 的 CLI/页面直接复用上述公共查询。

解析器构造 Binary/Unary 运算符时使用 to_string(kind) 的规范显示文本，不使用 lexeme。比如源文本 - 被规则识别为 PLUS，AST 是 Binary +；源文本 = 被识别为 EQ，AST 是 Binary ==。Ident、IntLit、VarDecl 名称继续保存源码词素，Token.lexeme 本身不修改。

## 名称与编号

| 编号 | 文法名 | 显示文本 |
| --- | --- | --- |
| 0 | `int` | `int` |
| 1 | `if` | `if` |
| 2 | `else` | `else` |
| 3 | `while` | `while` |
| 4 | `read` | `read` |
| 5 | `write` | `write` |
| 6 | `IDENT` | `IDENT` |
| 7 | `NUMBER` | `NUMBER` |
| 8 | `ASSIGN` | `=` |
| 9 | `EQ` | `==` |
| 10 | `NE` | `!=` |
| 11 | `LT` | `<` |
| 12 | `LE` | `<=` |
| 13 | `GT` | `>` |
| 14 | `GE` | `>=` |
| 15 | `PLUS` | `+` |
| 16 | `MINUS` | `-` |
| 17 | `STAR` | `*` |
| 18 | `SLASH` | `/` |
| 19 | `LAND` | `&&` |
| 20 | `LOR` | `\|\|` |
| 21 | `LPAREN` | `(` |
| 22 | `RPAREN` | `)` |
| 23 | `LBRACE` | `{` |
| 24 | `RBRACE` | `}` |
| 25 | `SEMI` | `;` |
| 26 | `$`（Eof） | `<eof>` |
| 27 | 无（Error） | `<非法字符>` |

WS、COMMENT 是 skip 规则，不分配 TokenKind，也不进入 ACTION/GOTO。Error 终止解析。Eof 仅作展望符，接受时不移进 EOF。

## 共用与兼容

#23 后运行时四个查询由 gen/token_table.gen.cpp 生成；front/token.cpp 只保留 format。生成器不再读取编译期的 front/token.h：lexgen/codegen.cpp 使用内置元数据保留 token_kind_of、keyword_kind_of 这两个 #42 内部查询的兼容签名，写扫描器表时则一律使用 .lex 解析出的动态 TokenTable。普通规则查询只允许内建规则名，关键字另查，Eof/Error 不会变成普通接受状态。mc_lexgen 不再链接 mc_front，mc-gen 可识别生成器进程内新增的名称。扫描表数字及输出保持兼容。

.y 的符号 ID 与 TokenKind 数值独立。#13 的分析表已经按文法名称存列，解析驱动通过 grammar_name 查表。parsegen 新增接收同一张 TokenTable 的 generate 重载，由 mc-gen 校验 .y %token 全部是本次 .lex 实际声明的非 skip 名称；运行时仍以名称查 ACTION，因此不引入第二份编号映射或动态编号。

## 验证

test_token_mapping.cpp 独立列出 26 个终结符的期望名称、显示文本及编号，逐项核对双向查询、生成器与实际表列。另覆盖 EOF、Error、skip、未知名、非法枚举值和 PLUS 黄金格式。现有黄金 Token 与生成物一致性测试继续运行；#23 的声明/编号/小文法测试见 [custom-tokens.md](custom-tokens.md)。解析错误路径见 [解析器说明](parser.md)。

parser_rule_eq、parser_rule_swap 使用实际重新生成的不同词法表验证“词素与规范运算符不同”的情况，检查扫描 kind/lexeme/format、AST 与解释执行结果。这样规则变化不会使 AST/TAC 的语义跟随源码拼写。
