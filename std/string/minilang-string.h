#ifndef MINILANG_STRING_H
#define MINILANG_STRING_H

#include <stddef.h>
#include <stdint.h>

typedef char MINICHAR;
typedef MINICHAR *PMINICHAR;

/**
 * 
 * 
 * 
 */
typedef struct
{
    const MINICHAR *data; // 0
    size_t length;        // 8
} MINILANG_STRING;        // 16

size_t minilang_string_length(const MINILANG_STRING *s);
int minilang_string_compare(const MINILANG_STRING *a, const MINILANG_STRING *b);
void minilang_string_concat(const MINILANG_STRING *a, const MINILANG_STRING *b, char *output);
void minilang_string_reverse(const MINILANG_STRING *s, char *output);
int64_t minilang_string_find_last(const MINILANG_STRING *s, uint32_t codepoint);

#endif // MINILANG_STRING_H