#include <stdint.h>

typedef uint32_t MlTypeId;
typedef uint32_t MlNodeId;

typedef enum
{
    ML_AST_INT,
    ML_AST_BINARY,
    ML_AST_UNARY
} MlAstKind;

typedef enum
{
    ML_OP_ADD,
    ML_OP_SUB,
    ML_OP_MUL,
    ML_OP_DIV,
    ML_OP_SQRT,
    ML_OP_ABS
} MlOp;

typedef struct
{
    MlAstKind kind;
    MlTypeId type;

    uint32_t begin;
    uint32_t end;

    union
    {
        int64_t integer;

        struct
        {
            MlOp op;
            MlNodeId lhs, rhs;
        } binary;

        struct
        {
            MlOp op;
            MlNodeId operand;
        } unary;
    } as;
} MlAst;