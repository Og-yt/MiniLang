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

void minilang_string_concat(const MINILANG_STRING *a, const MINILANG_STRING *b, char *output)
{
    memcpy(output, a->data, a->length);
    memcpy(output + a->length, b->data, b->length);
}

void minilang_string_reverse(const MINILANG_STRING *s, char *output)
{
    size_t end = s->length;
    size_t target = 0;
    while (end)
    {
        size_t start = end - 1;
        while (start && ((unsigned char)s->data[start] & 0xc0) == 0x80)
            start--;
        memcpy(output + target, s->data + start, end - start);
        target += end - start;
        end = start;
    }
}

static size_t utf8_width(unsigned char c)
{
    if (c < 0x80)
        return 1;
    if (c < 0xe0)
        return 2;
    if (c < 0xf0)
        return 3;
    return 4;
}

static uint32_t utf8_codepoint(const unsigned char *text, size_t width)
{
    uint32_t value = width == 1 ? text[0] : text[0] & (0x7fu >> width);
    for (size_t i = 1; i < width; i++)
        value = (value << 6) | (text[i] & 0x3f);
    return value;
}

int64_t minilang_string_find_last(const MINILANG_STRING *s, uint32_t codepoint)
{
    size_t length = minilang_string_length(s);
    int64_t last = codepoint == 0 ? (int64_t)length : -1;
    for (size_t i = 0; i < length;)
    {
        size_t width = utf8_width((unsigned char)s->data[i]);
        if (utf8_codepoint((const unsigned char *)s->data + i, width) == codepoint)
            last = (int64_t)i;
        i += width;
    }
    return last;
}