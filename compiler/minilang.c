#include "minilang.h"
#include "minilang-internal.h"

#include "string/minilang-string.h"

#include <stdint.h>
#include <stdlib.h>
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

typedef struct
{
    uint32_t first;
    uint32_t last;
} UnicodeRange;

#include "unicode_categories.h"

static int enter_nesting(Parser *parser)
{
    if (parser->error != PARSE_OK)
    {
        return 0;
    }

    if (parser->depth >= 256)
    {
        parser->error = PARSE_DEPTH;
        return 0;
    }

    parser->depth++;
    return 1;
}

static void *allocate(Parser *parser, size_t size)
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

static void destroy_parser(Parser *parser)
{
    free(parser->tokens);
    while (parser->allocations)
    {
        Allocation *next = parser->allocations->next;
        free(parser->allocations);

        parser->allocations = next;
    }
}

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

static int tokenize(Parser *parser, const char *source, size_t length)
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

            char *value = allocate(parser, required ? required : 1);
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
            const char *symbols = "+-*/=!<>(){}[],;:";
            if (pos + 1 < length &&
                ((c == '=' && source[pos + 1] == '=') || (c == '!' && source[pos + 1] == '=') ||
                 (c == '<' && source[pos + 1] == '=') || (c == '>' && source[pos + 1] == '=') ||
                 (c == '&' && source[pos + 1] == '&') || (c == '|' && source[pos + 1] == '|') ||
                 (c == '-' && source[pos + 1] == '>')))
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

Node *node(Parser *parser, const char *kind, const char *value, size_t length)
{
    if (parser->error != PARSE_OK)
    {
        return NULL;
    }

    Node *result = allocate(parser, sizeof(*result));
    if (result)
    {
        *result = (Node){.kind = kind, .value = value, .value_length = length};
    }

    return result;
}

void add_child(Node *parent, Node *child)
{
    if (!parent || !child)
    {
        return;
    }

    if (parent->last)
    {
        parent->last->next = child;
    }
    else
    {
        parent->first = child;
    }

    parent->last = child;
    child->parent = parent;
}

Node *expression(Parser *parser);
static Node *statement(Parser *parser);

static Node *atom(Parser *parser)
{
    if (parser->error != PARSE_OK)
    {
        return NULL;
    }

    Token *token = peek(parser, 0);
    if (token->kind == TOKEN_INTEGER || token->kind == TOKEN_DOUBLE)
    {
        parser->position++;
        return node(parser, token->kind == TOKEN_INTEGER ? "integer" : "double", token->text, token->length);
    }

    if (token->kind == TOKEN_STRING)
    {
        size_t start = parser->position, length = 0;
        while (peek(parser, 0)->kind == TOKEN_STRING)
        {
            Token *part = peek(parser, 0);
            if (part->value_length > SIZE_MAX - length)
            {
                parser->error = PARSE_MEMORY;
                return NULL;
            }

            length += part->value_length;
            parser->position++;
        }

        char *value = allocate(parser, length ? length : 1);
        if (!value)
        {
            return NULL;
        }

        size_t offset = 0;
        for (size_t i = start; i < parser->position; i++)
        {
            Token *part = &parser->tokens[i];
            memcpy(value + offset, part->value, part->value_length);

            offset += part->value_length;
        }

        return node(parser, "string", value, length);
    }

    if (at(parser, "true") || at(parser, "false"))
    {
        parser->position++;
        return node(parser, "boolean", token->text, token->length);
    }

    if (token->kind == TOKEN_IDENTIFIER)
    {
        if (at(parser, "func") && token_is(peek(parser, 1), "("))
        {
            return function_expression(parser);
        }

        parser->position++;

        const char *kind = NULL;
        int arguments = 0;
        if (token_is(token, "len"))
        {
            kind = "length";
            arguments = 1;
        }
        else if (token_is(token, "strlen"))
        {
            kind = "stringLength";
            arguments = 1;
        }
        else if (token_is(token, "strrev"))
        {
            kind = "stringReverse";
            arguments = 1;
        }
        else if (token_is(token, "strcmp"))
        {
            kind = "stringCompare";
            arguments = 2;
        }
        else if (token_is(token, "strcat"))
        {
            kind = "stringConcat";
            arguments = 2;
        }
        else if (token_is(token, "strrchr"))
        {
            kind = "stringReverseCharacter";
            arguments = 2;
        }

        if (kind)
        {
            Node *result = node(parser, kind, NULL, 0);
            if (!consume(parser, "("))
            {
                return NULL;
            }

            add_child(result, expression(parser));
            if (arguments == 2)
            {
                if (!consume(parser, ","))
                {
                    return NULL;
                }

                add_child(result, expression(parser));
            }

            if (!consume(parser, ")"))
            {
                return NULL;
            }

            return result;
        }

        if (at(parser, "("))
        {
            return function_call(parser, token);
        }

        Node *variable = node(parser, "variable", token->text, token->length);
        if (!at(parser, "["))
        {
            return variable;
        }

        parser->position++;

        Node *result = node(parser, "index", NULL, 0);
        add_child(result, variable);
        add_child(result, expression(parser));

        if (!consume(parser, "]"))
        {
            return NULL;
        }

        return result;
    }

    if (at(parser, "("))
    {
        parser->position++;

        Node *result = expression(parser);
        if (!consume(parser, ")"))
        {
            return NULL;
        }

        return result;
    }

    parser->error = PARSE_SYNTAX;
    return NULL;
}

static Node *unary(Parser *parser)
{
    if (parser->error != PARSE_OK)
    {
        return NULL;
    }

    if (at(parser, "!") || at(parser, "-"))
    {
        if (!enter_nesting(parser))
        {
            return NULL;
        }

        const char *op = at(parser, "!") ? "Not" : "Negate";
        parser->position++;

        Node *result = node(parser, "unary", op, strlen(op));
        add_child(result, unary(parser));

        parser->depth--;

        return result;
    }

    return atom(parser);
}

static const char *binary_operator(Parser *parser, int level)
{
    static const char *symbols[][7] = {{"||", NULL},
                                       {"&&", NULL},
                                       {"==", "!=", "<", "<=", ">", ">=", NULL},
                                       {"+", "-", NULL},
                                       {"*", "/", NULL}};

    static const char *names[][6] = {
        {"Or"},
        {"And"},
        {"Equal", "NotEqual", "Less", "LessEqual", "Greater", "GreaterEqual"},
        {"Add", "Subtract"},
        {"Multiply", "Divide"}};

    for (size_t i = 0; symbols[level][i]; i++)
    {
        if (at(parser, symbols[level][i]))
        {
            return names[level][i];
        }
    }

    return NULL;
}

static Node *binary(Parser *parser, int level)
{
    if (parser->error != PARSE_OK)
    {
        return NULL;
    }

    if (level == 5)
    {
        return unary(parser);
    }

    Node *left = binary(parser, level + 1);
    const char *op;
    while (parser->error == PARSE_OK && (op = binary_operator(parser, level)) != NULL)
    {
        parser->position++;

        Node *right = binary(parser, level + 1);
        Node *result = node(parser, "binary", op, strlen(op));

        add_child(result, left);
        add_child(result, right);

        left = result;
    }

    return left;
}

Node *expression(Parser *parser)
{
    if (!enter_nesting(parser))
    {
        return NULL;
    }

    Node *result = binary(parser, 0);

    parser->depth--;
    return result;
}

Node *block(Parser *parser)
{
    if (!consume(parser, "{"))
    {
        return NULL;
    }

    Node *result = node(parser, "block", NULL, 0);
    while (parser->error == PARSE_OK && !at(parser, "}"))
    {
        if (peek(parser, 0)->kind == TOKEN_EOF)
        {
            parser->error = PARSE_SYNTAX;
            return NULL;
        }

        add_child(result, statement(parser));
    }

    if (!consume(parser, "}"))
    {
        return NULL;
    }

    return result;
}

static Node *declaration(Parser *parser)
{
    if (parser->error != PARSE_OK)
    {
        return NULL;
    }

    parser->position++;

    Token *name = identifier(parser);
    if (!name || !consume(parser, "="))
    {
        return NULL;
    }

    Node *result = node(parser, "declare", name->text, name->length);
    add_child(result, expression(parser));
    if (!consume(parser, ";"))
    {
        return NULL;
    }

    return result;
}

static Node *array_declaration(Parser *parser)
{
    if (!consume(parser, "Array") || !consume(parser, "<"))
    {
        return NULL;
    }

    Token *type = identifier(parser);
    if (!type)
    {
        return NULL;
    }

    if (!token_is(type, "int") && !token_is(type, "double") && !token_is(type, "string"))
    {
        parser->error = PARSE_SYNTAX;
        return NULL;
    }

    if (!consume(parser, ">"))
    {
        return NULL;
    }

    Token *name = identifier(parser);
    if (!name || !consume(parser, "=") || !consume(parser, "["))
    {
        return NULL;
    }

    Node *result = node(parser, "arrayDeclare", name->text, name->length);
    if (!at(parser, "]"))
    {
        add_child(result, expression(parser));
        while (parser->error == PARSE_OK && at(parser, ","))
        {
            parser->position++;
            add_child(result, expression(parser));
        }
    }

    if (!consume(parser, "]") || !consume(parser, ";"))
    {
        return NULL;
    }

    return result;
}

static Node *assignment(Parser *parser, int semicolon)
{
    Token *name = identifier(parser);
    if (!name)
    {
        return NULL;
    }

    int indexed = at(parser, "[");

    Node *result = node(parser, indexed ? "arrayAssign" : "assign", name->text, name->length);
    if (indexed)
    {
        parser->position++;

        add_child(result, expression(parser));
        if (!consume(parser, "]"))
        {
            return NULL;
        }
    }

    if (!consume(parser, "="))
    {
        return NULL;
    }

    add_child(result, expression(parser));
    if (semicolon && !consume(parser, ";"))
    {
        return NULL;
    }

    return result;
}

static Node *while_statement(Parser *parser)
{
    parser->position++;

    Node *result = node(parser, "while", NULL, 0);
    if (!consume(parser, "("))
    {
        goto invalid;
    }

    add_child(result, expression(parser));
    if (!consume(parser, ")") || !at(parser, "{"))
    {
        goto invalid;
    }

    parser->position++;

    Node *body = node(parser, "block", NULL, 0);
    while (parser->error == PARSE_OK && !at(parser, "}"))
    {
        if (peek(parser, 0)->kind == TOKEN_EOF)
        {
            goto invalid;
        }

        add_child(body, statement(parser));
    }

    if (parser->error != PARSE_OK)
    {
        return NULL;
    }

    parser->position++;
    add_child(result, body);

    return result;

invalid:
    if (parser->error == PARSE_OK || parser->error == PARSE_SYNTAX)
    {
        parser->error = PARSE_WHILE;
    }

    return NULL;
}

static Node *statement_inner(Parser *parser)
{
    if (parser->error != PARSE_OK)
    {
        return NULL;
    }

    if (at(parser, "return") && !token_is(peek(parser, 1), "="))
    {
        return return_statement(parser);
    }

    if (at(parser, "let") || at(parser, "int") || at(parser, "string") || at(parser, "double"))
    {
        return declaration(parser);
    }

    if (at(parser, "Array") && token_is(peek(parser, 1), "<"))
    {
        return array_declaration(parser);
    }

    if (at(parser, "print"))
    {
        parser->position++;

        Node *result = node(parser, "print", NULL, 0);
        if (!consume(parser, "("))
        {
            return NULL;
        }

        add_child(result, expression(parser));
        if (!consume(parser, ")") || !consume(parser, ";"))
        {
            return NULL;
        }

        return result;
    }

    if (at(parser, "if"))
    {
        parser->position++;

        Node *result = node(parser, "if", NULL, 0);
        if (!consume(parser, "("))
        {
            return NULL;
        }

        add_child(result, expression(parser));
        if (!consume(parser, ")"))
        {
            return NULL;
        }

        add_child(result, block(parser));
        if (at(parser, "else"))
        {
            parser->position++;
            add_child(result, block(parser));
        }
        else
        {
            add_child(result, node(parser, "block", NULL, 0));
        }

        return result;
    }

    if (at(parser, "while") && !token_is(peek(parser, 1), "="))
    {
        return while_statement(parser);
    }

    if (at(parser, "for"))
    {
        parser->position++;

        Node *result = node(parser, "for", NULL, 0);
        if (!consume(parser, "("))
        {
            return NULL;
        }

        if (at(parser, "Array") && token_is(peek(parser, 1), "<"))
        {
            add_child(result, array_declaration(parser));
        }
        else
        {
            add_child(result, declaration(parser));
        }

        add_child(result, expression(parser));
        if (!consume(parser, ";"))
        {
            return NULL;
        }

        add_child(result, assignment(parser, 0));
        if (!consume(parser, ")"))
        {
            return NULL;
        }

        add_child(result, block(parser));

        return result;
    }

    return assignment(parser, 1);
}

static Node *statement(Parser *parser)
{
    if (!enter_nesting(parser))
    {
        return NULL;
    }

    Node *result = statement_inner(parser);
    parser->depth--;

    return result;
}

static Node *program(Parser *parser)
{
    Node *result = node(parser, "program", NULL, 0);
    while (parser->error == PARSE_OK && at(parser, "import"))
    {
        parser->position++;

        Token *module = peek(parser, 0);
        if (module->kind != TOKEN_STRING)
        {
            parser->error = PARSE_SYNTAX;
            return NULL;
        }

        parser->position++;

        add_child(result, node(parser, "import", module->value, module->value_length));
        if (at(parser, ";"))
        {
            parser->position++;
        }
    }

    while (parser->error == PARSE_OK && peek(parser, 0)->kind != TOKEN_EOF)
    {
        add_child(result, statement(parser));
    }

    return result;
}

static void print_json_string(FILE *output, const char *text, size_t length)
{
    fputc('"', output);
    for (size_t i = 0; i < length; i++)
    {
        unsigned char c = (unsigned char)text[i];
        if (c == '"' || c == '\\')
        {
            fputc('\\', output);
            fputc(c, output);
        }
        else if (c < 0x20)
        {
            fprintf(output, "\\u%04x", (unsigned)c);
        }
        else
        {
            fputc(c, output);
        }
    }

    fputc('"', output);
}

static void print_node(FILE *output, const Node *value)
{
    const Node *root = value;
    for (;;)
    {
        fputs("{\"kind\":", output);

        print_json_string(output, value->kind, strlen(value->kind));
        if (value->value)
        {
            fputs(",\"value\":", output);
            print_json_string(output, value->value, value->value_length);
        }

        fputs(",\"children\":[", output);
        if (value->first)
        {
            value = value->first;
            continue;
        }

        fputs("]}", output);
        while (value != root && !value->next)
        {
            value = value->parent;
            fputs("]}", output);
        }

        if (value == root)
        {
            break;
        }

        fputc(',', output);
        value = value->next;
    }
}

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
    if (tokenize(&parser, source, length))
    {
        root = program(&parser);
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
            print_node(output, root);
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

    destroy_parser(&parser);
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
