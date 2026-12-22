#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "minilang.h"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

typedef enum
{
    NODE_NUM,
    NODE_ADD,
    NODE_SUB
} NODEKIND;

typedef struct NODE
{
    NODEKIND kind;
    int val;
    struct NODE *left;
    struct NODE *right;
} NODE;

// json parser for the AST nodes
const char *p;

void skip_ws(void)
{
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')
    {
        p++;
    }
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
        
        node->kind = (*(op_pos + 12) == '+') ? NODE_ADD : NODE_SUB;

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