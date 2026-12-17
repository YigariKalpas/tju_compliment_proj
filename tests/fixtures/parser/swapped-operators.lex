# PLUS and MINUS intentionally use each other's spelling.
# AST semantics follow TokenKind, while lexeme retains the source text.
%keyword write
%skip WS
IDENT [A-Za-z_][A-Za-z0-9_]*
NUMBER [0-9]+
PLUS -
MINUS \+
LPAREN \(
RPAREN \)
SEMI ;
WS [ \t\r\n]+
