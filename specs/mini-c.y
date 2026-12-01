# mini-C 语法规则（唯一真源，LALR(1) 直接可用 —— 不做左递归消除）
#
# 约定：
#   · `[扩展]` 标注的是超出课程附录的 3 项扩展：一元负号、`&&`、`||`
#   · 文法按优先级分层（Or → And → Rel → Add → Term → Factor），因此不需要 %precedence 声明
#   · 悬空 else 不在文法里消歧：由 LR 表构造时的"移进优先"解决（见设计文档表 3-5）
#   · 期待冲突数 = 1（else 上的移进-归约），其余为 0；建表时若 >1 必须报错而不是猜
#
# 与课程附录的差异（同时记入设计文档"限制与后续工作"）：
#   · 新增 Unary 层：`Factor → - Factor`                       [扩展]
#   · 新增 OrExpr / AndExpr 两层                                [扩展]
#   · 仍未支持：`!`、数组、函数、字符串、块作用域、多文件

%start Program
%token IDENT NUMBER
%token int if else while read write
%token ASSIGN EQ NE LT LE GT GE PLUS MINUS STAR SLASH LAND LOR
%token LPAREN RPAREN LBRACE RBRACE SEMI

Program        : StatementList ;

StatementList  : Statement StatementList
               | /* empty */ ;

Statement      : VarDecl
               | AssignStmt
               | IfStmt
               | WhileStmt
               | ReadStmt
               | WriteStmt
               | CompoundStmt ;

VarDecl        : int IDENT SEMI
               | int IDENT ASSIGN Expr SEMI ;

AssignStmt     : IDENT ASSIGN Expr SEMI ;

CompoundStmt   : LBRACE StatementList RBRACE ;

IfStmt         : if LPAREN Expr RPAREN Statement
               | if LPAREN Expr RPAREN Statement else Statement ;

WhileStmt      : while LPAREN Expr RPAREN Statement ;

ReadStmt       : read LPAREN IDENT RPAREN SEMI ;

WriteStmt      : write LPAREN Expr RPAREN SEMI ;

Expr           : OrExpr ;

# 逻辑或：左结合，优先级低于 &&
OrExpr         : OrExpr LOR AndExpr                                        # [扩展]
               | AndExpr ;

# 逻辑与：左结合，优先级低于关系运算
AndExpr        : AndExpr LAND RelExpr                                      # [扩展]
               | RelExpr ;

# 关系运算：不支持连续比较（a < b < c 语法非法，对应附录备注 2）
RelExpr        : AddExpr LT AddExpr
               | AddExpr GT AddExpr
               | AddExpr EQ AddExpr
               | AddExpr NE AddExpr
               | AddExpr LE AddExpr
               | AddExpr GE AddExpr
               | AddExpr ;

AddExpr        : AddExpr PLUS Term
               | AddExpr MINUS Term
               | Term ;

Term           : Term STAR Factor
               | Term SLASH Factor
               | Factor ;

Factor         : IDENT
               | NUMBER
               | LPAREN Expr RPAREN
               | MINUS Factor                                              # [扩展] 一元负号
               ;
