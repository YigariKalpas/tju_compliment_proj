# 没有任何终结符，空串通过三层传播。
%start S
S : A ;
A : B ;
B : /* empty */ ;
