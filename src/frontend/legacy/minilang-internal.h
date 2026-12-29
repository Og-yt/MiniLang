#ifndef MINILANG_INTERNAL_H
#define MINILANG_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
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
typedef const Allocation CAllocation;
typedef CAllocation *PCAllocation;
typedef const Parser CParser;
typedef CParser *PCParser;

typedef FILE *PFILE;
typedef PFILE F3IO;

typedef const char *PCSTR;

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
