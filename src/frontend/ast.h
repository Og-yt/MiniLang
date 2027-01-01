#ifndef AST_H
#define AST_H

#include <stddef.h>
#include <stdint.h>

typedef uint32_t MlTypeId;
typedef uint32_t MlNodeId;

/**
 * 
 * 
 * 
 */
typedef enum
{
    ML_AST_PROGRAM,               // 0
    ML_AST_IMPORT,                // 1
    ML_AST_FUNCTION,              // 2
    ML_AST_PARAMETERS,            // 3
    ML_AST_PARAMETER,             // 4
    ML_AST_TYPE,                  // 5
    ML_AST_BLOCK,                 // 6
    ML_AST_BINDING,               // 7
    ML_AST_ARRAY_DECLARATION,     // 8
    ML_AST_ASSIGNMENT,            // 9
    ML_AST_IF,                    // 10
    ML_AST_WHILE,                 // 11
    ML_AST_FOR,                   // 12
    ML_AST_RETURN,                // 13
    ML_AST_BREAK,                 // 14
    ML_AST_CONTINUE,              // 15
    ML_AST_EXPRESSION_STATEMENT,  // 16
    ML_AST_IDENTIFIER,            // 17
    ML_AST_INTEGER,               // 18
    ML_AST_FLOAT,                 // 19
    ML_AST_STRING,                // 20
    ML_AST_BOOLEAN,               // 21
    ML_AST_CALL,                  // 22
    ML_AST_INDEX,                 // 23
    ML_AST_MEMBER,                // 24
    ML_AST_BINARY,                // 25
    ML_AST_UNARY,                 // 26

    // structure-related AST nodes
    ML_AST_STRUCT_DECLARATION,    // 27
    ML_AST_TYPEDEF,               // 28
    ML_AST_STRUCT_MEMBER,         // 29
    ML_AST_ADDRESS,               // 30
    ML_AST_DEREFERENCE,           // 31

    // class-related AST nodes
    ML_AST_CLASS_DECLARATION,     // 32
    ML_AST_METHOD,                // 33
    ML_AST_CLASS_MEMBER,          // 34
    ML_AST_CONSTRUCTOR,           // 35
} MlAstKind;

/**
 * 
 * 
 * 
 */
enum
{
    ML_AST_CLASS_PRIVATE = 1u // 1
};

/**
 * 
 * 
 */
typedef enum
{
    ML_OP_NONE,                   // 0
    ML_OP_ADD,                    // 1
    ML_OP_SUB,                    // 2
    ML_OP_MUL,                    // 3
    ML_OP_DIV,                    // 4
    ML_OP_MOD,                    // 5
    ML_OP_SHIFT_LEFT,             // 6
    ML_OP_SHIFT_RIGHT,            // 7
    ML_OP_LESS,                   // 8
    ML_OP_LESS_EQUAL,             // 9
    ML_OP_GREATER,                // 10
    ML_OP_GREATER_EQUAL,          // 11
    ML_OP_EQUAL,                  // 12
    ML_OP_NOT_EQUAL,              // 13
    ML_OP_BIT_AND,                // 14
    ML_OP_BIT_XOR,                // 15
    ML_OP_BIT_OR,                 // 16
    ML_OP_LOGICAL_AND,            // 17
    ML_OP_LOGICAL_OR,             // 18
    ML_OP_NEGATE,                 // 19
    ML_OP_NOT,                    // 20
    ML_OP_BIT_NOT,                // 21
    ML_OP_INCREMENT,              // 22
    ML_OP_DECREMENT,              // 23
    ML_OP_SQRT,                   // 24
    ML_OP_ABS                     // 25
} MlOp;

/**
 * 
 * 
 * 
 */
typedef struct _MlAst
{
    MlAstKind kind;        // 0
    MlTypeId type;         // 4
    uint32_t begin;        // 8
    uint32_t end;          // 16
    MlNodeId first_child;  // 20
    MlNodeId last_child;   // 24
    MlNodeId next_sibling; // 28
    const char *text;      // 32
    size_t text_length;    // 40
    MlOp op;               // 48
    uint32_t flags;        // 52
} MlAst, *PMlAst;          // 56

/**
 * 
 * 
 * 
 */
typedef struct _MlAstArena
{
    MlAst *nodes;           // 0
    size_t count;           // 8
    size_t capacity;        // 16
} MlAstArena, *PMlAstArena; // 24

void ml_ast_arena_destroy(MlAstArena *arena);
const MlAst *ml_ast_get(const MlAstArena *arena, MlNodeId id);

#endif
