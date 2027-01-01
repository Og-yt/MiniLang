#include "minilang-internal.h"

#include <stdint.h>
#include <string.h>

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

        char *value = parser_allocate(parser, length ? length : 1);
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

        Node *result = node(parser, "variable", token->text, token->length);
        while (parser->error == PARSE_OK && (at(parser, ".") || at(parser, "[")))
        {
            if (at(parser, "."))
            {
                parser->position++;
                Token *field = identifier(parser);
                if (!field)
                {
                    return NULL;
                }
                int is_call = at(parser, "(");
                Node *member = node(parser, is_call ? "methodCall" : "member",
                                    field->text, field->length);
                add_child(member, result);
                if (is_call)
                {
                    parser->position++;

                    if (!at(parser, ")"))
                    {
                        add_child(member, expression(parser));

                        while (parser->error == PARSE_OK && at(parser, ","))
                        {
                            parser->position++;
                            add_child(member, expression(parser));
                        }
                    }

                    if (!consume(parser, ")"))
                    {
                        return NULL;
                    }
                }

                result = member;
            }
            else
            {
                parser->position++;

                Node *index = node(parser, "index", NULL, 0);
                add_child(index, result);
                add_child(index, expression(parser));

                if (!consume(parser, "]"))
                {
                    return NULL;
                }

                result = index;
            }
        }

        if (at(parser, "++") || at(parser, "--"))
        {
            const char *op = at(parser, "++") ? "PostIncrement" : "PostDecrement";
            parser->position++;

            Node *postfix = node(parser, "unary", op, strlen(op));
            add_child(postfix, result);
            
            return postfix;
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

    if (at(parser, "!") || at(parser, "-") || at(parser, "++") || at(parser, "--"))
    {
        if (!parser_enter_nesting(parser))
        {
            return NULL;
        }

        const char *op = at(parser, "!") ? "Not" :
                         at(parser, "-") ? "Negate" :
                         at(parser, "++") ? "PreIncrement" : "PreDecrement";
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
    if (!parser_enter_nesting(parser))
    {
        return NULL;
    }

    Node *result = binary(parser, 0);

    parser->depth--;
    return result;
}

