#include "minilang-internal.h"

#include <string.h>

Node *node(Parser *parser, const char *kind, const char *value, size_t length)
{
    if (parser->error != PARSE_OK)
    {
        return NULL;
    }

    Node *result = parser_allocate(parser, sizeof(*result));
    if (result)
    {
        *result = (Node){
            .kind = kind,
            .value = value,
            .value_length = length};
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

void print_ast(FILE *output, PCNode value)
{
    PCNode root = value;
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
