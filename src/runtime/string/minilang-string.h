#ifndef MINILANG_STRING_H
#define MINILANG_STRING_H

#include <stddef.h>

typedef char MINICHAR;
typedef MINICHAR *PMINICHAR;

typedef struct
{
    const MINICHAR *data;
    size_t length;
} MINILANG_STRING;

size_t minilang_string_length(const MINILANG_STRING *s);
int minilang_string_compare(const MINILANG_STRING *a, const MINILANG_STRING *b);

#endif // MINILANG_STRING_H