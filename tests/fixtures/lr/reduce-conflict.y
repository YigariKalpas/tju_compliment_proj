%start S
%token a b c d e
S : a A d | b A e | a B e | b B d ;
A : c ;
B : c ;
