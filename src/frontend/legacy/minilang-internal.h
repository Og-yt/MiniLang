#ifndef MINILANG_INTERNAL_H
#define MINILANG_INTERNAL_H

#include <stddef.h>
#include <stdio.h>

typedef enum
{
    TOKEN_IDENTIFIER,
    TOKEN_INTEGER,
    TOKEN_DOUBLE,
    TOKEN_STRING,
    TOKEN_BOOL,
    TOKEN_SYMBOL,
    TOKEN_EOF
} TokenKind;

typedef struct
{
    TokenKind kind;
    const char *text;
    size_t length;
    const char *value;
    size_t value_length;
} Token, *PToken;

typedef struct Node
{
    const char *kind;    // 8 
    const char *value;   // 16
    size_t value_length; // 24
    struct Node *first;  // 32
    struct Node *last;   // 40
    struct Node *next;   // 48
    struct Node *parent; // 56
} Node, *PNode;

typedef struct Allocation
{
    struct Allocation *next;
} Allocation, *PAllocation;

typedef enum
{
    PARSE_OK,          // 0
    PARSE_SYNTAX,      // 1
    PARSE_WHILE,       // 2
    PARSE_MEMORY,      // 3
    PARSE_DEPTH,       // 4
    PARSE_MEMORY_LIMIT // 5
} ParseError;

typedef struct
{
    Token *tokens;           // 8 
    size_t count;            // 16
    size_t capacity;         // 24
    size_t position;         // 32
    size_t depth;            // 40
    size_t function_depth;   // 48
    size_t memory_used;      // 56
    size_t memory_limit;     // 64
    Allocation *allocations; // 72
    ParseError error;        // 80
} Parser, *PParser;

typedef const Token CToken;
typedef CToken *PCToken;
typedef const Node CNode;
typedef CNode *PCNode;
typedef const Parser CParser;
typedef CParser *PCParser;

int parser_enter_nesting(Parser *parser);
void *parser_allocate(Parser *parser, size_t size);
void parser_destroy(Parser *parser);
int parser_tokenize(Parser *parser, const char *source, size_t length);
Token *peek(Parser *parser, size_t offset);
int token_is(const Token *token, const char *text);
int at(Parser *parser, const char *text);
int consume(Parser *parser, const char *text);
Token *identifier(Parser *parser);
Node *node(Parser *parser, const char *kind, const char *value, size_t length);
void add_child(Node *parent, Node *child);
Node *expression(Parser *parser);
Node *block(Parser *parser);
Node *parser_program(Parser *parser);
void print_ast(FILE *output, const Node *value);

Node *function_expression(Parser *parser);
Node *function_call(Parser *parser, const Token *name);
Node *return_statement(Parser *parser);
int execute_minilang(const Node *root, FILE *output, FILE *errors, size_t memory_limit);

#endif
