#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

#include "minilang.h"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

typedef enum
{
    /* Node kinds for the AST */
    // Basic arithmetic operators
    NODE_NUM,                                      // 0
    NODE_ADD,                                      // 1
    NODE_SUB,                                      // 2
    NODE_MUL,                                      // 3
    NODE_DIV,                                      // 4
    NODE_MOD,                                      // 5

    /* Bitwise operators */
    NODE_OR,          // Bitwise OR                // 6
    NODE_AND,         // Bitwise AND               // 7
    NODE_NOT,         // Bitwise NOT               // 8
    NODE_XOR,         // Bitwise XOR               // 9
    NODE_LEFT_SHIFT,  // Bitwise left shift        // 10
    NODE_RIGHT_SHIFT, // Bitwise right shift       // 11

    /* Self-made operators */
    NODE_SQRT,  // Square root --    |/2|          // 12
    NODE_CBRT,  // Cube root --      |/3|          // 13
    NODE_ABS,   // Absolute value -- |!|           // 14
    NODE_LOG,   // Logarithm --      |l|           // 15
    NODE_LOG2,  // Logarithm 2 --    |l2|          // 16
    NODE_LOG10, // Logarithm 10 --   |l10|         // 17
    NODE_EXP,   // Exponential --    |e|           // 18
} NODEKIND;

typedef struct _NODE
{
    NODEKIND kind;           // 0
    int val;                 // 4
    struct _NODE *left;      // 8
    struct _NODE *right;     // 16
} NODE, *PNODE;              // 24

// json parser for the AST nodes
const char *p;

void skip_ws(void)
{
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')
    {
        p++;
    }
}

static int operator_is(const char *op, const char *expected)
{
    size_t length = strlen(expected);
    return strncmp(op, expected, length) == 0 && op[length] == '"';
}

NODE *parse_json_ast(void)
{
    skip_ws();

    NODE *node = calloc(1, sizeof(NODE));
    if (strstr(p, "\"NumberLiteral\"") == p + 8)
    {
        node->kind = NODE_NUM;

        char *val_pos = strstr(p, "\"value\":");
        node->val = atoi(val_pos + 8);

        p = strchr(val_pos, '}') + 1;
    }
    else
    {
        char *op_pos = strstr(p, "\"operator\":");

        const char *op = op_pos + 12;
        if (operator_is(op, "+"))
        {
            node->kind = NODE_ADD;
        }
        else if (operator_is(op, "-"))
        {
            node->kind = NODE_SUB;
        }
        else if (operator_is(op, "*"))
        {
            node->kind = NODE_MUL;
        }
        else if (operator_is(op, "/"))
        {
            node->kind = NODE_DIV;
        }
        else if (operator_is(op, "%"))
        {
            node->kind = NODE_MOD;
        }
        else if (operator_is(op, "|"))
        {
            node->kind = NODE_OR;
        }
        else if (operator_is(op, "&"))
        {
            node->kind = NODE_AND;
        }
        else if (operator_is(op, "^"))
        {
            node->kind = NODE_XOR;
        }
        else if (operator_is(op, "~"))
        {
            node->kind = NODE_NOT;
        }
        else if (operator_is(op, "<<"))
        {
            node->kind = NODE_LEFT_SHIFT;
        }
        else if (operator_is(op, ">>"))
        {
            node->kind = NODE_RIGHT_SHIFT;
        }
        else if (operator_is(op, "|/2|"))
        {
            node->kind = NODE_SQRT;
        }
        else if (operator_is(op, "|!|"))
        {
            node->kind = NODE_ABS;
        }
        else if (operator_is(op, "|/3|"))
        {
            node->kind = NODE_CBRT;
        }
        else if (operator_is(op, "|l|"))
        {
            node->kind = NODE_LOG;
        }
        else if (operator_is(op, "|l2|"))
        {
            node->kind = NODE_LOG2;
        }
        else if (operator_is(op, "|l10|"))
        {
            node->kind = NODE_LOG10;
        }
        else if (operator_is(op, "|e|"))
        {
            node->kind = NODE_EXP;
        }

        p = strstr(op_pos, "\"left\":") + 7;
        node->left = parse_json_ast();
        p = strstr(p, "\"right\":") + 8;
        node->right = parse_json_ast();

        p = strchr(p, '}') + 1;
    }

    return node;
}

// Generate an Assembly by traversing the AST (Stackmachine)
void gen(NODE *node)
{
    if (node->kind == NODE_NUM)
    {
        printf("    mov w0, #%d\n", node->val);
        printf("    str x0, [sp, #-16]!\n");

        return;
    }

    gen(node->left);
    gen(node->right);

    printf("    ldr x1, [sp], #16\n"); // pop right -> x1
    printf("    ldr x0, [sp], #16\n"); // pop left -> x0

    if (node->kind == NODE_ADD)
    {
        printf("    add w0, w0, w1\n");
    }
    else if (node->kind == NODE_SUB)
    {
        printf("    sub w0, w0, w1\n");
    }
    else if (node->kind == NODE_MUL)
    {
        printf("    mul w0, w0, w1\n");
    }
    else if (node->kind == NODE_DIV)
    {
        printf("    sdiv w0, w0, w1\n");
    }
    else if (node->kind == NODE_MOD)
    {
        printf("    srem w0, w0, w1\n");
    }
    else if (node->kind == NODE_OR)
    {
        printf("    orr w0, w0, w1\n");
    }
    else if (node->kind == NODE_AND)
    {
        printf("    and w0, w0, w1\n");
    }
    else if (node->kind == NODE_XOR)
    {
        printf("    eor w0, w0, w1\n");
    }
    else if (node->kind == NODE_NOT)
    {
        printf("    mvn w0, w0\n");
    }
    else if (node->kind == NODE_LEFT_SHIFT)
    {
        printf("    lsl w0, w0, w1\n");
    }
    else if (node->kind == NODE_RIGHT_SHIFT)
    {
        printf("    lsr w0, w0, w1\n");
    }
    else if (node->kind == NODE_SQRT)
    {
        printf("    fsqrt w0, w0\n");
    }
    else if (node->kind == NODE_ABS)
    {
        printf("    fabs w0, w0\n");
    }
    else if (node->kind == NODE_CBRT)
    {
        printf("    fcbrt w0, w0\n");
    }
    else if (node->kind == NODE_LOG)
    {
        printf("    flog w0, w0\n");
    }
    else if (node->kind == NODE_LOG2)
    {
        printf("    flog2 w0, w0\n");
    }
    else if (node->kind == NODE_LOG10)
    {
        printf("    flog10 w0, w0\n");
    }
    else if (node->kind == NODE_EXP)
    {
        printf("    fexp w0, w0\n");
    }

    printf("    str x0, [sp, #-16]!\n");
}

int main(int argc, char **argv)
{
    if (argc == 2 && (strcmp(argv[1], "--parse") == 0 || strcmp(argv[1], "--strlen") == 0 ||
                      strcmp(argv[1], "--run") == 0))
    {
#ifdef _WIN32
        if (_setmode(_fileno(stdin), _O_BINARY) == -1 || _setmode(_fileno(stdout), _O_BINARY) == -1)
        {
            fputs("Error: could not configure binary streams\n", stderr);
            return 1;
        }
#endif
        if (strcmp(argv[1], "--parse") == 0)
            return parse_minilang(stdin, stdout, stderr);
        if (strcmp(argv[1], "--run") == 0)
            return run_minilang(stdin, stdout, stderr);
        return minilang_strlen_stream(stdin, stdout, stderr);
    }
    if (argc != 1)
    {
        fprintf(stderr, "Usage: %s [--parse|--strlen|--run]\n", argv[0]);
        return 1;
    }

    char buf[4096];
    size_t n = fread(buf, 1, sizeof(buf) - 1, stdin);
    buf[n] = '\0';

    p = buf;

    NODE *root = parse_json_ast();

    printf(".text\n");
    printf(".global main\n");
    printf("main:\n");

    gen(root);

    printf("    ldr x0, [sp], #16\n");
    printf("    ret\n");

    return 0;
}