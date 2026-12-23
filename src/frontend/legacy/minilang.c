#include "minilang.h"
#include "minilang-internal.h"

#include <stdint.h>
#include <stdlib.h>

static int process_minilang(FILE *input, FILE *output, FILE *errors, int execute)
{
    size_t length = 0, capacity = 4096;
    char *source = malloc(capacity);

    if (!source)
    {
        fputs("Error: out of memory\n", errors);
        return 1;
    }

    for (;;)
    {
        if (execute && length == 16u * 1024u * 1024u)
        {
            int next = fgetc(input);
            if (next != EOF)
            {
                free(source);
                fputs("Error: source exceeds 16 MiB limit\n", errors);
                return 1;
            }
            break;
        }
        if (length == capacity)
        {
            if (capacity > SIZE_MAX / 2)
            {
                free(source);
                fputs("Error: out of memory\n", errors);
                return 1;
            }

            capacity *= 2;

            char *grown = realloc(source, capacity);
            if (!grown)
            {
                free(source);
                fputs("Error: out of memory\n", errors);

                return 1;
            }

            source = grown;
        }

        size_t available = capacity - length;
        if (execute && available > 16u * 1024u * 1024u - length)
            available = 16u * 1024u * 1024u - length;
        size_t read = fread(source + length, 1, available, input);

        length += read;
        if (read == 0)
        {
            break;
        }
    }

    if (ferror(input))
    {
        free(source);
        fputs("Error: could not read source\n", errors);

        return 1;
    }

    Parser parser = {.memory_used = capacity,
                     .memory_limit = execute ? 128u * 1024u * 1024u : SIZE_MAX};

    Node *root = NULL;
    if (parser_tokenize(&parser, source, length))
    {
        root = parser_program(&parser);
    }

    int status = 0;
    if (parser.error == PARSE_OK && root)
    {
        if (execute)
        {
            status = execute_minilang(root, output, errors, parser.memory_limit - parser.memory_used);
        }
        else
        {
            print_ast(output, root);
            fputc('\n', output);
            if (fflush(output) == EOF || ferror(output))
            {
                fputs("Error: could not write AST\n", errors);
                status = 1;
            }
        }
    }
    else
    {
        const char *message = parser.error == PARSE_MEMORY_LIMIT ? "Error: memory limit exceeded\n"
                              : parser.error == PARSE_MEMORY  ? "Error: out of memory\n"
                              : parser.error == PARSE_DEPTH ? "Error: source nesting is too deep\n"
                              : parser.error == PARSE_WHILE
                                  ? "Syntax error: invalid while statement\n"
                                  : "Syntax error: could not parse the program\n";
        fputs(message, errors);
        status = 1;
    }

    parser_destroy(&parser);
    free(source);

    return status;
}

int parse_minilang(FILE *input, FILE *output, FILE *errors)
{
    return process_minilang(input, output, errors, 0);
}

int run_minilang(FILE *input, FILE *output, FILE *errors)
{
    return process_minilang(input, output, errors, 1);
}
