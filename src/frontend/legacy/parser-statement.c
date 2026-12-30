#include "minilang-internal.h"
#include <string.h>

static Node *statement(Parser *parser);

static int class_fields(Parser *parser, Node *fields, int is_private)
{
    if (!consume(parser, "initialize") || !consume(parser, "{"))
    {
        return 0;
    }

    while (parser->error == PARSE_OK && !at(parser, "}"))
    {
        Token *type = identifier(parser);
        Token *field_name = type ? identifier(parser) : NULL;
        if (!type || !field_name || !consume(parser, ";"))
        {
            return 0;
        }

        Node *field = node(parser, "field", field_name->text, field_name->length);
        add_child(field, node(parser, "type", type->text, type->length));
        if (is_private)
        {
            add_child(field, node(parser, "private", NULL, 0));
        }
        add_child(fields, field);
    }
    return consume(parser, "}");
}

static Node *class_declaration(Parser *parser)
{
    parser->position++;
    Token *name = identifier(parser);
    if (!name || !consume(parser, "{"))
    {
        return NULL;
    }

    Node *result = node(parser, "class", name->text, name->length);
    Node *fields = node(parser, "struct", NULL, 0);
    add_child(result, fields);

    while (parser->error == PARSE_OK && !at(parser, "}"))
    {
        if (at(parser, "initialize"))
        {
            if (!class_fields(parser, fields, 0))
            {
                return NULL;
            }

            continue;
        }

        if (!at(parser, "private") && !at(parser, "public"))
        {
            parser->error = PARSE_SYNTAX;
            return NULL;
        }

        int is_private = at(parser, "private");
        parser->position++;
        if (!consume(parser, "{"))
        {
            return NULL;
        }

        while (parser->error == PARSE_OK && !at(parser, "}"))
        {
            if (at(parser, "initialize"))
            {
                if (!class_fields(parser, fields, is_private))
                {
                    return NULL;
                }
            }
            else if (at(parser, "let"))
            {
                parser->position++;
                Token *method_name = identifier(parser);
                if (!method_name || !consume(parser, "="))
                {
                    return NULL;
                }

                Node *method = node(parser, "method", method_name->text, method_name->length);
                add_child(method, function_expression(parser));

                if (is_private)
                {
                    add_child(method, node(parser, "private", NULL, 0));
                }

                if (!consume(parser, ";"))
                {
                    return NULL;
                }

                add_child(result, method);
            }
            else
            {
                parser->error = PARSE_SYNTAX;
                return NULL;
            }
        }

        if (!consume(parser, "}"))
        {
            return NULL;
        }
    }

    if (!consume(parser, "}"))
    {
        return NULL;
    }

    return result;
}

static Node *typedef_declaration(Parser *parser)
{
    parser->position++;
    if (!consume(parser, "struct"))
    {
        return NULL;
    }

    Token *tag = NULL;
    if (peek(parser, 0)->kind == TOKEN_IDENTIFIER && !token_is(peek(parser, 0), "int") &&
        !token_is(peek(parser, 0), "double") && !token_is(peek(parser, 0), "string") &&
        !token_is(peek(parser, 0), "bool"))
    {
        tag = identifier(parser);
    }

    if (!consume(parser, "{"))
    {
        return NULL;
    }

    Node *structure = node(parser, "struct", tag ? tag->text : NULL, tag ? tag->length : 0);
    while (parser->error == PARSE_OK && !at(parser, "}"))
    {
        Token *type = identifier(parser);
        Token *name = type ? identifier(parser) : NULL;
        if (!type || !name || !consume(parser, ";"))
        {
            return NULL;
        }

        Node *field = node(parser, "field", name->text, name->length);

        add_child(field, node(parser, "type", type->text, type->length));
        add_child(structure, field);
    }

    if (!consume(parser, "}"))
    {
        return NULL;
    }

    Token *alias = identifier(parser);
    if (!alias || !consume(parser, ";"))
    {
        return NULL;
    }

    Node *result = node(parser, "typedef", alias->text, alias->length);
    add_child(result, structure);

    return result;
}

static Node *struct_declaration(Parser *parser)
{
    Token *type = identifier(parser);
    Token *name = type ? identifier(parser) : NULL;
    if (!type || !name || !consume(parser, "="))
    {
        return NULL;
    }

    Node *initializer;
    if (at(parser, "{"))
    {
        parser->position++;
        initializer = node(parser, "structInitializer", NULL, 0);
        if (!at(parser, "}"))
        {
            add_child(initializer, expression(parser));
            while (parser->error == PARSE_OK && at(parser, ","))
            {
                parser->position++;
                add_child(initializer, expression(parser));
            }
        }
        if (!consume(parser, "}"))
        {
            return NULL;
        }
    }
    else
    {
        initializer = expression(parser);
    }
    if (!consume(parser, ";"))
        return NULL;
    Node *result = node(parser, "structDeclare", name->text, name->length);
    add_child(result, node(parser, "type", type->text, type->length));
    add_child(result, initializer);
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
    if (at(parser, "++") || at(parser, "--"))
    {
        Node *result = expression(parser);
        if (semicolon && !consume(parser, ";"))
        {
            return NULL;
        }
        return result;
    }

    Token *name = identifier(parser);
    if (!name)
    {
        return NULL;
    }

    Node *target = node(parser, "variable", name->text, name->length);
    while (parser->error == PARSE_OK && at(parser, "."))
    {
        parser->position++;
        Token *field = identifier(parser);
        if (!field)
        {
            return NULL;
        }
        Node *member = node(parser, "member", field->text, field->length);
        add_child(member, target);
        target = member;
    }
    int indexed = at(parser, "[");

    int member_target = strcmp(target->kind, "member") == 0;
    Node *result = node(parser, indexed ? "arrayAssign" :
                        member_target ? "memberAssign" : "assign", name->text, name->length);
    if (indexed)
    {
        if (member_target)
        {
            parser->error = PARSE_SYNTAX;
            return NULL;
        }
        parser->position++;

        add_child(result, expression(parser));
        if (!consume(parser, "]"))
        {
            return NULL;
        }
    }

    if (at(parser, "++") || at(parser, "--"))
    {
        const char *op = at(parser, "++") ? "PostIncrement" : "PostDecrement";
        parser->position++;
        Node *lvalue = node(parser, indexed ? "index" : "variable",
                            indexed ? NULL : name->text,
                            indexed ? 0 : name->length);
        if (indexed)
        {
            Node *variable = node(parser, "variable", name->text, name->length);
            add_child(lvalue, variable);
            Node *position = result->first;
            if (!position)
            {
                return NULL;
            }
            add_child(lvalue, position);
            result->first = NULL;
            result->last = NULL;
        }
        Node *postfix = node(parser, "unary", op, strlen(op));
        add_child(postfix, lvalue);
        if (semicolon && !consume(parser, ";"))
        {
            return NULL;
        }
        return postfix;
    }

    if (!consume(parser, "="))
    {
        return NULL;
    }

    if (member_target)
    {
        add_child(result, target);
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

    if (at(parser, "typedef"))
    {
        return typedef_declaration(parser);
    }

    if (at(parser, "class"))
    {
        return class_declaration(parser);
    }

    if (at(parser, "++") || at(parser, "--"))
    {
        Node *result = expression(parser);
        if (!consume(parser, ";"))
        {
            return NULL;
        }
        return result;
    }

    if (at(parser, "let") || at(parser, "int") || at(parser, "string") || at(parser, "double") || at(parser, "bool"))
    {
        return declaration(parser);
    }

    if (at(parser, "Array") && token_is(peek(parser, 1), "<"))
    {
        return array_declaration(parser);
    }

    if (peek(parser, 0)->kind == TOKEN_IDENTIFIER &&
        peek(parser, 1)->kind == TOKEN_IDENTIFIER && token_is(peek(parser, 2), "="))
    {
        return struct_declaration(parser);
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

    /**
     * 
     * if (condition) {
     *     if body
     * }
     * 
     */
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

    /**
     * 
     * for (initialization; condition; increment) {
     *      loop body
     * }
     * 
     */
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

    /**
     * 
     * switch (expression) {
     *     case value1 {
     *         case body
     *     };
     *     case value2 {
     *         case body
     *     };
     *     default {
     *         default body
     *     };
     * }
     * 
     */
    if (at(parser, "switch"))
    {
        parser->position++;

        Node *result = node(parser, "switch", NULL, 0);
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

        return result;
    }

    if (peek(parser, 0)->kind == TOKEN_IDENTIFIER)
    {
        size_t offset = 1;
        while (token_is(peek(parser, offset), ".") &&
               peek(parser, offset + 1)->kind == TOKEN_IDENTIFIER)
        {
            offset += 2;
            if (token_is(peek(parser, offset), "("))
            {
                Node *result = node(parser, "expressionStatement", NULL, 0);
                add_child(result, expression(parser));
                if (!consume(parser, ";"))
                {
                    return NULL;
                }
                
                return result;
            }
        }
    }

    return assignment(parser, 1);
}

static Node *statement(Parser *parser)
{
    if (!parser_enter_nesting(parser))
    {
        return NULL;
    }

    Node *result = statement_inner(parser);
    parser->depth--;

    return result;
}

Node *parser_program(Parser *parser)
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

