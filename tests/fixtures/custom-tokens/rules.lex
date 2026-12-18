# #23 自定义 token/关键字验收规则副本：完整保留 mini-C 规则，再追加 PERCENT 与 times。
# PERCENT 规则行在 %keyword times 之前，按源文件行列顺序应得到 PERCENT=28、times=29。
%keyword int if else while read write
%skip WS COMMENT

IDENT       [A-Za-z_][A-Za-z0-9_]*
NUMBER      [0-9]+

LE          <=
GE          >=
EQ          ==
NE          !=
LAND        &&
LOR         \|\|

ASSIGN      =
LT          <
GT          >
PLUS        \+
MINUS       -
STAR        \*
SLASH       /
LPAREN      \(
RPAREN      \)
LBRACE      \{
RBRACE      \}
SEMI        ;

PERCENT     %

WS          [ \t\r\n]+
COMMENT     //[^\n]*

%keyword times
