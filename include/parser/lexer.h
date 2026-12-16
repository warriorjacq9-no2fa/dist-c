#ifndef LEXER_H
#define LEXER_H

#include <stddef.h>

extern const char* const token_strings[];

enum token {
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_LBRACKET,
    TOK_RBRACKET,
    TOK_LBRACE,
    TOK_RBRACE,

    TOK_LOGINV,
    TOK_COMMA,
    TOK_SEMICOLON,
    TOK_COLON,
    TOK_TERNARYIF,

    TOK_BOOLINV,
    TOK_NEQ,

    TOK_PLUS,
    TOK_INC,

    TOK_MINUS,
    TOK_DEC,

    TOK_STAR,

    TOK_DIV,

    TOK_MOD,

    TOK_AMPERSAND,
    TOK_BOOLAND,

    TOK_XOR,

    TOK_OR,
    TOK_BOOLOR,

    TOK_LESS,
    TOK_LSHIFT,
    TOK_LEQ,

    TOK_GREATER,
    TOK_RSHIFT,
    TOK_GEQ,

    TOK_EQUALS,
    TOK_EQPLUS,
    TOK_EQMINUS,
    TOK_EQMUL,
    TOK_EQDIV,
    TOK_EQMOD,
    TOK_EQLSHIFT,
    TOK_EQRSHIFT,
    TOK_EQAND,
    TOK_EQXOR,
    TOK_EQOR,

    TOK_EQUALTO,

    TOK_STR,
    TOK_CHR,
    TOK_NUMBER,

    TOK_BREAK,
    TOK_CASE,
    TOK_DEFAULT,
    TOK_DO,
    TOK_ELSE,
    TOK_FOR,
    TOK_GOTO,
    TOK_IF,
    TOK_RETURN,
    TOK_SWITCH,
    TOK_WHILE,

    TOK_IDENT,
    TOK_CLASSIFIER,

    TOK_EOF,
};

void lex_init(char* data);

[[noreturn]] void error(const char* msg);
enum token lex_consume();
enum token lex_peek();
size_t lex_get_pos();
void lex_set_pos(size_t p);
size_t lex_get_line();
size_t lex_get_col();

char* lex_get_string();
char lex_get_char();
int lex_get_number();
char* lex_get_ident();

#endif