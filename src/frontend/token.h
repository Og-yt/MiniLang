#ifndef TOKEN_H
#define TOKEN_H

#include <stddef.h>
#include <stdint.h>

typedef enum
{
    TOKEN_EOF,
    TOKEN_ERROR,
    TOKEN_IDENTIFIER,
    TOKEN_INTEGER,
    TOKEN_FLOAT,
    TOKEN_STRING,

    TOKEN_IMPORT,
    TOKEN_FN,
    TOKEN_LET,
    TOKEN_VAR,
    TOKEN_CONST,
    TOKEN_IF,
    TOKEN_ELSE,
    TOKEN_WHILE,
    TOKEN_FOR,
    TOKEN_BREAK,
    TOKEN_CONTINUE,
    TOKEN_RETURN,
    TOKEN_TRUE,
    TOKEN_FALSE,

    TOKEN_LPAREN,
    TOKEN_RPAREN,
    TOKEN_LBRACE,
    TOKEN_RBRACE,
    TOKEN_LBRACKET,
    TOKEN_RBRACKET,
    TOKEN_PRIVATE,
    TOKEN_PUBLIC,
    TOKEN_PROTECTED,
    TOKEN_COMMA,
    TOKEN_SEMICOLON,
    TOKEN_COLON,
    TOKEN_DOT,
    TOKEN_ARROW,
    TOKEN_ASSIGN,
    TOKEN_INCREMENT,
    TOKEN_DECREMENT,

    TOKEN_ADD,
    TOKEN_SUB,
    TOKEN_MUL,
    TOKEN_DIV,
    TOKEN_MOD,
    TOKEN_NOT,
    TOKEN_BIT_NOT,
    TOKEN_SHIFT_LEFT,
    TOKEN_SHIFT_RIGHT,
    TOKEN_LESS,
    TOKEN_LESS_EQUAL,
    TOKEN_GREATER,
    TOKEN_GREATER_EQUAL,
    TOKEN_EQUAL,
    TOKEN_NOT_EQUAL,
    TOKEN_BIT_AND,
    TOKEN_BIT_XOR,
    TOKEN_BIT_OR,
    TOKEN_LOGICAL_AND,
    TOKEN_LOGICAL_OR,
    TOKEN_SQRT,
    TOKEN_ABS
} TokenKind;

typedef struct _Token
{
    TokenKind kind;
    const char *text;
    size_t length;
    uint32_t begin;
    uint32_t end;
} Token, *PToken;

typedef struct MlStructMember
{
    const char *name;
    TokenKind type;
    uint32_t offset;
} MlStructMember;

typedef struct _MlStructType
{
    const char *name;
    MlStructMember *members;
    size_t member_count;
    size_t size;
} MlStructType, *PMlStructType;

#endif
