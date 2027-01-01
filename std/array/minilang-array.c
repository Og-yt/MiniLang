#include "minilang-array.h"
#include "runtime-internal.h"

#include <inttypes.h>
#include <stdint.h>

Value minilang_array_create(Runtime *rt, size_t length)
{
    if (length > SIZE_MAX / sizeof(int64_t))
    {
        runtime_fail(rt, "Error: out of memory");
        return (Value){.kind = V_NONE};
    }

    Array *array = runtime_allocate(rt, sizeof(*array));
    if (!array)
        return (Value){.kind = V_NONE};

    array->data = runtime_allocate(rt, length * sizeof(*array->data));
    if (!array->data)
    {
        runtime_deallocate(rt, array);
        return (Value){.kind = V_NONE};
    }

    array->length = length;
    array->refs = 1;
    return (Value){.kind = V_ARRAY, .as.array = array};
}

int minilang_array_resolve_index(Runtime *rt, Value array, Value position, size_t *index)
{
    if (array.kind != V_ARRAY)
    {
        runtime_fail(rt, "Runtime error: only arrays can be indexed");
    }
    else if (position.kind != V_INT)
    {
        runtime_fail(rt, "Runtime error: array index must be an integer");
    }
    else if (position.as.integer < 0 ||
             (uint64_t)position.as.integer >= array.as.array->length)
    {
        runtime_fail(rt, "Runtime error: array index %" PRId64 " is out of range (length %zu)",
                     position.as.integer, array.as.array->length);
    }
    else
    {
        *index = (size_t)position.as.integer;
        return 1;
    }
    return 0;
}

int minilang_array_get_length(Value value, int64_t *length)
{
    if (value.kind != V_ARRAY)
        return 0;
    *length = (int64_t)value.as.array->length;
    return 1;
}
