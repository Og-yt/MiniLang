#include "minilang-internal.h"

#include <string.h>

static Token *function_type(Parser *parser)
{
    Token *type = identifier(parser);
    if (type && !token_is(type, "int") && !token_is(type, "string") && !token_is(type, "double"))
    {
        parser->error = PARSE_SYNTAX;
        return NULL;
    }
    return type;
}

Node *function_expression(Parser *parser)
{
    if (!consume(parser, "func") || !consume(parser, "("))
    {
        return NULL;
    }

    Node *result = node(parser, "function", NULL, 0);
    Node *parameters = node(parser, "parameters", NULL, 0);

    if (!at(parser, ")"))
    {
        do
        {
            Token *type = function_type(parser);

            if (!type || !consume(parser, ":"))
            {
                return NULL;
            }

            Token *name = identifier(parser);
            if (!name)
            {
                return NULL;
            }

            for (Node *previous = parameters ? parameters->first : NULL; previous; previous = previous->next)
            {
                if (previous->value_length == name->length && memcmp(previous->value, name->text, name->length) == 0)
                {
                    parser->error = PARSE_SYNTAX;
                    return NULL;
                }
            }

            Node *parameter = node(parser, "parameter", name->text, name->length);

            add_child(parameter, node(parser, "type", type->text, type->length));
            add_child(parameters, parameter);
            if (!at(parser, ","))
            {
                break;
            }

            parser->position++;
        } while (parser->error == PARSE_OK);
    }

    if (!consume(parser, ")") || !consume(parser, "->"))
    {
        return NULL;
    }

    Token *return_type = function_type(parser);
    if (!return_type)
    {
        return NULL;
    }

    add_child(result, parameters);
    add_child(result, node(parser, "type", return_type->text, return_type->length));

    parser->function_depth++;

    Node *body = block(parser);

    parser->function_depth--;

    add_child(result, body);

    return parser->error == PARSE_OK ? result : NULL;
}

Node *function_call(Parser *parser, const Token *name)
{
    if (!consume(parser, "("))
    {
        return NULL;
    }

    Node *result = node(parser, "call", name->text, name->length);
    if (!at(parser, ")"))
    {
        add_child(result, expression(parser));
        while (parser->error == PARSE_OK && at(parser, ","))
        {
            parser->position++;
            add_child(result, expression(parser));
        }
    }

    if (!consume(parser, ")"))
    {
        return NULL;
    }

    return result;
}

Node *return_statement(Parser *parser)
{
    if (!parser->function_depth)
    {
        parser->error = PARSE_SYNTAX;
        return NULL;
    }
    parser->position++;
    Node *result = node(parser, "return", NULL, 0);

    add_child(result, expression(parser));
    if (!consume(parser, ";"))
    {
        return NULL;
    }

    return result;
}