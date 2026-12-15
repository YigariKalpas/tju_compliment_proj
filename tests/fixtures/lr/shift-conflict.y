%start E
%token id PLUS
E : E PLUS E | id ;
