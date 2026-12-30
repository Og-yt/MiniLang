#ifndef AST_H
#define AST_H

#include <stddef.h>
#include <stdint.h>

typedef uint32_t MlTypeId;
typedef uint32_t MlNodeId;

typedef enum
{
    ML_AST_PROGRAM,
    ML_AST_IMPORT,
    ML_AST_FUNCTION,
    ML_AST_PARAMETERS,
    ML_AST_PARAMETER,
    ML_AST_TYPE,
    ML_AST_BLOCK,
    ML_AST_BINDING,
    ML_AST_ARRAY_DECLARATION,
    ML_AST_ASSIGNMENT,
    ML_AST_IF,
    ML_AST_WHILE,
    ML_AST_FOR,
    ML_AST_RETURN,
    ML_AST_BREAK,
    ML_AST_CONTINUE,
    ML_AST_EXPRESSION_STATEMENT,
    ML_AST_IDENTIFIER,
    ML_AST_INTEGER,
    ML_AST_FLOAT,
    ML_AST_STRING,
    ML_AST_BOOLEAN,
    ML_AST_CALL,
    ML_AST_INDEX,
    ML_AST_MEMBER,
    ML_AST_BINARY,
    ML_AST_UNARY,

    // structure-related AST nodes
    ML_AST_STRUCT_DECLARATION,
    ML_AST_TYPEDEF,
    ML_AST_STRUCT_MEMBER,
    ML_AST_ADDRESS,
    ML_AST_DEREFERENCE,

    // class-related AST nodes
    ML_AST_CLASS_DECLARATION,
    ML_AST_METHOD,
    ML_AST_CLASS_MEMBER,
    ML_AST_CONSTRUCTOR,
} MlAstKind;

enum
{
    ML_AST_CLASS_PRIVATE = 1u
};

typedef enum
{
    ML_OP_NONE,
    ML_OP_ADD,
    ML_OP_SUB,
    ML_OP_MUL,
    ML_OP_DIV,
    ML_OP_MOD,
    ML_OP_SHIFT_LEFT,
    ML_OP_SHIFT_RIGHT,
    ML_OP_LESS,
    ML_OP_LESS_EQUAL,
    ML_OP_GREATER,
    ML_OP_GREATER_EQUAL,
    ML_OP_EQUAL,
    ML_OP_NOT_EQUAL,
    ML_OP_BIT_AND,
    ML_OP_BIT_XOR,
    ML_OP_BIT_OR,
    ML_OP_LOGICAL_AND,
    ML_OP_LOGICAL_OR,
    ML_OP_NEGATE,
    ML_OP_NOT,
    ML_OP_BIT_NOT,
    ML_OP_INCREMENT,
    ML_OP_DECREMENT,
    ML_OP_SQRT,
    ML_OP_ABS
} MlOp;

typedef struct _MlAst
{
    MlAstKind kind;
    MlTypeId type;
    uint32_t begin;
    uint32_t end;
    MlNodeId first_child;
    MlNodeId last_child;
    MlNodeId next_sibling;
    const char *text;
    size_t text_length;
    MlOp op;
    uint32_t flags;
} MlAst, *PMlAst;

typedef struct _MlAstArena
{
    MlAst *nodes;
    size_t count;
    size_t capacity;
} MlAstArena, *PMlAstArena;

void ml_ast_arena_destroy(MlAstArena *arena);
const MlAst *ml_ast_get(const MlAstArena *arena, MlNodeId id);

#endif
