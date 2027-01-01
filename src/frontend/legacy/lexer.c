#include "minilang-internal.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/**
 * 
 * 
 * 
 */
typedef struct
{
    uint32_t first; // 0
    uint32_t last;  // 4
} UnicodeRange;     // 8

#include "unicode_categories.h"

static int in_ranges(uint32_t codepoint, const UnicodeRange *ranges, size_t count)
{
    size_t low = 0, high = count;
    while (low < high)
    {
        size_t mid = low + (high - low) / 2;
        if (codepoint < ranges[mid].first)
        {
            high = mid;
        }
        else if (codepoint > ranges[mid].last)
        {
            low = mid + 1;
        }
        else
        {
            return 1;
        }
    }

    return 0;
}

static int is_letter(uint32_t codepoint)
{
    return in_ranges(codepoint, unicode_letters, sizeof(unicode_letters) / sizeof(unicode_letters[0]));
}

static int is_number(uint32_t codepoint)
{
    return in_ranges(codepoint, unicode_numbers, sizeof(unicode_numbers) / sizeof(unicode_numbers[0]));
}

static int is_space(uint32_t c)
{
    return (c >= 0x09 && c <= 0x0d) || c == 0x20 || c == 0xa0 || c == 0x1680 ||
           (c >= 0x2000 && c <= 0x200a) || c == 0x2028 || c == 0x2029 || c == 0x202f ||
           c == 0x205f || c == 0x3000 || c == 0xfeff;
}

static size_t decode_utf8(const char *text, size_t length, uint32_t *codepoint)
{
    const unsigned char *s = (const unsigned char *)text;
    if (!length)
    {
        return 0;
    }

    if (s[0] < 0x80)
    {
        *codepoint = s[0];
        return 1;
    }

    size_t count;
    uint32_t value;
    if (s[0] >= 0xc2 && s[0] <= 0xdf)
    {
        count = 2;
        value = s[0] & 0x1f;
    }
    else if (s[0] >= 0xe0 && s[0] <= 0xef)
    {
        count = 3;
        value = s[0] & 0x0f;
    }
    else if (s[0] >= 0xf0 && s[0] <= 0xf4)
    {
        count = 4;
        value = s[0] & 0x07;
    }
    else
    {
        return 0;
    }

    if (length < count)
    {
        return 0;
    }

    for (size_t i = 1; i < count; i++)
    {
        if ((s[i] & 0xc0) != 0x80)
        {
            return 0;
        }

        value = (value << 6) | (s[i] & 0x3f);
    }
    if ((count == 3 && value < 0x800) || (count == 4 && value < 0x10000) || (value >= 0xd800 && value <= 0xdfff) || value > 0x10ffff)
    {
        return 0;
    }

    *codepoint = value;

    return count;
}

static int push_token(Parser *parser, Token token)
{
    if (parser->count == parser->capacity)
    {
        size_t capacity = parser->capacity ? parser->capacity * 2 : 32;
        if (capacity < parser->capacity || capacity > SIZE_MAX / sizeof(Token))
        {
            parser->error = PARSE_MEMORY;
            return 0;
        }
        size_t growth = (capacity - parser->capacity) * sizeof(Token);
        if (growth > parser->memory_limit - parser->memory_used)
        {
            parser->error = PARSE_MEMORY_LIMIT;
            return 0;
        }

        Token *tokens = realloc(parser->tokens, capacity * sizeof(Token));
        if (!tokens)
        {
            parser->error = PARSE_MEMORY;
            return 0;
        }

        parser->tokens = tokens;
        parser->capacity = capacity;
        parser->memory_used += growth;
    }

    parser->tokens[parser->count++] = token;
    return 1;
}

size_t minilang_lexer_decode_utf8(const char *text, size_t length, uint32_t *codepoint)
{
    return decode_utf8(text, length, codepoint);
}

int minilang_lexer_is_letter(uint32_t codepoint)
{
    return is_letter(codepoint);
}

int minilang_lexer_is_number(uint32_t codepoint)
{
    return is_number(codepoint);
}

int minilang_lexer_is_space(uint32_t codepoint)
{
    return is_space(codepoint);
}

int minilang_lexer_push_token(Parser *parser, const Token *token)
{
    return push_token(parser, *token);
}

int parser_tokenize(Parser *parser, const char *source, size_t length)
{
    size_t pos = 0;
    while (pos < length)
    {
        uint32_t c;
        size_t width = decode_utf8(source + pos, length - pos, &c);
        if (!width)
        {
            goto syntax;
        }

        if (is_space(c))
        {
            pos += width;
            continue;
        }

        if (c == '/' && pos + 1 < length && source[pos + 1] == '/')
        {
            pos += 2;

            while (pos < length && source[pos] != '\n' && source[pos] != '\r')
            {
                width = decode_utf8(source + pos, length - pos, &c);

                if (!width)
                {
                    goto syntax;
                }

                pos += width;
            }

            continue;
        }

        if (c == '/' && pos + 1 < length && source[pos + 1] == '*')
        {
            pos += 2;
            int closed = 0;

            while (pos < length)
            {
                width = decode_utf8(source + pos, length - pos, &c);
                if (!width)
                {
                    goto syntax;
                }

                if (c == '*' && pos + 1 < length && source[pos + 1] == '/')
                {
                    pos += 2;
                    closed = 1;

                    break;
                }

                pos += width;
            }

            if (!closed)
            {
                goto syntax;
            }

            continue;
        }

        size_t start = pos;
        Token token = {0};

        if (c == '_' || is_letter(c))
        {
            pos += width;
            while (pos < length)
            {
                width = decode_utf8(source + pos, length - pos, &c);
                if (!width)
                {
                    goto syntax;
                }

                if (c != '_' && !is_letter(c) && !is_number(c))
                {
                    break;
                }

                pos += width;
            }

            token.kind = TOKEN_IDENTIFIER;
        }
        else if (c >= '0' && c <= '9')
        {
            do
            {
                pos++;
            } while (pos < length && source[pos] >= '0' && source[pos] <= '9');

            token.kind = TOKEN_INTEGER;
            if (pos + 1 < length && source[pos] == '.' && source[pos + 1] >= '0' && source[pos + 1] <= '9')
            {
                pos++;
                do
                {
                    pos++;
                } while (pos < length && source[pos] >= '0' && source[pos] <= '9');

                token.kind = TOKEN_DOUBLE;
            }
        }
        else if (c == '"')
        {
            pos++;
            size_t scan = pos, required = 0;
            int closed = 0;
            while (scan < length)
            {
                width = decode_utf8(source + scan, length - scan, &c);
                if (!width || c == '\n' || c == '\r')
                {
                    goto syntax;
                }

                if (c == '"')
                {
                    closed = 1;
                    break;
                }

                if (c == '\\')
                {
                    if (++scan >= length || !strchr("\"\\nrt0", source[scan]) || source[scan] == '\0')
                    {
                        goto syntax;
                    }

                    scan++;
                    required++;
                }
                else
                {
                    scan += width;
                    required += width;
                }
            }
            if (!closed)
            {
                goto syntax;
            }

            char *value = parser_allocate(parser, required ? required : 1);
            if (!value)
            {
                return 0;
            }

            size_t used = 0;
            while (pos < scan)
            {
                width = decode_utf8(source + pos, length - pos, &c);
                if (c == '\\')
                {
                    pos++;
                    switch (source[pos++])
                    {
                    case '"':
                        value[used++] = '"';
                        break;
                    case '\\':
                        value[used++] = '\\';
                        break;
                    case 'n':
                        value[used++] = '\n';
                        break;
                    case 'r':
                        value[used++] = '\r';
                        break;
                    case 't':
                        value[used++] = '\t';
                        break;
                    case '0':
                        value[used++] = '\0';
                        break;
                    default:
                        goto syntax;
                    }
                }
                else
                {
                    memcpy(value + used, source + pos, width);
                    used += width;
                    pos += width;
                }
            }

            pos++;

            token.kind = TOKEN_STRING;
            token.value = value;
            token.value_length = used;
        }
        else
        {
            const char *symbols = "+-*/=!<>(){}[],;:.";
            if (pos + 1 < length &&
                ((c == '=' && source[pos + 1] == '=') || (c == '!' && source[pos + 1] == '=') ||
                 (c == '<' && source[pos + 1] == '=') || (c == '>' && source[pos + 1] == '=') ||
                 (c == '&' && source[pos + 1] == '&') || (c == '|' && source[pos + 1] == '|') ||
                 (c == '-' && source[pos + 1] == '>') || (c == '+' && source[pos + 1] == '+') ||
                 (c == '-' && source[pos + 1] == '-')))
            {
                pos += 2;
            }
            else if (c != 0 && c < 128 && strchr(symbols, (int)c))
            {
                pos++;
            }
            else
            {
                goto syntax;
            }

            token.kind = TOKEN_SYMBOL;
        }

        token.text = source + start;
        token.length = pos - start;

        if (!push_token(parser, token))
        {
            return 0;
        }
    }

    return push_token(parser, (Token){.kind = TOKEN_EOF, .text = source + length});

syntax:
    parser->error = PARSE_SYNTAX;
    return 0;
}

Token *peek(Parser *parser, size_t offset)
{
    if (parser->position >= parser->count)
    {
        return &parser->tokens[parser->count - 1];
    }

    size_t remaining = parser->count - 1 - parser->position;
    return &parser->tokens[parser->position + (offset < remaining ? offset : remaining)];
}

int token_is(const Token *token, const char *text)
{
    size_t length = strlen(text);
    return token->length == length && memcmp(token->text, text, length) == 0;
}

int at(Parser *parser, const char *text)
{
    return token_is(peek(parser, 0), text);
}

int consume(Parser *parser, const char *text)
{
    if (parser->error != PARSE_OK)
    {
        return 0;
    }

    if (!at(parser, text))
    {
        if (parser->error == PARSE_OK)
        {
            parser->error = PARSE_SYNTAX;
        }

        return 0;
    }

    parser->position++;
    return 1;
}

Token *identifier(Parser *parser)
{
    if (parser->error != PARSE_OK)
    {
        return NULL;
    }

    Token *token = peek(parser, 0);
    if (token->kind != TOKEN_IDENTIFIER)
    {
        if (parser->error == PARSE_OK)
        {
            parser->error = PARSE_SYNTAX;
        }

        return NULL;
    }

    parser->position++;
    return token;
}

