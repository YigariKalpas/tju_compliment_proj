%start S
%token a b
S : A b ;
A : a | /* empty */ ;
