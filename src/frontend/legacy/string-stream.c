#include "minilang.h"

#include <stdint.h>
#include <string.h>

int minilang_strlen_stream(FILE *input, FILE *output, FILE *errors)
{
    unsigned char buffer[4096];
    size_t length = 0;
    int terminated = 0;
    size_t count;
    
    while ((count = fread(buffer, 1, sizeof(buffer), input)) != 0)
    {
        if (!terminated)
        {
            const unsigned char *nul = memchr(buffer, '\0', count);
            size_t part = nul ? (size_t)(nul - buffer) : count;
            if (part > SIZE_MAX - length)
            {
                fputs("Error: string is too long\n", errors);
                return 1;
            }

            length += part;
            terminated = nul != NULL;
        }
    }

    if (ferror(input))
    {
        fputs("Error: could not read string\n", errors);
        return 1;
    }

    if (fprintf(output, "%zu\n", length) < 0 || fflush(output) == EOF)
    {
        fputs("Error: could not write string length\n", errors);
        return 1;
    }

    return 0;
}

