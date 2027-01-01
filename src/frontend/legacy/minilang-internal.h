#ifndef MINILANG_INTERNAL_H
#define MINILANG_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef const char *PCSTR;

/**
 * 
 * 
 * 
 */
typedef enum
{
    TOKEN_IDENTIFIER,                 // 0
    TOKEN_INTEGER,                    // 1
    TOKEN_DOUBLE,                     // 2
    TOKEN_STRING,                     // 3
    TOKEN_BOOL,                       // 4
    TOKEN_SYMBOL,                     // 5
    TOKEN_EOF                         // 6
} TokenKind;

/**
 * 
 * 
 * 
 */
typedef struct
{
    TokenKind kind;                   // 0
    PCSTR text;                       // 8
    size_t length;                    // 16
    PCSTR value;                      // 24
    size_t value_length;              // 32
} Token, *PToken;                     // 40

/**
 * 
 * 
 * 
 */
typedef struct _Node
{
    PCSTR kind;                       // 0
    PCSTR value;                      // 8
    size_t value_length;              // 16
    struct _Node *first;              // 24
    struct _Node *last;               // 32
    struct _Node *next;               // 40
    struct _Node *parent;             // 48
} Node, *PNode;                       // 56

/**
 * 
 * 
 * 
 */
typedef struct _Allocation
{
    struct _Allocation *next;         // 0
} Allocation, *PAllocation;           // 8

/**
 * 
 * 
 * 
 */
typedef enum
{
    PARSE_OK,                         // 0
    PARSE_SYNTAX,                     // 1
    PARSE_WHILE,                      // 2
    PARSE_MEMORY,                     // 3
    PARSE_DEPTH,                      // 4
    PARSE_MEMORY_LIMIT                // 5
} ParseError;

/**
 * 
 * 
 * 
 */
typedef struct
{
    Token *tokens;                    // 0 
    size_t count;                     // 8
    size_t capacity;                  // 16
    size_t position;                  // 24
    size_t depth;                     // 32
    size_t function_depth;            // 40
    size_t memory_used;               // 48
    size_t memory_limit;              // 56
    PAllocation allocations;          // 64
    ParseError error;                 // 72
} Parser, *PParser;                   // 80

typedef const Token CToken;
typedef CToken *PCToken;
typedef const Node CNode;
typedef CNode *PCNode;
typedef const Allocation CAllocation;
typedef CAllocation *PCAllocation;
typedef const Parser CParser;
typedef CParser *PCParser;

typedef FILE *PFILE;
typedef PFILE F3IO;

typedef int MINIBOOL, *PMINIBOOL;
typedef int64_t MINIINT, *PMINIINT;
typedef double MININUM;
typedef char MINISTR, *PMINISTR;

typedef PMINIINT MINIARRDATA;
typedef PMINISTR MINISTRDATA;

int parser_enter_nesting(PParser parser);
void *parser_allocate(PParser parser, size_t size);
void parser_destroy(PParser parser);
int parser_tokenize(PParser parser, PCSTR source, size_t length);
size_t minilang_lexer_decode_utf8(PCSTR text, size_t length, uint32_t *codepoint);
int minilang_lexer_is_letter(uint32_t codepoint);
int minilang_lexer_is_number(uint32_t codepoint);
int minilang_lexer_is_space(uint32_t codepoint);
int minilang_lexer_push_token(PParser parser, PCToken token);
PToken peek(PParser parser, size_t offset);
int token_is(PCToken token, PCSTR text);
int at(PParser parser, PCSTR text);
int consume(PParser parser, PCSTR text);
PToken identifier(PParser parser);
PNode node(PParser parser, PCSTR kind, PCSTR value, size_t length);
void add_child(PNode parent, PNode child);
PNode expression(PParser parser);
PNode block(PParser parser);
PNode parser_program(PParser parser);
void print_ast(F3IO output, PCNode value);

PNode function_expression(PParser parser);
PNode function_call(PParser parser, PCToken name);
PNode return_statement(PParser parser);
int execute_minilang(PCNode root, F3IO output, F3IO errors, size_t memory_limit);

#endif
