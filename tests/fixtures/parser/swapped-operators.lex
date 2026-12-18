# PLUS and MINUS intentionally use each other's spelling.
# AST semantics follow TokenKind, while lexeme retains the source text.
# The full mini-C token set is declared because specs/mini-c.y references it;
# only the PLUS/MINUS spellings are swapped for the parser rule-change fixture.
%keyword int if else while read write
%skip WS COMMENT
IDENT [A-Za-z_][A-Za-z0-9_]*
NUMBER [0-9]+
ASSIGN =
EQ ==
NE !=
LT <
LE <=
GT >
GE >=
PLUS -
MINUS \+
STAR \*
SLASH /
LAND &&
LOR \|\|
LPAREN \(
RPAREN \)
LBRACE \{
RBRACE \}
SEMI ;
WS [ \t\r\n]+
COMMENT //[^\n]*
