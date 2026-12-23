#ifndef MINILANG_INTERNAL_H
#define MINILANG_INTERNAL_H

#include <stddef.h>
#include <stdio.h>

typedef enum
{
    TOKEN_IDENTIFIER, TOKEN_INTEGER, TOKEN_DOUBLE, TOKEN_STRING, TOKEN_SYMBOL, TOKEN_EOF
} TokenKind;

typedef struct
{
    TokenKind kind;
    const char *text;
    size_t length;
    const char *value;
    size_t value_length;
} Token;

typedef struct Node
{
    const char *kind;
    const char *value;
    size_t value_length;
    struct Node *first;
    struct Node *last;
    struct Node *next;
    struct Node *parent;
} Node;

typedef struct Allocation
{
    struct Allocation *next;
} Allocation;

typedef enum
{
    PARSE_OK, PARSE_SYNTAX, PARSE_WHILE, PARSE_MEMORY, PARSE_DEPTH, PARSE_MEMORY_LIMIT
} ParseError;

typedef struct
{
    Token *tokens;
    size_t count;
    size_t capacity;
    size_t position;
    size_t depth;
    size_t function_depth;
    size_t memory_used;
    size_t memory_limit;
    Allocation *allocations;
    ParseError error;
} Parser;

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
