%start S
%token a b
S : A B ;
A : a | /* empty */ ;
B : b | /* empty */ ;
