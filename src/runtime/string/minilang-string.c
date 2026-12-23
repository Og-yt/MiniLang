#include "minilang-string.h"

#include <string.h>

size_t minilang_string_length(const MINILANG_STRING *s)
{
    const char *end = memchr(s->data, '\0', s->length);
    return end ? (size_t)(end - s->data) : s->length;
}

int minilang_string_compare(const MINILANG_STRING *a, const MINILANG_STRING *b)
{
    size_t left = minilang_string_length(a);
    size_t right = minilang_string_length(b);
    size_t common = left < right ? left : right;

    int result = memcmp(a->data, b->data, common);

    if (result != 0)
    {
        return result < 0 ? -1 : 1;
    }
    
    return (left > right) - (left < right);
}