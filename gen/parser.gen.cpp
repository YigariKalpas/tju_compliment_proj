// GENERATED - DO NOT EDIT
// Project build: mc-gen specs/mini-c.lex specs/mini-c.y --out gen
#include "front/parser_tables.h"

namespace mc::front {
const ParserTables& parser_tables() {
    static const ParserTables tables = {
        { // productions
            {"Program", {"StatementList"}},
            {"StatementList", {"Statement", "StatementList"}},
            {"StatementList", {}},
            {"Statement", {"VarDecl"}},
            {"Statement", {"AssignStmt"}},
            {"Statement", {"IfStmt"}},
            {"Statement", {"WhileStmt"}},
            {"Statement", {"ReadStmt"}},
            {"Statement", {"WriteStmt"}},
            {"Statement", {"CompoundStmt"}},
            {"VarDecl", {"int", "IDENT", "SEMI"}},
            {"VarDecl", {"int", "IDENT", "ASSIGN", "Expr", "SEMI"}},
            {"AssignStmt", {"IDENT", "ASSIGN", "Expr", "SEMI"}},
            {"CompoundStmt", {"LBRACE", "StatementList", "RBRACE"}},
            {"IfStmt", {"if", "LPAREN", "Expr", "RPAREN", "Statement"}},
            {"IfStmt", {"if", "LPAREN", "Expr", "RPAREN", "Statement", "else", "Statement"}},
            {"WhileStmt", {"while", "LPAREN", "Expr", "RPAREN", "Statement"}},
            {"ReadStmt", {"read", "LPAREN", "IDENT", "RPAREN", "SEMI"}},
            {"WriteStmt", {"write", "LPAREN", "Expr", "RPAREN", "SEMI"}},
            {"Expr", {"OrExpr"}},
            {"OrExpr", {"OrExpr", "LOR", "AndExpr"}},
            {"OrExpr", {"AndExpr"}},
            {"AndExpr", {"AndExpr", "LAND", "RelExpr"}},
            {"AndExpr", {"RelExpr"}},
            {"RelExpr", {"AddExpr", "LT", "AddExpr"}},
            {"RelExpr", {"AddExpr", "GT", "AddExpr"}},
            {"RelExpr", {"AddExpr", "EQ", "AddExpr"}},
            {"RelExpr", {"AddExpr", "NE", "AddExpr"}},
            {"RelExpr", {"AddExpr", "LE", "AddExpr"}},
            {"RelExpr", {"AddExpr", "GE", "AddExpr"}},
            {"RelExpr", {"AddExpr"}},
            {"AddExpr", {"AddExpr", "PLUS", "Term"}},
            {"AddExpr", {"AddExpr", "MINUS", "Term"}},
            {"AddExpr", {"Term"}},
            {"Term", {"Term", "STAR", "Factor"}},
            {"Term", {"Term", "SLASH", "Factor"}},
            {"Term", {"Factor"}},
            {"Factor", {"IDENT"}},
            {"Factor", {"NUMBER"}},
            {"Factor", {"LPAREN", "Expr", "RPAREN"}},
            {"Factor", {"MINUS", "Factor"}},
        },
        { // states
            { // I0
                { // ACTION
                    {"$", {ActionKind::Reduce, 2}},
                    {"IDENT", {ActionKind::Shift, 1}},
                    {"LBRACE", {ActionKind::Shift, 7}},
                    {"if", {ActionKind::Shift, 3}},
                    {"int", {ActionKind::Shift, 2}},
                    {"read", {ActionKind::Shift, 5}},
                    {"while", {ActionKind::Shift, 4}},
                    {"write", {ActionKind::Shift, 6}},
                },
                { // GOTO
                    {"AssignStmt", 12},
                    {"CompoundStmt", 13},
                    {"IfStmt", 14},
                    {"Program", 8},
                    {"ReadStmt", 16},
                    {"Statement", 10},
                    {"StatementList", 9},
                    {"VarDecl", 11},
                    {"WhileStmt", 15},
                    {"WriteStmt", 17},
                }
            },
            { // I1
                { // ACTION
                    {"ASSIGN", {ActionKind::Shift, 18}},
                },
                { // GOTO
                }
            },
            { // I2
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 19}},
                },
                { // GOTO
                }
            },
            { // I3
                { // ACTION
                    {"LPAREN", {ActionKind::Shift, 20}},
                },
                { // GOTO
                }
            },
            { // I4
                { // ACTION
                    {"LPAREN", {ActionKind::Shift, 21}},
                },
                { // GOTO
                }
            },
            { // I5
                { // ACTION
                    {"LPAREN", {ActionKind::Shift, 22}},
                },
                { // GOTO
                }
            },
            { // I6
                { // ACTION
                    {"LPAREN", {ActionKind::Shift, 23}},
                },
                { // GOTO
                }
            },
            { // I7
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 1}},
                    {"LBRACE", {ActionKind::Shift, 7}},
                    {"RBRACE", {ActionKind::Reduce, 2}},
                    {"if", {ActionKind::Shift, 3}},
                    {"int", {ActionKind::Shift, 2}},
                    {"read", {ActionKind::Shift, 5}},
                    {"while", {ActionKind::Shift, 4}},
                    {"write", {ActionKind::Shift, 6}},
                },
                { // GOTO
                    {"AssignStmt", 12},
                    {"CompoundStmt", 13},
                    {"IfStmt", 14},
                    {"ReadStmt", 16},
                    {"Statement", 10},
                    {"StatementList", 24},
                    {"VarDecl", 11},
                    {"WhileStmt", 15},
                    {"WriteStmt", 17},
                }
            },
            { // I8
                { // ACTION
                    {"$", {ActionKind::Accept, 0}},
                },
                { // GOTO
                }
            },
            { // I9
                { // ACTION
                    {"$", {ActionKind::Reduce, 0}},
                },
                { // GOTO
                }
            },
            { // I10
                { // ACTION
                    {"$", {ActionKind::Reduce, 2}},
                    {"IDENT", {ActionKind::Shift, 1}},
                    {"LBRACE", {ActionKind::Shift, 7}},
                    {"RBRACE", {ActionKind::Reduce, 2}},
                    {"if", {ActionKind::Shift, 3}},
                    {"int", {ActionKind::Shift, 2}},
                    {"read", {ActionKind::Shift, 5}},
                    {"while", {ActionKind::Shift, 4}},
                    {"write", {ActionKind::Shift, 6}},
                },
                { // GOTO
                    {"AssignStmt", 12},
                    {"CompoundStmt", 13},
                    {"IfStmt", 14},
                    {"ReadStmt", 16},
                    {"Statement", 10},
                    {"StatementList", 25},
                    {"VarDecl", 11},
                    {"WhileStmt", 15},
                    {"WriteStmt", 17},
                }
            },
            { // I11
                { // ACTION
                    {"$", {ActionKind::Reduce, 3}},
                    {"IDENT", {ActionKind::Reduce, 3}},
                    {"LBRACE", {ActionKind::Reduce, 3}},
                    {"RBRACE", {ActionKind::Reduce, 3}},
                    {"else", {ActionKind::Reduce, 3}},
                    {"if", {ActionKind::Reduce, 3}},
                    {"int", {ActionKind::Reduce, 3}},
                    {"read", {ActionKind::Reduce, 3}},
                    {"while", {ActionKind::Reduce, 3}},
                    {"write", {ActionKind::Reduce, 3}},
                },
                { // GOTO
                }
            },
            { // I12
                { // ACTION
                    {"$", {ActionKind::Reduce, 4}},
                    {"IDENT", {ActionKind::Reduce, 4}},
                    {"LBRACE", {ActionKind::Reduce, 4}},
                    {"RBRACE", {ActionKind::Reduce, 4}},
                    {"else", {ActionKind::Reduce, 4}},
                    {"if", {ActionKind::Reduce, 4}},
                    {"int", {ActionKind::Reduce, 4}},
                    {"read", {ActionKind::Reduce, 4}},
                    {"while", {ActionKind::Reduce, 4}},
                    {"write", {ActionKind::Reduce, 4}},
                },
                { // GOTO
                }
            },
            { // I13
                { // ACTION
                    {"$", {ActionKind::Reduce, 9}},
                    {"IDENT", {ActionKind::Reduce, 9}},
                    {"LBRACE", {ActionKind::Reduce, 9}},
                    {"RBRACE", {ActionKind::Reduce, 9}},
                    {"else", {ActionKind::Reduce, 9}},
                    {"if", {ActionKind::Reduce, 9}},
                    {"int", {ActionKind::Reduce, 9}},
                    {"read", {ActionKind::Reduce, 9}},
                    {"while", {ActionKind::Reduce, 9}},
                    {"write", {ActionKind::Reduce, 9}},
                },
                { // GOTO
                }
            },
            { // I14
                { // ACTION
                    {"$", {ActionKind::Reduce, 5}},
                    {"IDENT", {ActionKind::Reduce, 5}},
                    {"LBRACE", {ActionKind::Reduce, 5}},
                    {"RBRACE", {ActionKind::Reduce, 5}},
                    {"else", {ActionKind::Reduce, 5}},
                    {"if", {ActionKind::Reduce, 5}},
                    {"int", {ActionKind::Reduce, 5}},
                    {"read", {ActionKind::Reduce, 5}},
                    {"while", {ActionKind::Reduce, 5}},
                    {"write", {ActionKind::Reduce, 5}},
                },
                { // GOTO
                }
            },
            { // I15
                { // ACTION
                    {"$", {ActionKind::Reduce, 6}},
                    {"IDENT", {ActionKind::Reduce, 6}},
                    {"LBRACE", {ActionKind::Reduce, 6}},
                    {"RBRACE", {ActionKind::Reduce, 6}},
                    {"else", {ActionKind::Reduce, 6}},
                    {"if", {ActionKind::Reduce, 6}},
                    {"int", {ActionKind::Reduce, 6}},
                    {"read", {ActionKind::Reduce, 6}},
                    {"while", {ActionKind::Reduce, 6}},
                    {"write", {ActionKind::Reduce, 6}},
                },
                { // GOTO
                }
            },
            { // I16
                { // ACTION
                    {"$", {ActionKind::Reduce, 7}},
                    {"IDENT", {ActionKind::Reduce, 7}},
                    {"LBRACE", {ActionKind::Reduce, 7}},
                    {"RBRACE", {ActionKind::Reduce, 7}},
                    {"else", {ActionKind::Reduce, 7}},
                    {"if", {ActionKind::Reduce, 7}},
                    {"int", {ActionKind::Reduce, 7}},
                    {"read", {ActionKind::Reduce, 7}},
                    {"while", {ActionKind::Reduce, 7}},
                    {"write", {ActionKind::Reduce, 7}},
                },
                { // GOTO
                }
            },
            { // I17
                { // ACTION
                    {"$", {ActionKind::Reduce, 8}},
                    {"IDENT", {ActionKind::Reduce, 8}},
                    {"LBRACE", {ActionKind::Reduce, 8}},
                    {"RBRACE", {ActionKind::Reduce, 8}},
                    {"else", {ActionKind::Reduce, 8}},
                    {"if", {ActionKind::Reduce, 8}},
                    {"int", {ActionKind::Reduce, 8}},
                    {"read", {ActionKind::Reduce, 8}},
                    {"while", {ActionKind::Reduce, 8}},
                    {"write", {ActionKind::Reduce, 8}},
                },
                { // GOTO
                }
            },
            { // I18
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"AddExpr", 34},
                    {"AndExpr", 32},
                    {"Expr", 30},
                    {"Factor", 36},
                    {"OrExpr", 31},
                    {"RelExpr", 33},
                    {"Term", 35},
                }
            },
            { // I19
                { // ACTION
                    {"ASSIGN", {ActionKind::Shift, 37}},
                    {"SEMI", {ActionKind::Shift, 38}},
                },
                { // GOTO
                }
            },
            { // I20
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"AddExpr", 34},
                    {"AndExpr", 32},
                    {"Expr", 39},
                    {"Factor", 36},
                    {"OrExpr", 31},
                    {"RelExpr", 33},
                    {"Term", 35},
                }
            },
            { // I21
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"AddExpr", 34},
                    {"AndExpr", 32},
                    {"Expr", 40},
                    {"Factor", 36},
                    {"OrExpr", 31},
                    {"RelExpr", 33},
                    {"Term", 35},
                }
            },
            { // I22
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 41}},
                },
                { // GOTO
                }
            },
            { // I23
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"AddExpr", 34},
                    {"AndExpr", 32},
                    {"Expr", 42},
                    {"Factor", 36},
                    {"OrExpr", 31},
                    {"RelExpr", 33},
                    {"Term", 35},
                }
            },
            { // I24
                { // ACTION
                    {"RBRACE", {ActionKind::Shift, 43}},
                },
                { // GOTO
                }
            },
            { // I25
                { // ACTION
                    {"$", {ActionKind::Reduce, 1}},
                    {"RBRACE", {ActionKind::Reduce, 1}},
                },
                { // GOTO
                }
            },
            { // I26
                { // ACTION
                    {"EQ", {ActionKind::Reduce, 37}},
                    {"GE", {ActionKind::Reduce, 37}},
                    {"GT", {ActionKind::Reduce, 37}},
                    {"LAND", {ActionKind::Reduce, 37}},
                    {"LE", {ActionKind::Reduce, 37}},
                    {"LOR", {ActionKind::Reduce, 37}},
                    {"LT", {ActionKind::Reduce, 37}},
                    {"MINUS", {ActionKind::Reduce, 37}},
                    {"NE", {ActionKind::Reduce, 37}},
                    {"PLUS", {ActionKind::Reduce, 37}},
                    {"RPAREN", {ActionKind::Reduce, 37}},
                    {"SEMI", {ActionKind::Reduce, 37}},
                    {"SLASH", {ActionKind::Reduce, 37}},
                    {"STAR", {ActionKind::Reduce, 37}},
                },
                { // GOTO
                }
            },
            { // I27
                { // ACTION
                    {"EQ", {ActionKind::Reduce, 38}},
                    {"GE", {ActionKind::Reduce, 38}},
                    {"GT", {ActionKind::Reduce, 38}},
                    {"LAND", {ActionKind::Reduce, 38}},
                    {"LE", {ActionKind::Reduce, 38}},
                    {"LOR", {ActionKind::Reduce, 38}},
                    {"LT", {ActionKind::Reduce, 38}},
                    {"MINUS", {ActionKind::Reduce, 38}},
                    {"NE", {ActionKind::Reduce, 38}},
                    {"PLUS", {ActionKind::Reduce, 38}},
                    {"RPAREN", {ActionKind::Reduce, 38}},
                    {"SEMI", {ActionKind::Reduce, 38}},
                    {"SLASH", {ActionKind::Reduce, 38}},
                    {"STAR", {ActionKind::Reduce, 38}},
                },
                { // GOTO
                }
            },
            { // I28
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"Factor", 44},
                }
            },
            { // I29
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"AddExpr", 34},
                    {"AndExpr", 32},
                    {"Expr", 45},
                    {"Factor", 36},
                    {"OrExpr", 31},
                    {"RelExpr", 33},
                    {"Term", 35},
                }
            },
            { // I30
                { // ACTION
                    {"SEMI", {ActionKind::Shift, 46}},
                },
                { // GOTO
                }
            },
            { // I31
                { // ACTION
                    {"LOR", {ActionKind::Shift, 47}},
                    {"RPAREN", {ActionKind::Reduce, 19}},
                    {"SEMI", {ActionKind::Reduce, 19}},
                },
                { // GOTO
                }
            },
            { // I32
                { // ACTION
                    {"LAND", {ActionKind::Shift, 48}},
                    {"LOR", {ActionKind::Reduce, 21}},
                    {"RPAREN", {ActionKind::Reduce, 21}},
                    {"SEMI", {ActionKind::Reduce, 21}},
                },
                { // GOTO
                }
            },
            { // I33
                { // ACTION
                    {"LAND", {ActionKind::Reduce, 23}},
                    {"LOR", {ActionKind::Reduce, 23}},
                    {"RPAREN", {ActionKind::Reduce, 23}},
                    {"SEMI", {ActionKind::Reduce, 23}},
                },
                { // GOTO
                }
            },
            { // I34
                { // ACTION
                    {"EQ", {ActionKind::Shift, 49}},
                    {"GE", {ActionKind::Shift, 54}},
                    {"GT", {ActionKind::Shift, 53}},
                    {"LAND", {ActionKind::Reduce, 30}},
                    {"LE", {ActionKind::Shift, 52}},
                    {"LOR", {ActionKind::Reduce, 30}},
                    {"LT", {ActionKind::Shift, 51}},
                    {"MINUS", {ActionKind::Shift, 56}},
                    {"NE", {ActionKind::Shift, 50}},
                    {"PLUS", {ActionKind::Shift, 55}},
                    {"RPAREN", {ActionKind::Reduce, 30}},
                    {"SEMI", {ActionKind::Reduce, 30}},
                },
                { // GOTO
                }
            },
            { // I35
                { // ACTION
                    {"EQ", {ActionKind::Reduce, 33}},
                    {"GE", {ActionKind::Reduce, 33}},
                    {"GT", {ActionKind::Reduce, 33}},
                    {"LAND", {ActionKind::Reduce, 33}},
                    {"LE", {ActionKind::Reduce, 33}},
                    {"LOR", {ActionKind::Reduce, 33}},
                    {"LT", {ActionKind::Reduce, 33}},
                    {"MINUS", {ActionKind::Reduce, 33}},
                    {"NE", {ActionKind::Reduce, 33}},
                    {"PLUS", {ActionKind::Reduce, 33}},
                    {"RPAREN", {ActionKind::Reduce, 33}},
                    {"SEMI", {ActionKind::Reduce, 33}},
                    {"SLASH", {ActionKind::Shift, 58}},
                    {"STAR", {ActionKind::Shift, 57}},
                },
                { // GOTO
                }
            },
            { // I36
                { // ACTION
                    {"EQ", {ActionKind::Reduce, 36}},
                    {"GE", {ActionKind::Reduce, 36}},
                    {"GT", {ActionKind::Reduce, 36}},
                    {"LAND", {ActionKind::Reduce, 36}},
                    {"LE", {ActionKind::Reduce, 36}},
                    {"LOR", {ActionKind::Reduce, 36}},
                    {"LT", {ActionKind::Reduce, 36}},
                    {"MINUS", {ActionKind::Reduce, 36}},
                    {"NE", {ActionKind::Reduce, 36}},
                    {"PLUS", {ActionKind::Reduce, 36}},
                    {"RPAREN", {ActionKind::Reduce, 36}},
                    {"SEMI", {ActionKind::Reduce, 36}},
                    {"SLASH", {ActionKind::Reduce, 36}},
                    {"STAR", {ActionKind::Reduce, 36}},
                },
                { // GOTO
                }
            },
            { // I37
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"AddExpr", 34},
                    {"AndExpr", 32},
                    {"Expr", 59},
                    {"Factor", 36},
                    {"OrExpr", 31},
                    {"RelExpr", 33},
                    {"Term", 35},
                }
            },
            { // I38
                { // ACTION
                    {"$", {ActionKind::Reduce, 10}},
                    {"IDENT", {ActionKind::Reduce, 10}},
                    {"LBRACE", {ActionKind::Reduce, 10}},
                    {"RBRACE", {ActionKind::Reduce, 10}},
                    {"else", {ActionKind::Reduce, 10}},
                    {"if", {ActionKind::Reduce, 10}},
                    {"int", {ActionKind::Reduce, 10}},
                    {"read", {ActionKind::Reduce, 10}},
                    {"while", {ActionKind::Reduce, 10}},
                    {"write", {ActionKind::Reduce, 10}},
                },
                { // GOTO
                }
            },
            { // I39
                { // ACTION
                    {"RPAREN", {ActionKind::Shift, 60}},
                },
                { // GOTO
                }
            },
            { // I40
                { // ACTION
                    {"RPAREN", {ActionKind::Shift, 61}},
                },
                { // GOTO
                }
            },
            { // I41
                { // ACTION
                    {"RPAREN", {ActionKind::Shift, 62}},
                },
                { // GOTO
                }
            },
            { // I42
                { // ACTION
                    {"RPAREN", {ActionKind::Shift, 63}},
                },
                { // GOTO
                }
            },
            { // I43
                { // ACTION
                    {"$", {ActionKind::Reduce, 13}},
                    {"IDENT", {ActionKind::Reduce, 13}},
                    {"LBRACE", {ActionKind::Reduce, 13}},
                    {"RBRACE", {ActionKind::Reduce, 13}},
                    {"else", {ActionKind::Reduce, 13}},
                    {"if", {ActionKind::Reduce, 13}},
                    {"int", {ActionKind::Reduce, 13}},
                    {"read", {ActionKind::Reduce, 13}},
                    {"while", {ActionKind::Reduce, 13}},
                    {"write", {ActionKind::Reduce, 13}},
                },
                { // GOTO
                }
            },
            { // I44
                { // ACTION
                    {"EQ", {ActionKind::Reduce, 40}},
                    {"GE", {ActionKind::Reduce, 40}},
                    {"GT", {ActionKind::Reduce, 40}},
                    {"LAND", {ActionKind::Reduce, 40}},
                    {"LE", {ActionKind::Reduce, 40}},
                    {"LOR", {ActionKind::Reduce, 40}},
                    {"LT", {ActionKind::Reduce, 40}},
                    {"MINUS", {ActionKind::Reduce, 40}},
                    {"NE", {ActionKind::Reduce, 40}},
                    {"PLUS", {ActionKind::Reduce, 40}},
                    {"RPAREN", {ActionKind::Reduce, 40}},
                    {"SEMI", {ActionKind::Reduce, 40}},
                    {"SLASH", {ActionKind::Reduce, 40}},
                    {"STAR", {ActionKind::Reduce, 40}},
                },
                { // GOTO
                }
            },
            { // I45
                { // ACTION
                    {"RPAREN", {ActionKind::Shift, 64}},
                },
                { // GOTO
                }
            },
            { // I46
                { // ACTION
                    {"$", {ActionKind::Reduce, 12}},
                    {"IDENT", {ActionKind::Reduce, 12}},
                    {"LBRACE", {ActionKind::Reduce, 12}},
                    {"RBRACE", {ActionKind::Reduce, 12}},
                    {"else", {ActionKind::Reduce, 12}},
                    {"if", {ActionKind::Reduce, 12}},
                    {"int", {ActionKind::Reduce, 12}},
                    {"read", {ActionKind::Reduce, 12}},
                    {"while", {ActionKind::Reduce, 12}},
                    {"write", {ActionKind::Reduce, 12}},
                },
                { // GOTO
                }
            },
            { // I47
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"AddExpr", 34},
                    {"AndExpr", 65},
                    {"Factor", 36},
                    {"RelExpr", 33},
                    {"Term", 35},
                }
            },
            { // I48
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"AddExpr", 34},
                    {"Factor", 36},
                    {"RelExpr", 66},
                    {"Term", 35},
                }
            },
            { // I49
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"AddExpr", 67},
                    {"Factor", 36},
                    {"Term", 35},
                }
            },
            { // I50
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"AddExpr", 68},
                    {"Factor", 36},
                    {"Term", 35},
                }
            },
            { // I51
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"AddExpr", 69},
                    {"Factor", 36},
                    {"Term", 35},
                }
            },
            { // I52
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"AddExpr", 70},
                    {"Factor", 36},
                    {"Term", 35},
                }
            },
            { // I53
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"AddExpr", 71},
                    {"Factor", 36},
                    {"Term", 35},
                }
            },
            { // I54
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"AddExpr", 72},
                    {"Factor", 36},
                    {"Term", 35},
                }
            },
            { // I55
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"Factor", 36},
                    {"Term", 73},
                }
            },
            { // I56
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"Factor", 36},
                    {"Term", 74},
                }
            },
            { // I57
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"Factor", 75},
                }
            },
            { // I58
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 26}},
                    {"LPAREN", {ActionKind::Shift, 29}},
                    {"MINUS", {ActionKind::Shift, 28}},
                    {"NUMBER", {ActionKind::Shift, 27}},
                },
                { // GOTO
                    {"Factor", 76},
                }
            },
            { // I59
                { // ACTION
                    {"SEMI", {ActionKind::Shift, 77}},
                },
                { // GOTO
                }
            },
            { // I60
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 1}},
                    {"LBRACE", {ActionKind::Shift, 7}},
                    {"if", {ActionKind::Shift, 3}},
                    {"int", {ActionKind::Shift, 2}},
                    {"read", {ActionKind::Shift, 5}},
                    {"while", {ActionKind::Shift, 4}},
                    {"write", {ActionKind::Shift, 6}},
                },
                { // GOTO
                    {"AssignStmt", 12},
                    {"CompoundStmt", 13},
                    {"IfStmt", 14},
                    {"ReadStmt", 16},
                    {"Statement", 78},
                    {"VarDecl", 11},
                    {"WhileStmt", 15},
                    {"WriteStmt", 17},
                }
            },
            { // I61
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 1}},
                    {"LBRACE", {ActionKind::Shift, 7}},
                    {"if", {ActionKind::Shift, 3}},
                    {"int", {ActionKind::Shift, 2}},
                    {"read", {ActionKind::Shift, 5}},
                    {"while", {ActionKind::Shift, 4}},
                    {"write", {ActionKind::Shift, 6}},
                },
                { // GOTO
                    {"AssignStmt", 12},
                    {"CompoundStmt", 13},
                    {"IfStmt", 14},
                    {"ReadStmt", 16},
                    {"Statement", 79},
                    {"VarDecl", 11},
                    {"WhileStmt", 15},
                    {"WriteStmt", 17},
                }
            },
            { // I62
                { // ACTION
                    {"SEMI", {ActionKind::Shift, 80}},
                },
                { // GOTO
                }
            },
            { // I63
                { // ACTION
                    {"SEMI", {ActionKind::Shift, 81}},
                },
                { // GOTO
                }
            },
            { // I64
                { // ACTION
                    {"EQ", {ActionKind::Reduce, 39}},
                    {"GE", {ActionKind::Reduce, 39}},
                    {"GT", {ActionKind::Reduce, 39}},
                    {"LAND", {ActionKind::Reduce, 39}},
                    {"LE", {ActionKind::Reduce, 39}},
                    {"LOR", {ActionKind::Reduce, 39}},
                    {"LT", {ActionKind::Reduce, 39}},
                    {"MINUS", {ActionKind::Reduce, 39}},
                    {"NE", {ActionKind::Reduce, 39}},
                    {"PLUS", {ActionKind::Reduce, 39}},
                    {"RPAREN", {ActionKind::Reduce, 39}},
                    {"SEMI", {ActionKind::Reduce, 39}},
                    {"SLASH", {ActionKind::Reduce, 39}},
                    {"STAR", {ActionKind::Reduce, 39}},
                },
                { // GOTO
                }
            },
            { // I65
                { // ACTION
                    {"LAND", {ActionKind::Shift, 48}},
                    {"LOR", {ActionKind::Reduce, 20}},
                    {"RPAREN", {ActionKind::Reduce, 20}},
                    {"SEMI", {ActionKind::Reduce, 20}},
                },
                { // GOTO
                }
            },
            { // I66
                { // ACTION
                    {"LAND", {ActionKind::Reduce, 22}},
                    {"LOR", {ActionKind::Reduce, 22}},
                    {"RPAREN", {ActionKind::Reduce, 22}},
                    {"SEMI", {ActionKind::Reduce, 22}},
                },
                { // GOTO
                }
            },
            { // I67
                { // ACTION
                    {"LAND", {ActionKind::Reduce, 26}},
                    {"LOR", {ActionKind::Reduce, 26}},
                    {"MINUS", {ActionKind::Shift, 56}},
                    {"PLUS", {ActionKind::Shift, 55}},
                    {"RPAREN", {ActionKind::Reduce, 26}},
                    {"SEMI", {ActionKind::Reduce, 26}},
                },
                { // GOTO
                }
            },
            { // I68
                { // ACTION
                    {"LAND", {ActionKind::Reduce, 27}},
                    {"LOR", {ActionKind::Reduce, 27}},
                    {"MINUS", {ActionKind::Shift, 56}},
                    {"PLUS", {ActionKind::Shift, 55}},
                    {"RPAREN", {ActionKind::Reduce, 27}},
                    {"SEMI", {ActionKind::Reduce, 27}},
                },
                { // GOTO
                }
            },
            { // I69
                { // ACTION
                    {"LAND", {ActionKind::Reduce, 24}},
                    {"LOR", {ActionKind::Reduce, 24}},
                    {"MINUS", {ActionKind::Shift, 56}},
                    {"PLUS", {ActionKind::Shift, 55}},
                    {"RPAREN", {ActionKind::Reduce, 24}},
                    {"SEMI", {ActionKind::Reduce, 24}},
                },
                { // GOTO
                }
            },
            { // I70
                { // ACTION
                    {"LAND", {ActionKind::Reduce, 28}},
                    {"LOR", {ActionKind::Reduce, 28}},
                    {"MINUS", {ActionKind::Shift, 56}},
                    {"PLUS", {ActionKind::Shift, 55}},
                    {"RPAREN", {ActionKind::Reduce, 28}},
                    {"SEMI", {ActionKind::Reduce, 28}},
                },
                { // GOTO
                }
            },
            { // I71
                { // ACTION
                    {"LAND", {ActionKind::Reduce, 25}},
                    {"LOR", {ActionKind::Reduce, 25}},
                    {"MINUS", {ActionKind::Shift, 56}},
                    {"PLUS", {ActionKind::Shift, 55}},
                    {"RPAREN", {ActionKind::Reduce, 25}},
                    {"SEMI", {ActionKind::Reduce, 25}},
                },
                { // GOTO
                }
            },
            { // I72
                { // ACTION
                    {"LAND", {ActionKind::Reduce, 29}},
                    {"LOR", {ActionKind::Reduce, 29}},
                    {"MINUS", {ActionKind::Shift, 56}},
                    {"PLUS", {ActionKind::Shift, 55}},
                    {"RPAREN", {ActionKind::Reduce, 29}},
                    {"SEMI", {ActionKind::Reduce, 29}},
                },
                { // GOTO
                }
            },
            { // I73
                { // ACTION
                    {"EQ", {ActionKind::Reduce, 31}},
                    {"GE", {ActionKind::Reduce, 31}},
                    {"GT", {ActionKind::Reduce, 31}},
                    {"LAND", {ActionKind::Reduce, 31}},
                    {"LE", {ActionKind::Reduce, 31}},
                    {"LOR", {ActionKind::Reduce, 31}},
                    {"LT", {ActionKind::Reduce, 31}},
                    {"MINUS", {ActionKind::Reduce, 31}},
                    {"NE", {ActionKind::Reduce, 31}},
                    {"PLUS", {ActionKind::Reduce, 31}},
                    {"RPAREN", {ActionKind::Reduce, 31}},
                    {"SEMI", {ActionKind::Reduce, 31}},
                    {"SLASH", {ActionKind::Shift, 58}},
                    {"STAR", {ActionKind::Shift, 57}},
                },
                { // GOTO
                }
            },
            { // I74
                { // ACTION
                    {"EQ", {ActionKind::Reduce, 32}},
                    {"GE", {ActionKind::Reduce, 32}},
                    {"GT", {ActionKind::Reduce, 32}},
                    {"LAND", {ActionKind::Reduce, 32}},
                    {"LE", {ActionKind::Reduce, 32}},
                    {"LOR", {ActionKind::Reduce, 32}},
                    {"LT", {ActionKind::Reduce, 32}},
                    {"MINUS", {ActionKind::Reduce, 32}},
                    {"NE", {ActionKind::Reduce, 32}},
                    {"PLUS", {ActionKind::Reduce, 32}},
                    {"RPAREN", {ActionKind::Reduce, 32}},
                    {"SEMI", {ActionKind::Reduce, 32}},
                    {"SLASH", {ActionKind::Shift, 58}},
                    {"STAR", {ActionKind::Shift, 57}},
                },
                { // GOTO
                }
            },
            { // I75
                { // ACTION
                    {"EQ", {ActionKind::Reduce, 34}},
                    {"GE", {ActionKind::Reduce, 34}},
                    {"GT", {ActionKind::Reduce, 34}},
                    {"LAND", {ActionKind::Reduce, 34}},
                    {"LE", {ActionKind::Reduce, 34}},
                    {"LOR", {ActionKind::Reduce, 34}},
                    {"LT", {ActionKind::Reduce, 34}},
                    {"MINUS", {ActionKind::Reduce, 34}},
                    {"NE", {ActionKind::Reduce, 34}},
                    {"PLUS", {ActionKind::Reduce, 34}},
                    {"RPAREN", {ActionKind::Reduce, 34}},
                    {"SEMI", {ActionKind::Reduce, 34}},
                    {"SLASH", {ActionKind::Reduce, 34}},
                    {"STAR", {ActionKind::Reduce, 34}},
                },
                { // GOTO
                }
            },
            { // I76
                { // ACTION
                    {"EQ", {ActionKind::Reduce, 35}},
                    {"GE", {ActionKind::Reduce, 35}},
                    {"GT", {ActionKind::Reduce, 35}},
                    {"LAND", {ActionKind::Reduce, 35}},
                    {"LE", {ActionKind::Reduce, 35}},
                    {"LOR", {ActionKind::Reduce, 35}},
                    {"LT", {ActionKind::Reduce, 35}},
                    {"MINUS", {ActionKind::Reduce, 35}},
                    {"NE", {ActionKind::Reduce, 35}},
                    {"PLUS", {ActionKind::Reduce, 35}},
                    {"RPAREN", {ActionKind::Reduce, 35}},
                    {"SEMI", {ActionKind::Reduce, 35}},
                    {"SLASH", {ActionKind::Reduce, 35}},
                    {"STAR", {ActionKind::Reduce, 35}},
                },
                { // GOTO
                }
            },
            { // I77
                { // ACTION
                    {"$", {ActionKind::Reduce, 11}},
                    {"IDENT", {ActionKind::Reduce, 11}},
                    {"LBRACE", {ActionKind::Reduce, 11}},
                    {"RBRACE", {ActionKind::Reduce, 11}},
                    {"else", {ActionKind::Reduce, 11}},
                    {"if", {ActionKind::Reduce, 11}},
                    {"int", {ActionKind::Reduce, 11}},
                    {"read", {ActionKind::Reduce, 11}},
                    {"while", {ActionKind::Reduce, 11}},
                    {"write", {ActionKind::Reduce, 11}},
                },
                { // GOTO
                }
            },
            { // I78
                { // ACTION
                    {"$", {ActionKind::Reduce, 14}},
                    {"IDENT", {ActionKind::Reduce, 14}},
                    {"LBRACE", {ActionKind::Reduce, 14}},
                    {"RBRACE", {ActionKind::Reduce, 14}},
                    {"else", {ActionKind::Shift, 82}},
                    {"if", {ActionKind::Reduce, 14}},
                    {"int", {ActionKind::Reduce, 14}},
                    {"read", {ActionKind::Reduce, 14}},
                    {"while", {ActionKind::Reduce, 14}},
                    {"write", {ActionKind::Reduce, 14}},
                },
                { // GOTO
                }
            },
            { // I79
                { // ACTION
                    {"$", {ActionKind::Reduce, 16}},
                    {"IDENT", {ActionKind::Reduce, 16}},
                    {"LBRACE", {ActionKind::Reduce, 16}},
                    {"RBRACE", {ActionKind::Reduce, 16}},
                    {"else", {ActionKind::Reduce, 16}},
                    {"if", {ActionKind::Reduce, 16}},
                    {"int", {ActionKind::Reduce, 16}},
                    {"read", {ActionKind::Reduce, 16}},
                    {"while", {ActionKind::Reduce, 16}},
                    {"write", {ActionKind::Reduce, 16}},
                },
                { // GOTO
                }
            },
            { // I80
                { // ACTION
                    {"$", {ActionKind::Reduce, 17}},
                    {"IDENT", {ActionKind::Reduce, 17}},
                    {"LBRACE", {ActionKind::Reduce, 17}},
                    {"RBRACE", {ActionKind::Reduce, 17}},
                    {"else", {ActionKind::Reduce, 17}},
                    {"if", {ActionKind::Reduce, 17}},
                    {"int", {ActionKind::Reduce, 17}},
                    {"read", {ActionKind::Reduce, 17}},
                    {"while", {ActionKind::Reduce, 17}},
                    {"write", {ActionKind::Reduce, 17}},
                },
                { // GOTO
                }
            },
            { // I81
                { // ACTION
                    {"$", {ActionKind::Reduce, 18}},
                    {"IDENT", {ActionKind::Reduce, 18}},
                    {"LBRACE", {ActionKind::Reduce, 18}},
                    {"RBRACE", {ActionKind::Reduce, 18}},
                    {"else", {ActionKind::Reduce, 18}},
                    {"if", {ActionKind::Reduce, 18}},
                    {"int", {ActionKind::Reduce, 18}},
                    {"read", {ActionKind::Reduce, 18}},
                    {"while", {ActionKind::Reduce, 18}},
                    {"write", {ActionKind::Reduce, 18}},
                },
                { // GOTO
                }
            },
            { // I82
                { // ACTION
                    {"IDENT", {ActionKind::Shift, 1}},
                    {"LBRACE", {ActionKind::Shift, 7}},
                    {"if", {ActionKind::Shift, 3}},
                    {"int", {ActionKind::Shift, 2}},
                    {"read", {ActionKind::Shift, 5}},
                    {"while", {ActionKind::Shift, 4}},
                    {"write", {ActionKind::Shift, 6}},
                },
                { // GOTO
                    {"AssignStmt", 12},
                    {"CompoundStmt", 13},
                    {"IfStmt", 14},
                    {"ReadStmt", 16},
                    {"Statement", 83},
                    {"VarDecl", 11},
                    {"WhileStmt", 15},
                    {"WriteStmt", 17},
                }
            },
            { // I83
                { // ACTION
                    {"$", {ActionKind::Reduce, 15}},
                    {"IDENT", {ActionKind::Reduce, 15}},
                    {"LBRACE", {ActionKind::Reduce, 15}},
                    {"RBRACE", {ActionKind::Reduce, 15}},
                    {"else", {ActionKind::Reduce, 15}},
                    {"if", {ActionKind::Reduce, 15}},
                    {"int", {ActionKind::Reduce, 15}},
                    {"read", {ActionKind::Reduce, 15}},
                    {"while", {ActionKind::Reduce, 15}},
                    {"write", {ActionKind::Reduce, 15}},
                },
                { // GOTO
                }
            },
        }
    };
    return tables;
}
}  // namespace mc::front
