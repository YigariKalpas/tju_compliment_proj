# 没有出口的循环不能推出终结符，也不能推出空串。
%start S
%token x
S : x | A ;
A : B ;
B : A ;
