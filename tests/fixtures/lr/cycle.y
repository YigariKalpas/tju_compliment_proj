%start S
%token x
S : A ;
A : B | x ;
B : A | /* empty */ ;
