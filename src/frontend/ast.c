#include "ast.h"

#include <stdlib.h>

void ml_ast_arena_destroy(MlAstArena *arena)
{
    if (!arena)
    {
        return;
    }

    free(arena->nodes);
    arena->nodes = NULL;
    arena->count = 0;
    arena->capacity = 0;
}

const MlAst *ml_ast_get(const MlAstArena *arena, MlNodeId id)
{
    if (!arena || id == 0 || (size_t)id > arena->count)
    {
        return NULL;
    }

    return &arena->nodes[id - 1];
}