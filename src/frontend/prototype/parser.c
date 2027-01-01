#include "parser.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define ML_MAX_PARSE_DEPTH 256u

static const Token *peek(const PParser parser, size_t offset)
{
    size_t index;
    if (!parser->token_count)
    {
        return NULL;
    }

    index = parser->position;
    if (offset > SIZE_MAX - index)
    {
        index = parser->token_count - 1;
    }
    else
    {
        index += offset;
        if (index >= parser->token_count)
        {
            index = parser->token_count - 1;
        }
    }
    return &parser->tokens[index];
}

static void fail(PParser parser, MlParseError error)
{
    if (parser->error == ML_PARSE_OK)
    {
        parser->error = error;
        parser->error_position = parser->position;
    }
}

static int at(const PParser parser, TokenKind kind)
{
    const Token *token = peek(parser, 0);
    return token && token->kind == kind;
}

static int take(PParser parser, TokenKind kind)
{
    if (parser->error != ML_PARSE_OK)
    {
        return 0;
    }
    if (!at(parser, kind))
    {
        fail(parser, ML_PARSE_SYNTAX_ERROR);
        return 0;
    }
    parser->position++;
    return 1;
}

static int enter(PParser parser)
{
    if (parser->error != ML_PARSE_OK)
    {
        return 0;
    }
    if (parser->depth >= ML_MAX_PARSE_DEPTH)
    {
        fail(parser, ML_PARSE_DEPTH_ERROR);
        return 0;
    }
    parser->depth++;
    return 1;
}

static void leave(PParser parser)
{
    if (parser->depth)
    {
        parser->depth--;
    }
}

static MlNodeId new_node(PParser parser, MlAstKind kind, uint32_t begin, uint32_t end)
{
    MlAstArena *arena = parser->arena;
    MlAst *nodes;
    size_t capacity;

    if (parser->error != ML_PARSE_OK || !arena || arena->count >= UINT32_MAX)
    {
        if (parser->error == ML_PARSE_OK)
        {
            fail(parser, ML_PARSE_MEMORY_ERROR);
        }
        return 0;
    }
    if (arena->count == arena->capacity)
    {
        capacity = arena->capacity ? arena->capacity * 2 : 64;
        if (capacity < arena->capacity || capacity > UINT32_MAX ||
            capacity > SIZE_MAX / sizeof(*arena->nodes))
        {
            fail(parser, ML_PARSE_MEMORY_ERROR);
            return 0;
        }
        nodes = realloc(arena->nodes, capacity * sizeof(*arena->nodes));
        if (!nodes)
        {
            fail(parser, ML_PARSE_MEMORY_ERROR);
            return 0;
        }
        arena->nodes = nodes;
        arena->capacity = capacity;
    }

    MlNodeId id = (MlNodeId)(arena->count + 1);
    MlAst *node = &arena->nodes[arena->count++];
    memset(node, 0, sizeof(*node));
    node->kind = kind;
    node->begin = begin;
    node->end = end;
    return id;
}

static MlAst *node_mut(PParser parser, MlNodeId id)
{
    if (!id || !parser->arena || (size_t)id > parser->arena->count)
    {
        return NULL;
    }
    return &parser->arena->nodes[id - 1];
}

static void append_child(PParser parser, MlNodeId parent_id, MlNodeId child_id)
{
    MlAst *parent = node_mut(parser, parent_id);
    MlAst *child = node_mut(parser, child_id);
    if (!parent || !child)
    {
        if (parser->error == ML_PARSE_OK)
        {
            fail(parser, ML_PARSE_MEMORY_ERROR);
        }
        return;
    }
    if (parent->last_child)
    {
        node_mut(parser, parent->last_child)->next_sibling = child_id;
    }
    else
    {
        parent->first_child = child_id;
    }
    parent->last_child = child_id;
}

static MlNodeId token_node(PParser parser, MlAstKind kind, const Token *token)
{
    MlNodeId id = new_node(parser, kind, token->begin, token->end);
    MlAst *node = node_mut(parser, id);
    if (node)
    {
        node->text = token->text;
        node->text_length = token->length;
    }
    return id;
}

static int is_word(const Token *token, const char *word)
{
    size_t length = strlen(word);
    return token && token->text && token->kind == TOKEN_IDENTIFIER &&
           token->length == length && memcmp(token->text, word, length) == 0;
}

static MlNodeId parse_expression(PParser parser, int minimum_precedence);
static MlNodeId parse_postfix(PParser parser);
static int is_lvalue(const MlAst *node);
static MlNodeId parse_statement(PParser parser);
static MlNodeId parse_block(PParser parser);

static MlNodeId parse_type(PParser parser)
{
    const Token *start = peek(parser, 0);
    MlNodeId result;
    MlAst *node;

    if (!enter(parser))
    {
        return 0;
    }

    if (at(parser, TOKEN_IDENTIFIER))
    {
        const Token *name = peek(parser, 0);
        parser->position++;
        result = token_node(parser, ML_AST_TYPE, name);
        if (is_word(name, "Array") && at(parser, TOKEN_LESS))
        {
            parser->position++;
            append_child(parser, result, parse_type(parser));
            if (!take(parser, TOKEN_GREATER))
            {
                result = 0;
            }
            else
            {
                node = node_mut(parser, result);
                if (node)
                {
                    node->end = parser->tokens[parser->position - 1].end;
                }
            }
        }
    }
    else if (at(parser, TOKEN_LBRACKET))
    {
        parser->position++;
        if (!at(parser, TOKEN_INTEGER))
        {
            fail(parser, ML_PARSE_SYNTAX_ERROR);
            result = 0;
        }
        else
        {
            const Token *size = peek(parser, 0);
            parser->position++;
            result = new_node(parser, ML_AST_TYPE, start->begin, size->end);
            append_child(parser, result, token_node(parser, ML_AST_INTEGER, size));
            if (!take(parser, TOKEN_RBRACKET))
            {
                result = 0;
            }
            else
            {
                append_child(parser, result, parse_type(parser));
                node = node_mut(parser, result);
                if (node && parser->position)
                {
                    node->end = parser->tokens[parser->position - 1].end;
                }
            }
        }
    }
    else
    {
        fail(parser, ML_PARSE_SYNTAX_ERROR);
        result = 0;
    }

    leave(parser);
    return result;
}

static MlNodeId parse_primary(PParser parser)
{
    const Token *token = peek(parser, 0);
    MlNodeId result = 0;

    if (!enter(parser))
    {
        return 0;
    }

    switch (token->kind)
    {
    case TOKEN_IDENTIFIER:
        parser->position++;
        result = token_node(parser, ML_AST_IDENTIFIER, token);
        break;
    case TOKEN_INTEGER:
        parser->position++;
        result = token_node(parser, ML_AST_INTEGER, token);
        break;
    case TOKEN_FLOAT:
        parser->position++;
        result = token_node(parser, ML_AST_FLOAT, token);
        break;
    case TOKEN_STRING:
        parser->position++;
        result = token_node(parser, ML_AST_STRING, token);
        break;
    case TOKEN_TRUE:
    case TOKEN_FALSE:
        parser->position++;
        result = token_node(parser, ML_AST_BOOLEAN, token);
        break;
    case TOKEN_LPAREN:
        parser->position++;
        result = parse_expression(parser, 1);
        if (!take(parser, TOKEN_RPAREN))
        {
            result = 0;
        }
        break;
    default:
        fail(parser, ML_PARSE_SYNTAX_ERROR);
        break;
    }

    leave(parser);
    return result;
}

static int precedence(TokenKind kind)
{
    switch (kind)
    {
    case TOKEN_LOGICAL_OR:
        return 1;
    case TOKEN_LOGICAL_AND:
        return 2;
    case TOKEN_BIT_OR:
        return 3;
    case TOKEN_BIT_XOR:
        return 4;
    case TOKEN_BIT_AND:
        return 5;
    case TOKEN_EQUAL:
    case TOKEN_NOT_EQUAL:
        return 6;
    case TOKEN_LESS:
    case TOKEN_LESS_EQUAL:
    case TOKEN_GREATER:
    case TOKEN_GREATER_EQUAL:
        return 7;
    case TOKEN_SHIFT_LEFT:
    case TOKEN_SHIFT_RIGHT:
        return 8;
    case TOKEN_ADD:
    case TOKEN_SUB:
        return 9;
    case TOKEN_MUL:
    case TOKEN_DIV:
    case TOKEN_MOD:
        return 10;
    default:
        return 0;
    }
}

static MlOp binary_op(TokenKind kind)
{
    switch (kind)
    {
    case TOKEN_ADD: return ML_OP_ADD;
    case TOKEN_SUB: return ML_OP_SUB;
    case TOKEN_MUL: return ML_OP_MUL;
    case TOKEN_DIV: return ML_OP_DIV;
    case TOKEN_MOD: return ML_OP_MOD;
    case TOKEN_SHIFT_LEFT: return ML_OP_SHIFT_LEFT;
    case TOKEN_SHIFT_RIGHT: return ML_OP_SHIFT_RIGHT;
    case TOKEN_LESS: return ML_OP_LESS;
    case TOKEN_LESS_EQUAL: return ML_OP_LESS_EQUAL;
    case TOKEN_GREATER: return ML_OP_GREATER;
    case TOKEN_GREATER_EQUAL: return ML_OP_GREATER_EQUAL;
    case TOKEN_EQUAL: return ML_OP_EQUAL;
    case TOKEN_NOT_EQUAL: return ML_OP_NOT_EQUAL;
    case TOKEN_BIT_AND: return ML_OP_BIT_AND;
    case TOKEN_BIT_XOR: return ML_OP_BIT_XOR;
    case TOKEN_BIT_OR: return ML_OP_BIT_OR;
    case TOKEN_LOGICAL_AND: return ML_OP_LOGICAL_AND;
    case TOKEN_LOGICAL_OR: return ML_OP_LOGICAL_OR;
    default: return ML_OP_NONE;
    }
}

static MlNodeId parse_prefix(PParser parser)
{
    const Token *token = peek(parser, 0);
    MlNodeId result;
    MlAst *node;
    MlOp op;

    if (token->kind == TOKEN_SUB || token->kind == TOKEN_NOT ||
        token->kind == TOKEN_BIT_NOT || token->kind == TOKEN_SQRT ||
        token->kind == TOKEN_ABS || token->kind == TOKEN_INCREMENT ||
        token->kind == TOKEN_DECREMENT)
    {
        if (!enter(parser))
        {
            return 0;
        }
        parser->position++;
        result = new_node(parser, ML_AST_UNARY, token->begin, token->end);
        node = node_mut(parser, result);
        if (node)
        {
            switch (token->kind)
            {
            case TOKEN_SUB: op = ML_OP_NEGATE; break;
            case TOKEN_NOT: op = ML_OP_NOT; break;
            case TOKEN_BIT_NOT: op = ML_OP_BIT_NOT; break;
            case TOKEN_INCREMENT: op = ML_OP_INCREMENT; break;
            case TOKEN_DECREMENT: op = ML_OP_DECREMENT; break;
            case TOKEN_SQRT: op = ML_OP_SQRT; break;
            default: op = ML_OP_ABS; break;
            }
            node->op = op;
        }
        MlNodeId operand = parse_prefix(parser);
        append_child(parser, result, operand);
        node = node_mut(parser, result);
        const MlAst *operand_node = ml_ast_get(parser->arena, operand);
        if (node && operand_node)
        {
            node->end = operand_node->end;
        }
        leave(parser);
        return result;
    }

    return parse_postfix(parser);
}

static MlNodeId parse_postfix(PParser parser)
{
    MlNodeId left = parse_primary(parser);
    MlAst *node;

    while (parser->error == ML_PARSE_OK)
    {
        const Token *token = peek(parser, 0);

        if (token->kind == TOKEN_LPAREN)
        {
            parser->position++;
            const MlAst *left_node = ml_ast_get(parser->arena, left);
            if (!left_node)
            {
                fail(parser, ML_PARSE_SYNTAX_ERROR);
                return 0;
            }
            MlNodeId call = new_node(parser, ML_AST_CALL,
                                     left_node->begin,
                                     token->end);
            append_child(parser, call, left);
            if (!at(parser, TOKEN_RPAREN))
            {
                append_child(parser, call, parse_expression(parser, 1));
                while (parser->error == ML_PARSE_OK && at(parser, TOKEN_COMMA))
                {
                    parser->position++;
                    append_child(parser, call, parse_expression(parser, 1));
                }
            }
            if (!take(parser, TOKEN_RPAREN))
            {
                left = 0;
                break;
            }
            node = node_mut(parser, call);
            if (node)
            {
                node->end = parser->tokens[parser->position - 1].end;
            }
            left = call;
            continue;
        }
        if (token->kind == TOKEN_LBRACKET)
        {
            parser->position++;
            const MlAst *left_node = ml_ast_get(parser->arena, left);
            if (!left_node)
            {
                fail(parser, ML_PARSE_SYNTAX_ERROR);
                return 0;
            }
            MlNodeId index = new_node(parser, ML_AST_INDEX,
                                      left_node->begin,
                                      token->end);
            append_child(parser, index, left);
            append_child(parser, index, parse_expression(parser, 1));
            if (!take(parser, TOKEN_RBRACKET))
            {
                left = 0;
                break;
            }
            node = node_mut(parser, index);
            if (node)
            {
                node->end = parser->tokens[parser->position - 1].end;
            }
            left = index;
            continue;
        }
        if (token->kind == TOKEN_DOT)
        {
            parser->position++;
            if (!at(parser, TOKEN_IDENTIFIER))
            {
                fail(parser, ML_PARSE_SYNTAX_ERROR);
                left = 0;
                break;
            }
            const Token *member_name = peek(parser, 0);
            parser->position++;
            const MlAst *left_node = ml_ast_get(parser->arena, left);
            if (!left_node)
            {
                fail(parser, ML_PARSE_SYNTAX_ERROR);
                return 0;
            }
            uint32_t left_begin = left_node->begin;
            MlNodeId member = token_node(parser, ML_AST_MEMBER, member_name);
            append_child(parser, member, left);
            node = node_mut(parser, member);
            if (node)
            {
                node->begin = left_begin;
            }
            left = member;
            continue;
        }
        if (token->kind == TOKEN_INCREMENT || token->kind == TOKEN_DECREMENT)
        {
            const MlAst *left_node = ml_ast_get(parser->arena, left);
            if (!left_node || !is_lvalue(left_node))
            {
                fail(parser, ML_PARSE_SYNTAX_ERROR);
                left = 0;
                break;
            }
            parser->position++;
            MlNodeId postfix = new_node(parser, ML_AST_UNARY,
                                        left_node->begin, token->end);
            node = node_mut(parser, postfix);
            if (node)
            {
                node->op = token->kind == TOKEN_INCREMENT ?
                           ML_OP_INCREMENT : ML_OP_DECREMENT;
                node->flags = 1u;
            }
            append_child(parser, postfix, left);
            left = postfix;
            continue;
        }

        break;
    }

    return left;
}

static MlNodeId parse_expression(PParser parser, int minimum_precedence)
{
    MlNodeId left;
    MlAst *node;

    if (!enter(parser))
    {
        return 0;
    }
    left = parse_prefix(parser);

    while (parser->error == ML_PARSE_OK)
    {
        const Token *token = peek(parser, 0);
        int op_precedence = precedence(token->kind);
        if (!op_precedence || op_precedence < minimum_precedence)
        {
            break;
        }
        parser->position++;

        MlNodeId right = parse_expression(parser, op_precedence + 1);
        if (parser->error != ML_PARSE_OK || !ml_ast_get(parser->arena, left) ||
            !ml_ast_get(parser->arena, right))
        {
            left = 0;
            break;
        }
        MlNodeId binary = new_node(parser, ML_AST_BINARY,
                                   ml_ast_get(parser->arena, left)->begin,
                                   ml_ast_get(parser->arena, right)->end);
        node = node_mut(parser, binary);
        if (node)
        {
            node->op = binary_op(token->kind);
        }
        append_child(parser, binary, left);
        append_child(parser, binary, right);
        left = binary;
    }

    leave(parser);
    return left;
}

static MlNodeId parse_binding(PParser parser, int semicolon)
{
    const Token *keyword = peek(parser, 0);
    TokenKind binding_kind = keyword->kind;
    const Token *name;
    MlNodeId result;
    MlAst *node;

    if (!enter(parser))
    {
        return 0;
    }
    parser->position++;
    if (!at(parser, TOKEN_IDENTIFIER))
    {
        fail(parser, ML_PARSE_SYNTAX_ERROR);
        leave(parser);
        return 0;
    }
    name = peek(parser, 0);
    parser->position++;
    result = token_node(parser, ML_AST_BINDING, name);
    node = node_mut(parser, result);
    if (node)
    {
        node->begin = keyword->begin;
        node->flags = (binding_kind == TOKEN_LET ? 1u :
                       binding_kind == TOKEN_VAR ? 2u : 3u);
    }
    if (at(parser, TOKEN_COLON))
    {
        parser->position++;
        append_child(parser, result, parse_type(parser));
        node = node_mut(parser, result);
        if (node)
        {
            node->flags |= 4u;
        }
    }
    if (!take(parser, TOKEN_ASSIGN))
    {
        leave(parser);
        return 0;
    }
    append_child(parser, result, parse_expression(parser, 1));
    if (semicolon && !take(parser, TOKEN_SEMICOLON))
    {
        leave(parser);
        return 0;
    }
    node = node_mut(parser, result);
    if (node && parser->position)
    {
        node->end = parser->tokens[parser->position - 1].end;
    }
    leave(parser);
    return result;
}

static int is_lvalue(const MlAst *node)
{
    return node && (node->kind == ML_AST_IDENTIFIER ||
                    node->kind == ML_AST_INDEX || node->kind == ML_AST_MEMBER);
}

static MlNodeId parse_assignment_or_expression(PParser parser, int semicolon)
{
    MlNodeId left = parse_expression(parser, 1);
    MlAst *left_node = node_mut(parser, left);
    uint32_t left_begin;
    if (parser->error != ML_PARSE_OK || !left_node)
    {
        return 0;
    }
    left_begin = left_node->begin;
    if (at(parser, TOKEN_ASSIGN))
    {
        if (!is_lvalue(left_node))
        {
            fail(parser, ML_PARSE_SYNTAX_ERROR);
            return 0;
        }
        parser->position++;
        MlNodeId value = parse_expression(parser, 1);
        const MlAst *value_node = ml_ast_get(parser->arena, value);
        if (parser->error != ML_PARSE_OK || !value_node)
        {
            return 0;
        }
        MlNodeId result = new_node(parser, ML_AST_ASSIGNMENT,
                                   left_begin, value_node->end);
        append_child(parser, result, left);
        append_child(parser, result, value);
        if (semicolon && !take(parser, TOKEN_SEMICOLON))
        {
            return 0;
        }
        if (semicolon && node_mut(parser, result))
        {
            node_mut(parser, result)->end = parser->tokens[parser->position - 1].end;
        }
        return result;
    }
    if (!semicolon)
    {
        return left;
    }
    if (!take(parser, TOKEN_SEMICOLON))
    {
        return 0;
    }
    MlNodeId result = new_node(parser, ML_AST_EXPRESSION_STATEMENT,
                               left_begin,
                               parser->tokens[parser->position - 1].end);
    append_child(parser, result, left);
    return result;
}

static MlNodeId parse_array_declaration(PParser parser)
{
    const Token *start = peek(parser, 0);
    const Token *name;
    MlNodeId result;
    MlAst *node;

    parser->position++;
    if (!take(parser, TOKEN_LESS))
    {
        return 0;
    }
    MlNodeId type = parse_type(parser);
    if (!take(parser, TOKEN_GREATER) || !at(parser, TOKEN_IDENTIFIER))
    {
        fail(parser, ML_PARSE_SYNTAX_ERROR);
        return 0;
    }
    name = peek(parser, 0);
    parser->position++;
    result = token_node(parser, ML_AST_ARRAY_DECLARATION, name);
    node = node_mut(parser, result);
    if (node)
    {
        node->begin = start->begin;
    }
    append_child(parser, result, type);
    if (!take(parser, TOKEN_ASSIGN) || !take(parser, TOKEN_LBRACE))
    {
        return 0;
    }
    if (!at(parser, TOKEN_RBRACE))
    {
        append_child(parser, result, parse_expression(parser, 1));
        while (parser->error == ML_PARSE_OK && at(parser, TOKEN_COMMA))
        {
            parser->position++;
            append_child(parser, result, parse_expression(parser, 1));
        }
    }
    if (!take(parser, TOKEN_RBRACE) || !take(parser, TOKEN_SEMICOLON))
    {
        return 0;
    }
    node = node_mut(parser, result);
    if (node)
    {
        node->end = parser->tokens[parser->position - 1].end;
    }
    return result;
}

static MlNodeId parse_parameter(PParser parser)
{
    const Token *name;
    MlNodeId result;
    MlAst *node;

    if (!at(parser, TOKEN_IDENTIFIER))
    {
        fail(parser, ML_PARSE_SYNTAX_ERROR);
        return 0;
    }
    name = peek(parser, 0);
    parser->position++;
    result = token_node(parser, ML_AST_PARAMETER, name);
    if (!take(parser, TOKEN_COLON))
    {
        return 0;
    }
    append_child(parser, result, parse_type(parser));
    node = node_mut(parser, result);
    if (node && parser->position)
    {
        node->end = parser->tokens[parser->position - 1].end;
    }
    return result;
}

static MlNodeId parse_function(PParser parser)
{
    const Token *start = peek(parser, 0);
    const Token *name;
    MlNodeId result;
    MlNodeId parameters;
    MlAst *node;

    if (!enter(parser))
    {
        return 0;
    }
    parser->position++;
    if (!at(parser, TOKEN_IDENTIFIER))
    {
        fail(parser, ML_PARSE_SYNTAX_ERROR);
        leave(parser);
        return 0;
    }
    name = peek(parser, 0);
    parser->position++;
    result = token_node(parser, ML_AST_FUNCTION, name);
    node = node_mut(parser, result);
    if (node)
    {
        node->begin = start->begin;
    }
    if (!take(parser, TOKEN_LPAREN))
    {
        leave(parser);
        return 0;
    }
    parameters = new_node(parser, ML_AST_PARAMETERS, start->begin, start->end);
    if (!at(parser, TOKEN_RPAREN))
    {
        append_child(parser, parameters, parse_parameter(parser));
        while (parser->error == ML_PARSE_OK && at(parser, TOKEN_COMMA))
        {
            parser->position++;
            append_child(parser, parameters, parse_parameter(parser));
        }
    }
    if (!take(parser, TOKEN_RPAREN) || !take(parser, TOKEN_ARROW))
    {
        leave(parser);
        return 0;
    }
    append_child(parser, result, parameters);
    append_child(parser, result, parse_type(parser));
    append_child(parser, result, parse_block(parser));
    node = node_mut(parser, result);
    if (node && parser->position)
    {
        node->end = parser->tokens[parser->position - 1].end;
    }
    leave(parser);
    return result;
}

static MlNodeId parse_import(PParser parser)
{
    const Token *start = peek(parser, 0);
    const Token *path;
    MlNodeId result;
    if (!take(parser, TOKEN_IMPORT) || !at(parser, TOKEN_STRING))
    {
        fail(parser, ML_PARSE_SYNTAX_ERROR);
        return 0;
    }
    path = peek(parser, 0);
    parser->position++;
    result = token_node(parser, ML_AST_IMPORT, path);
    if (!take(parser, TOKEN_SEMICOLON))
    {
        return 0;
    }
    MlAst *node = node_mut(parser, result);
    if (node)
    {
        node->begin = start->begin;
        node->end = parser->tokens[parser->position - 1].end;
    }
    return result;
}

static MlNodeId parse_block(PParser parser)
{
    const Token *start = peek(parser, 0);
    MlNodeId result;
    if (!enter(parser))
    {
        return 0;
    }
    if (!take(parser, TOKEN_LBRACE))
    {
        leave(parser);
        return 0;
    }
    result = new_node(parser, ML_AST_BLOCK, start->begin, start->end);
    while (parser->error == ML_PARSE_OK && !at(parser, TOKEN_RBRACE))
    {
        if (at(parser, TOKEN_EOF))
        {
            fail(parser, ML_PARSE_SYNTAX_ERROR);
            break;
        }
        append_child(parser, result, parse_statement(parser));
    }
    if (!take(parser, TOKEN_RBRACE))
    {
        leave(parser);
        return 0;
    }
    MlAst *node = node_mut(parser, result);
    if (node)
    {
        node->end = parser->tokens[parser->position - 1].end;
    }
    leave(parser);
    return result;
}

static MlNodeId parse_if(PParser parser)
{
    const Token *start = peek(parser, 0);
    MlNodeId result;
    MlAst *node;

    if (!enter(parser))
    {
        return 0;
    }
    parser->position++;
    result = new_node(parser, ML_AST_IF, start->begin, start->end);
    if (!take(parser, TOKEN_LPAREN))
    {
        leave(parser);
        return 0;
    }
    append_child(parser, result, parse_expression(parser, 1));
    if (!take(parser, TOKEN_RPAREN))
    {
        leave(parser);
        return 0;
    }
    append_child(parser, result, parse_block(parser));
    if (at(parser, TOKEN_ELSE))
    {
        parser->position++;
        if (at(parser, TOKEN_IF))
        {
            append_child(parser, result, parse_if(parser));
        }
        else
        {
            append_child(parser, result, parse_block(parser));
        }
    }
    node = node_mut(parser, result);
    if (node && parser->position)
    {
        node->end = parser->tokens[parser->position - 1].end;
    }
    leave(parser);
    return result;
}

static MlNodeId parse_while(PParser parser)
{
    const Token *start = peek(parser, 0);
    MlNodeId result;
    parser->position++;
    result = new_node(parser, ML_AST_WHILE, start->begin, start->end);
    if (!take(parser, TOKEN_LPAREN))
    {
        return 0;
    }
    append_child(parser, result, parse_expression(parser, 1));
    if (!take(parser, TOKEN_RPAREN))
    {
        return 0;
    }
    append_child(parser, result, parse_block(parser));
    MlAst *node = node_mut(parser, result);
    if (node && parser->position)
    {
        node->end = parser->tokens[parser->position - 1].end;
    }
    return result;
}

static MlNodeId parse_for(PParser parser)
{
    const Token *start = peek(parser, 0);
    MlNodeId result;
    parser->position++;
    result = new_node(parser, ML_AST_FOR, start->begin, start->end);
    if (!take(parser, TOKEN_LPAREN))
    {
        return 0;
    }
    if (at(parser, TOKEN_LET) || at(parser, TOKEN_VAR) || at(parser, TOKEN_CONST))
    {
        append_child(parser, result, parse_binding(parser, 0));
    }
    else
    {
        append_child(parser, result, parse_assignment_or_expression(parser, 0));
    }
    if (!take(parser, TOKEN_SEMICOLON))
    {
        return 0;
    }
    append_child(parser, result, parse_expression(parser, 1));
    if (!take(parser, TOKEN_SEMICOLON))
    {
        return 0;
    }
    append_child(parser, result, parse_assignment_or_expression(parser, 0));
    if (!take(parser, TOKEN_RPAREN))
    {
        return 0;
    }
    append_child(parser, result, parse_block(parser));
    MlAst *node = node_mut(parser, result);
    if (node && parser->position)
    {
        node->end = parser->tokens[parser->position - 1].end;
    }
    return result;
}

static MlNodeId parse_return(PParser parser)
{
    const Token *start = peek(parser, 0);
    MlNodeId result;
    parser->position++;
    result = new_node(parser, ML_AST_RETURN, start->begin, start->end);
    if (!at(parser, TOKEN_SEMICOLON))
    {
        append_child(parser, result, parse_expression(parser, 1));
    }
    if (!take(parser, TOKEN_SEMICOLON))
    {
        return 0;
    }
    MlAst *node = node_mut(parser, result);
    if (node)
    {
        node->end = parser->tokens[parser->position - 1].end;
    }
    return result;
}

static MlNodeId parse_struct_member(PParser parser)
{
    const Token *start = peek(parser, 0);
    MlNodeId result = new_node(parser, ML_AST_STRUCT_MEMBER, start->begin, start->end);
    MlNodeId type = parse_type(parser);

    if (!at(parser, TOKEN_IDENTIFIER))
    {
        fail(parser, ML_PARSE_SYNTAX_ERROR);
        return 0;
    }

    const Token *name = peek(parser, 0);
    parser->position++;
    MlAst *member = node_mut(parser, result);
    if (member)
    {
        member->text = name->text;
        member->text_length = name->length;
    }
    append_child(parser, result, type);
    if (!take(parser, TOKEN_SEMICOLON))
    {
        return 0;
    }
    member = node_mut(parser, result);
    if (member)
    {
        member->end = parser->tokens[parser->position - 1].end;
    }
    return result;
}

static MlNodeId parse_struct_declaration(PParser parser)
{
    const Token *start = peek(parser, 0);
    MlNodeId result;
    parser->position++;
    result = new_node(parser, ML_AST_STRUCT_DECLARATION, start->begin, start->end);
    if (at(parser, TOKEN_IDENTIFIER))
    {
        const Token *name = peek(parser, 0);
        parser->position++;
        MlAst *node = node_mut(parser, result);
        if (node)
        {
            node->text = name->text;
            node->text_length = name->length;
        }
    }
    if (!take(parser, TOKEN_LBRACE))
    {
        return 0;
    }
    while (!at(parser, TOKEN_RBRACE) && !at(parser, TOKEN_EOF))
    {
        append_child(parser, result, parse_struct_member(parser));
        if (parser->error != ML_PARSE_OK)
        {
            return 0;
        }
    }
    if (!take(parser, TOKEN_RBRACE))
    {
        return 0;
    }
    MlAst *node = node_mut(parser, result);
    if (node && parser->position)
    {
        node->end = parser->tokens[parser->position - 1].end;
    }
    return result;
}

static MlNodeId parse_typedef(PParser parser)
{
    const Token *start = peek(parser, 0);
    MlNodeId result;
    MlNodeId declaration;
    MlAst *node;

    parser->position++;
    result = new_node(parser, ML_AST_TYPEDEF, start->begin, start->end);
    if (is_word(peek(parser, 0), "struct"))
    {
        declaration = parse_struct_declaration(parser);
    }
    else
    {
        declaration = parse_type(parser);
    }
    append_child(parser, result, declaration);

    if (!at(parser, TOKEN_IDENTIFIER))
    {
        fail(parser, ML_PARSE_SYNTAX_ERROR);
        return 0;
    }
    const Token *alias = peek(parser, 0);
    parser->position++;
    node = node_mut(parser, result);
    if (node)
    {
        node->text = alias->text;
        node->text_length = alias->length;
    }
    if (!take(parser, TOKEN_SEMICOLON))
    {
        return 0;
    }
    node = node_mut(parser, result);
    if (node)
    {
        node->end = parser->tokens[parser->position - 1].end;
    }
    return result;
}

static MlNodeId parse_class_initializer(PParser parser, int is_private)
{
    const Token *start = peek(parser, 0);
    parser->position++;
    MlNodeId constructor = token_node(parser, ML_AST_CONSTRUCTOR, start);
    if (node_mut(parser, constructor))
        node_mut(parser, constructor)->flags = is_private ? ML_AST_CLASS_PRIVATE : 0u;
    if (!take(parser, TOKEN_LBRACE))
    {
        return 0;
    }
    while (!at(parser, TOKEN_RBRACE) && !at(parser, TOKEN_EOF))
    {
        const Token *member_start = peek(parser, 0);
        MlNodeId type = parse_type(parser);
        if (!at(parser, TOKEN_IDENTIFIER))
        {
            fail(parser, ML_PARSE_SYNTAX_ERROR);
            return 0;
        }

        const Token *member_name = peek(parser, 0);
        parser->position++;
        MlNodeId member = token_node(parser, ML_AST_CLASS_MEMBER, member_name);
        append_child(parser, member, type);
        if (!take(parser, TOKEN_SEMICOLON))
        {
            return 0;
        }
        MlAst *member_node = node_mut(parser, member);
        if (member_node)
        {
            member_node->begin = member_start->begin;
            member_node->end = parser->tokens[parser->position - 1].end;
            member_node->flags = is_private ? ML_AST_CLASS_PRIVATE : 0u;
        }
        append_child(parser, constructor, member);
        if (parser->error != ML_PARSE_OK)
        {
            return 0;
        }
    }
    if (!take(parser, TOKEN_RBRACE))
    {
        return 0;
    }

    MlAst *constructor_node = node_mut(parser, constructor);
    if (constructor_node)
    {
        constructor_node->end = parser->tokens[parser->position - 1].end;
    }
    return constructor;
}

static MlNodeId parse_class_method(PParser parser, int is_private)
{
    const Token *start = peek(parser, 0);
    parser->position++;

    if (!at(parser, TOKEN_IDENTIFIER))
    {
        fail(parser, ML_PARSE_SYNTAX_ERROR);
        return 0;
    }

    const Token *name = peek(parser, 0);
    parser->position++;

    MlNodeId method = token_node(parser, ML_AST_METHOD, name);
    MlAst *method_node = node_mut(parser, method);
    if (method_node)
    {
        method_node->begin = start->begin;
        method_node->flags = is_private ? ML_AST_CLASS_PRIVATE : 0u;
    }

    if (!take(parser, TOKEN_ASSIGN) || !is_word(peek(parser, 0), "func"))
    {
        fail(parser, ML_PARSE_SYNTAX_ERROR);
        return 0;
    }

    parser->position++;
    if (!take(parser, TOKEN_LPAREN))
    {
        return 0;
    }

    MlNodeId parameters = new_node(parser, ML_AST_PARAMETERS, start->begin, start->end);
    while (!at(parser, TOKEN_RPAREN) && parser->error == ML_PARSE_OK)
    {
        MlNodeId type = parse_type(parser);
        if (!take(parser, TOKEN_COLON) || !at(parser, TOKEN_IDENTIFIER))
        {
            fail(parser, ML_PARSE_SYNTAX_ERROR);
            return 0;
        }

        MlNodeId parameter = token_node(parser, ML_AST_PARAMETER, peek(parser, 0));
        parser->position++;

        append_child(parser, parameter, type);
        append_child(parser, parameters, parameter);

        if (!at(parser, TOKEN_COMMA))
        {
            break;
        }

        parser->position++;
        if (at(parser, TOKEN_RPAREN))
        {
            fail(parser, ML_PARSE_SYNTAX_ERROR);
            return 0;
        }
    }

    if (!take(parser, TOKEN_RPAREN) || !take(parser, TOKEN_ARROW))
    {
        return 0;
    }

    append_child(parser, method, parameters);
    append_child(parser, method, parse_type(parser));
    append_child(parser, method, parse_block(parser));

    if (!take(parser, TOKEN_SEMICOLON))
    {
        return 0;
    }

    method_node = node_mut(parser, method);
    if (method_node)
    {
        method_node->end = parser->tokens[parser->position - 1].end;
    }

    return method;
}

static MlNodeId parse_class_declaration(PParser parser)
{
    const Token *start = peek(parser, 0);
    parser->position++;

    if (!at(parser, TOKEN_IDENTIFIER))
    {
        fail(parser, ML_PARSE_SYNTAX_ERROR);
        return 0;
    }

    MlNodeId result = token_node(parser, ML_AST_CLASS_DECLARATION, peek(parser, 0));
    parser->position++;

    if (!take(parser, TOKEN_LBRACE))
    {
        return 0;
    }

    while (parser->error == ML_PARSE_OK && !at(parser, TOKEN_RBRACE) && !at(parser, TOKEN_EOF))
    {
        if (is_word(peek(parser, 0), "initialize"))
        {
            append_child(parser, result, parse_class_initializer(parser, 0));
            continue;
        }

        int is_private = at(parser, TOKEN_PRIVATE) || is_word(peek(parser, 0), "private");
        if (!is_private && !at(parser, TOKEN_PUBLIC) && !is_word(peek(parser, 0), "public"))
        {
            fail(parser, ML_PARSE_SYNTAX_ERROR);
            return 0;
        }

        parser->position++;
        if (!take(parser, TOKEN_LBRACE))
        {
            return 0;
        }

        while (parser->error == ML_PARSE_OK && !at(parser, TOKEN_RBRACE) && !at(parser, TOKEN_EOF))
        {
            if (is_word(peek(parser, 0), "initialize"))
            {
                append_child(parser, result, parse_class_initializer(parser, is_private));
            }
            else if (at(parser, TOKEN_LET))
            {
                append_child(parser, result, parse_class_method(parser, is_private));
            }
            else
            {
                fail(parser, ML_PARSE_SYNTAX_ERROR);
            }
        }

        if (!take(parser, TOKEN_RBRACE))
        {
            return 0;
        }
    }

    if (!take(parser, TOKEN_RBRACE))
    {
        return 0;
    }

    MlAst *class_node = node_mut(parser, result);
    if (class_node)
    {
        class_node->begin = start->begin;
        class_node->end = parser->tokens[parser->position - 1].end;
    }
    
    return result;
}

static MlNodeId parse_statement(PParser parser)
{
    const Token *token = peek(parser, 0);
    MlNodeId result;
    MlAstKind kind;

    if (!enter(parser))
    {
        return 0;
    }
    switch (token->kind)
    {
    case TOKEN_LBRACE:
        result = parse_block(parser);
        break;
    case TOKEN_LET:
    case TOKEN_VAR:
    case TOKEN_CONST:
        result = parse_binding(parser, 1);
        break;
    case TOKEN_IDENTIFIER:
        if (is_word(token, "Array") && peek(parser, 1)->kind == TOKEN_LESS)
        {
            result = parse_array_declaration(parser);
        }
        else
        {
            result = parse_assignment_or_expression(parser, 1);
        }
        break;
    case TOKEN_IF:
        result = parse_if(parser);
        break;
    case TOKEN_WHILE:
        result = parse_while(parser);
        break;
    case TOKEN_FOR:
        result = parse_for(parser);
        break;
    case TOKEN_RETURN:
        result = parse_return(parser);
        break;
    case TOKEN_BREAK:
    case TOKEN_CONTINUE:
        parser->position++;
        kind = token->kind == TOKEN_BREAK ? ML_AST_BREAK : ML_AST_CONTINUE;
        result = new_node(parser, kind, token->begin, token->end);
        if (!take(parser, TOKEN_SEMICOLON))
        {
            result = 0;
        }
        else if (node_mut(parser, result))
        {
            node_mut(parser, result)->end = parser->tokens[parser->position - 1].end;
        }
        break;
    default:
        if (is_word(token, "class"))
        {
            result = parse_class_declaration(parser);
        }
        else
        {
            result = parse_assignment_or_expression(parser, 1);
        }
        break;
    }
    leave(parser);
    return result;
}

void ml_parser_init(PParser parser, const Token *tokens, size_t token_count, MlAstArena *arena)
{
    if (!parser)
    {
        return;
    }
    memset(parser, 0, sizeof(*parser));
    parser->tokens = tokens;
    parser->token_count = token_count;
    parser->arena = arena;
    if (!tokens || !token_count || !arena || tokens[token_count - 1].kind != TOKEN_EOF)
    {
        parser->error = ML_PARSE_SYNTAX_ERROR;
        parser->error_position = 0;
    }
}

MlNodeId ml_parser_parse(PParser parser)
{
    MlNodeId program;
    MlAst *node;
    uint32_t begin;

    if (!parser || parser->error != ML_PARSE_OK)
    {
        return 0;
    }
    begin = parser->token_count ? parser->tokens[0].begin : 0;
    program = new_node(parser, ML_AST_PROGRAM, begin, begin);
    while (parser->error == ML_PARSE_OK && at(parser, TOKEN_IMPORT))
    {
        append_child(parser, program, parse_import(parser));
    }
    while (parser->error == ML_PARSE_OK && !at(parser, TOKEN_EOF))
    {
        if (is_word(peek(parser, 0), "typedef"))
        {
            append_child(parser, program, parse_typedef(parser));
        }
        else if (at(parser, TOKEN_FN))
        {
            append_child(parser, program, parse_function(parser));
        }
        else if (is_word(peek(parser, 0), "class"))
        {
            append_child(parser, program, parse_class_declaration(parser));
        }
        else
        {
            fail(parser, ML_PARSE_SYNTAX_ERROR);
        }
    }
    node = node_mut(parser, program);
    if (node && parser->token_count)
    {
        node->end = parser->tokens[parser->token_count - 1].end;
    }
    return parser->error == ML_PARSE_OK ? program : 0;
}