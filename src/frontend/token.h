#ifndef TOKEN_H
#define TOKEN_H

#include <stddef.h>
#include <stdint.h>

/**
 * 
 * 
 * 
 */
typedef enum
{
    TOKEN_EOF,                           // 0
    TOKEN_ERROR,                         // 1
    TOKEN_IDENTIFIER,                    // 2
    TOKEN_INTEGER,                       // 3
    TOKEN_FLOAT,                         // 4
    TOKEN_STRING,                        // 5

    TOKEN_IMPORT,                        // 6
    TOKEN_FN,                            // 7
    TOKEN_LET,                           // 8
    TOKEN_VAR,                           // 9
    TOKEN_CONST,                         // 10
    TOKEN_IF,                            // 11
    TOKEN_ELSE,                          // 12
    TOKEN_WHILE,                         // 13
    TOKEN_FOR,                           // 14
    TOKEN_BREAK,                         // 15
    TOKEN_CONTINUE,                      // 16
    TOKEN_RETURN,                        // 17
    TOKEN_TRUE,                          // 18
    TOKEN_FALSE,                         // 19

    TOKEN_LPAREN,                        // 20
    TOKEN_RPAREN,                        // 21
    TOKEN_LBRACE,                        // 22
    TOKEN_RBRACE,                        // 23
    TOKEN_LBRACKET,                      // 24
    TOKEN_RBRACKET,                      // 25
    TOKEN_PRIVATE,                       // 26
    TOKEN_PUBLIC,                        // 27
    TOKEN_PROTECTED,                     // 28
    TOKEN_COMMA,                         // 29
    TOKEN_SEMICOLON,                     // 30
    TOKEN_COLON,                         // 31
    TOKEN_DOT,                           // 32
    TOKEN_ARROW,                         // 33
    TOKEN_ASSIGN,                        // 34
    TOKEN_INCREMENT,                     // 35
    TOKEN_DECREMENT,                     // 36

    TOKEN_ADD,                           // 37
    TOKEN_SUB,                           // 38
    TOKEN_MUL,                           // 39
    TOKEN_DIV,                           // 40
    TOKEN_MOD,                           // 41
    TOKEN_NOT,                           // 42
    TOKEN_BIT_NOT,                       // 43
    TOKEN_SHIFT_LEFT,                    // 44
    TOKEN_SHIFT_RIGHT,                   // 45
    TOKEN_LESS,                          // 46
    TOKEN_LESS_EQUAL,                    // 47
    TOKEN_GREATER,                       // 48
    TOKEN_GREATER_EQUAL,                 // 49
    TOKEN_EQUAL,                         // 50
    TOKEN_NOT_EQUAL,                     // 51
    TOKEN_BIT_AND,                       // 52
    TOKEN_BIT_XOR,                       // 53
    TOKEN_BIT_OR,                        // 54
    TOKEN_LOGICAL_AND,                   // 55
    TOKEN_LOGICAL_OR,                    // 56
    TOKEN_SQRT,                          // 57
    TOKEN_ABS                            // 58
} TokenKind;

/**
 * 
 * 
 * 
 */
typedef struct _Token
{
    TokenKind kind;                      // 0
    const char *text;                    // 8
    size_t length;                       // 16
    uint32_t begin;                      // 24
    uint32_t end;                        // 28
} Token, *PToken;                        // 32

/**
 * 
 * 
 * 
 */
typedef struct _MlStructMember
{
    const char *name;                    // 0
    TokenKind type;                      // 8
    uint32_t offset;                     // 12
} MlStructMember, *PMlStructMember;      // 16

/**
 * 
 * 
 * 
 */
typedef struct _MlStructType
{
    const char *name;                    // 0
    PMlStructMember members;             // 8
    size_t member_count;                 // 16
    size_t size;                         // 24
} MlStructType, *PMlStructType;          // 32

#endif
