#ifndef PARSER_H
#define PARSER_H

#include "ast.h"
#include "token.h"

#include <stddef.h>

typedef enum
{
    ML_PARSE_OK,                    // 0
    ML_PARSE_SYNTAX_ERROR,          // 1
    ML_PARSE_DEPTH_ERROR,           // 2
    ML_PARSE_MEMORY_ERROR           // 3
} MlParseError;     
     
typedef struct _Parser     
{     
    const Token *tokens;            // 0
    size_t token_count;             // 8
    size_t position;                // 16
    size_t depth;                   // 24
    size_t error_position;          // 32
    MlParseError error;             // 40
    MlAstArena *arena;              // 48
} Parser, *PParser;                 // 56

void ml_parser_init(Parser *parser, const Token *tokens, size_t token_count, MlAstArena *arena);
MlNodeId ml_parser_parse(Parser *parser);

#endif
