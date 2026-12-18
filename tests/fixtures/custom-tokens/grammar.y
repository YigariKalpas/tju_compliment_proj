# #23 自定义 token/关键字小文法：%token 名称与 .lex 声明一致。
%start Expr
%token NUMBER PERCENT times
Expr : NUMBER PERCENT NUMBER
     | NUMBER times NUMBER ;
