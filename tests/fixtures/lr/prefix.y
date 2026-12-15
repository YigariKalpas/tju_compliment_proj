# A、B 均可空，后面还有一个不可空的 C。d 永远不能出现在 FIRST(S) 中。
%start S
%token a b c d
S : A B C d ;
A : a | /* empty */ ;
B : b | /* empty */ ;
C : c ;
