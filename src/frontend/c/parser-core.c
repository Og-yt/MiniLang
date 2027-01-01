#include "minilang-internal.h"

#include <stdint.h>
#include <stdlib.h>

int parser_enter_nesting(Parser *parser)
{
    if (parser->error != PARSE_OK)
    {
        return 0;
    }

    if (parser->depth >= 256) // Maximum nesting depth reached
    {
        parser->error = PARSE_DEPTH;
        return 0;
    }

    parser->depth++;
    return 1;
}

void *parser_allocate(Parser *parser, size_t size)
{
    if (size > SIZE_MAX - sizeof(Allocation))
    {
        parser->error = PARSE_MEMORY;
        return NULL;
    }
    size_t total = sizeof(Allocation) + size;
    if (total > parser->memory_limit - parser->memory_used)
    {
        parser->error = PARSE_MEMORY_LIMIT;
        return NULL;
    }

    Allocation *allocation = malloc(total);
    if (!allocation)
    {
        parser->error = PARSE_MEMORY;
        return NULL;
    }

    allocation->next = parser->allocations;
    parser->allocations = allocation;
    parser->memory_used += total;

    return allocation + 1;
}

void parser_destroy(Parser *parser)
{
    free(parser->tokens);
    while (parser->allocations)
    {
        Allocation *next = parser->allocations->next;
        free(parser->allocations);

        parser->allocations = next;
    }
}

