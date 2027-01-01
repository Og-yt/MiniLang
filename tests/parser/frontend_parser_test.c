#include "../../src/frontend/prototype/parser.h"

#include <assert.h>
#include <stdio.h>

#define TOKEN(kind, spelling) {kind, spelling, sizeof(spelling) - 1, 0, 0}
#define END_TOKEN {TOKEN_EOF, NULL, 0, 0, 0}

static const MlAst *child(const MlAstArena *arena, const MlAst *parent, size_t index)
{
    MlNodeId id = parent->first_child;
    while (id && index--)
    {
        const MlAst *current = ml_ast_get(arena, id);
        id = current->next_sibling;
    }
    return ml_ast_get(arena, id);
}

static size_t child_count(const MlAstArena *arena, const MlAst *parent)
{
    size_t count = 0;
    MlNodeId id = parent->first_child;
    while (id)
    {
        const MlAst *current = ml_ast_get(arena, id);
        assert(current);
        id = current->next_sibling;
        count++;
    }
    return count;
}

static void test_function_and_precedence(void)
{
    const Token tokens[] = {
        TOKEN(TOKEN_FN, "fn"), TOKEN(TOKEN_IDENTIFIER, "sum"),
        TOKEN(TOKEN_LPAREN, "("), TOKEN(TOKEN_IDENTIFIER, "a"),
        TOKEN(TOKEN_COLON, ":"), TOKEN(TOKEN_IDENTIFIER, "i64"),
        TOKEN(TOKEN_COMMA, ","), TOKEN(TOKEN_IDENTIFIER, "b"),
        TOKEN(TOKEN_COLON, ":"), TOKEN(TOKEN_IDENTIFIER, "i64"),
        TOKEN(TOKEN_RPAREN, ")"), TOKEN(TOKEN_ARROW, "->"),
        TOKEN(TOKEN_IDENTIFIER, "i64"), TOKEN(TOKEN_LBRACE, "{"),
        TOKEN(TOKEN_LET, "let"), TOKEN(TOKEN_IDENTIFIER, "x"),
        TOKEN(TOKEN_COLON, ":"), TOKEN(TOKEN_IDENTIFIER, "i64"),
        TOKEN(TOKEN_ASSIGN, "="), TOKEN(TOKEN_IDENTIFIER, "a"),
        TOKEN(TOKEN_ADD, "+"), TOKEN(TOKEN_IDENTIFIER, "b"),
        TOKEN(TOKEN_MUL, "*"), TOKEN(TOKEN_INTEGER, "3"),
        TOKEN(TOKEN_SEMICOLON, ";"), TOKEN(TOKEN_RETURN, "return"),
        TOKEN(TOKEN_IDENTIFIER, "x"), TOKEN(TOKEN_SEMICOLON, ";"),
        TOKEN(TOKEN_RBRACE, "}"), END_TOKEN};
    MlAstArena arena = {0};
    Parser parser;
    ml_parser_init(&parser, tokens, sizeof(tokens) / sizeof(tokens[0]), &arena);

    MlNodeId root_id = ml_parser_parse(&parser);
    const MlAst *root = ml_ast_get(&arena, root_id);
    assert(root && root->kind == ML_AST_PROGRAM);
    assert(parser.error == ML_PARSE_OK);
    assert(child_count(&arena, root) == 1);

    const MlAst *function = child(&arena, root, 0);
    const MlAst *parameters = child(&arena, function, 0);
    const MlAst *body = child(&arena, function, 2);
    assert(function->kind == ML_AST_FUNCTION);
    assert(parameters->kind == ML_AST_PARAMETERS);
    assert(child_count(&arena, parameters) == 2);
    assert(body->kind == ML_AST_BLOCK);

    const MlAst *binding = child(&arena, body, 0);
    const MlAst *type = child(&arena, binding, 0);
    const MlAst *sum = child(&arena, binding, 1);
    const MlAst *product = child(&arena, sum, 1);
    assert(binding->kind == ML_AST_BINDING && (binding->flags & 4u));
    assert(type->kind == ML_AST_TYPE && type->text_length == 3);
    assert(sum->kind == ML_AST_BINARY && sum->op == ML_OP_ADD);
    assert(product->kind == ML_AST_BINARY && product->op == ML_OP_MUL);
    assert(child(&arena, body, 1)->kind == ML_AST_RETURN);

    ml_ast_arena_destroy(&arena);
}

static void test_control_flow_and_array(void)
{
    const Token tokens[] = {
        TOKEN(TOKEN_IMPORT, "import"), TOKEN(TOKEN_STRING, "\"std/io\""),
        TOKEN(TOKEN_SEMICOLON, ";"), TOKEN(TOKEN_FN, "fn"),
        TOKEN(TOKEN_IDENTIFIER, "main"), TOKEN(TOKEN_LPAREN, "("),
        TOKEN(TOKEN_RPAREN, ")"), TOKEN(TOKEN_ARROW, "->"),
        TOKEN(TOKEN_IDENTIFIER, "i32"), TOKEN(TOKEN_LBRACE, "{"),
        TOKEN(TOKEN_IDENTIFIER, "Array"), TOKEN(TOKEN_LESS, "<"),
        TOKEN(TOKEN_IDENTIFIER, "i64"), TOKEN(TOKEN_GREATER, ">"),
        TOKEN(TOKEN_IDENTIFIER, "items"), TOKEN(TOKEN_ASSIGN, "="),
        TOKEN(TOKEN_LBRACE, "{"), TOKEN(TOKEN_INTEGER, "1"),
        TOKEN(TOKEN_COMMA, ","), TOKEN(TOKEN_INTEGER, "2"),
        TOKEN(TOKEN_RBRACE, "}"), TOKEN(TOKEN_SEMICOLON, ";"),
        TOKEN(TOKEN_FOR, "for"), TOKEN(TOKEN_LPAREN, "("),
        TOKEN(TOKEN_VAR, "var"), TOKEN(TOKEN_IDENTIFIER, "i"),
        TOKEN(TOKEN_ASSIGN, "="), TOKEN(TOKEN_INTEGER, "0"),
        TOKEN(TOKEN_SEMICOLON, ";"), TOKEN(TOKEN_IDENTIFIER, "i"),
        TOKEN(TOKEN_LESS, "<"), TOKEN(TOKEN_INTEGER, "2"),
        TOKEN(TOKEN_SEMICOLON, ";"), TOKEN(TOKEN_IDENTIFIER, "i"),
        TOKEN(TOKEN_ASSIGN, "="), TOKEN(TOKEN_IDENTIFIER, "i"),
        TOKEN(TOKEN_ADD, "+"), TOKEN(TOKEN_INTEGER, "1"),
        TOKEN(TOKEN_RPAREN, ")"), TOKEN(TOKEN_LBRACE, "{"),
        TOKEN(TOKEN_IF, "if"), TOKEN(TOKEN_LPAREN, "("),
        TOKEN(TOKEN_TRUE, "true"), TOKEN(TOKEN_RPAREN, ")"),
        TOKEN(TOKEN_LBRACE, "{"), TOKEN(TOKEN_CONTINUE, "continue"),
        TOKEN(TOKEN_SEMICOLON, ";"), TOKEN(TOKEN_RBRACE, "}"),
        TOKEN(TOKEN_ELSE, "else"), TOKEN(TOKEN_LBRACE, "{"),
        TOKEN(TOKEN_BREAK, "break"), TOKEN(TOKEN_SEMICOLON, ";"),
        TOKEN(TOKEN_RBRACE, "}"), TOKEN(TOKEN_RBRACE, "}"),
        TOKEN(TOKEN_RETURN, "return"), TOKEN(TOKEN_INTEGER, "0"),
        TOKEN(TOKEN_SEMICOLON, ";"), TOKEN(TOKEN_RBRACE, "}"), END_TOKEN};
    MlAstArena arena = {0};
    Parser parser;
    ml_parser_init(&parser, tokens, sizeof(tokens) / sizeof(tokens[0]), &arena);
    MlNodeId root_id = ml_parser_parse(&parser);
    const MlAst *root = ml_ast_get(&arena, root_id);
    assert(root && parser.error == ML_PARSE_OK);
    assert(child_count(&arena, root) == 2);

    const MlAst *function = child(&arena, root, 1);
    const MlAst *body = child(&arena, function, 2);
    assert(child(&arena, body, 0)->kind == ML_AST_ARRAY_DECLARATION);
    const MlAst *loop = child(&arena, body, 1);
    assert(loop->kind == ML_AST_FOR && child_count(&arena, loop) == 4);
    const MlAst *loop_body = child(&arena, loop, 3);
    const MlAst *conditional = child(&arena, loop_body, 0);
    assert(conditional->kind == ML_AST_IF && child_count(&arena, conditional) == 3);
    assert(child(&arena, child(&arena, conditional, 1), 0)->kind == ML_AST_CONTINUE);
    assert(child(&arena, child(&arena, conditional, 2), 0)->kind == ML_AST_BREAK);

    ml_ast_arena_destroy(&arena);
}

static void test_invalid_syntax(void)
{
    const Token tokens[] = {
        TOKEN(TOKEN_FN, "fn"), TOKEN(TOKEN_IDENTIFIER, "broken"),
        TOKEN(TOKEN_LPAREN, "("), TOKEN(TOKEN_RPAREN, ")"),
        TOKEN(TOKEN_ARROW, "->"), TOKEN(TOKEN_IDENTIFIER, "i32"),
        TOKEN(TOKEN_LBRACE, "{"), TOKEN(TOKEN_LET, "let"),
        TOKEN(TOKEN_IDENTIFIER, "x"), TOKEN(TOKEN_ASSIGN, "="),
        TOKEN(TOKEN_INTEGER, "1"), TOKEN(TOKEN_RBRACE, "}"), END_TOKEN};
    MlAstArena arena = {0};
    Parser parser;
    ml_parser_init(&parser, tokens, sizeof(tokens) / sizeof(tokens[0]), &arena);
    assert(ml_parser_parse(&parser) == 0);
    assert(parser.error == ML_PARSE_SYNTAX_ERROR);
    assert(parser.error_position > 0);
    ml_ast_arena_destroy(&arena);
}

static void test_postfix_binds_before_prefix(void)
{
    const Token tokens[] = {
        TOKEN(TOKEN_FN, "fn"), TOKEN(TOKEN_IDENTIFIER, "read"),
        TOKEN(TOKEN_LPAREN, "("), TOKEN(TOKEN_RPAREN, ")"),
        TOKEN(TOKEN_ARROW, "->"), TOKEN(TOKEN_IDENTIFIER, "i64"),
        TOKEN(TOKEN_LBRACE, "{"), TOKEN(TOKEN_RETURN, "return"),
        TOKEN(TOKEN_SUB, "-"), TOKEN(TOKEN_IDENTIFIER, "get"),
        TOKEN(TOKEN_LPAREN, "("), TOKEN(TOKEN_INTEGER, "1"),
        TOKEN(TOKEN_RPAREN, ")"), TOKEN(TOKEN_DOT, "."),
        TOKEN(TOKEN_IDENTIFIER, "field"), TOKEN(TOKEN_LBRACKET, "["),
        TOKEN(TOKEN_INTEGER, "0"), TOKEN(TOKEN_RBRACKET, "]"),
        TOKEN(TOKEN_SEMICOLON, ";"), TOKEN(TOKEN_RBRACE, "}"), END_TOKEN};
    MlAstArena arena = {0};
    Parser parser;
    ml_parser_init(&parser, tokens, sizeof(tokens) / sizeof(tokens[0]), &arena);
    MlNodeId root_id = ml_parser_parse(&parser);
    const MlAst *root = ml_ast_get(&arena, root_id);
    const MlAst *body = child(&arena, child(&arena, root, 0), 2);
    const MlAst *returned = child(&arena, body, 0);
    const MlAst *negation = child(&arena, returned, 0);
    const MlAst *index = child(&arena, negation, 0);
    const MlAst *member = child(&arena, index, 0);
    const MlAst *call = child(&arena, member, 0);

    assert(parser.error == ML_PARSE_OK);
    assert(negation->kind == ML_AST_UNARY && negation->op == ML_OP_NEGATE);
    assert(index->kind == ML_AST_INDEX);
    assert(member->kind == ML_AST_MEMBER);
    assert(call->kind == ML_AST_CALL);
    ml_ast_arena_destroy(&arena);
}

static void test_nesting_limit(void)
{
    Token tokens[320];
    size_t count = 0;
    tokens[count++] = (Token)TOKEN(TOKEN_FN, "fn");
    tokens[count++] = (Token)TOKEN(TOKEN_IDENTIFIER, "deep");
    tokens[count++] = (Token)TOKEN(TOKEN_LPAREN, "(");
    tokens[count++] = (Token)TOKEN(TOKEN_RPAREN, ")");
    tokens[count++] = (Token)TOKEN(TOKEN_ARROW, "->");
    tokens[count++] = (Token)TOKEN(TOKEN_IDENTIFIER, "bool");
    tokens[count++] = (Token)TOKEN(TOKEN_LBRACE, "{");
    tokens[count++] = (Token)TOKEN(TOKEN_RETURN, "return");
    for (size_t i = 0; i < 300; i++)
    {
        tokens[count++] = (Token)TOKEN(TOKEN_NOT, "!");
    }
    tokens[count++] = (Token)TOKEN(TOKEN_TRUE, "true");
    tokens[count++] = (Token)TOKEN(TOKEN_SEMICOLON, ";");
    tokens[count++] = (Token)TOKEN(TOKEN_RBRACE, "}");
    tokens[count++] = (Token)END_TOKEN;

    MlAstArena arena = {0};
    Parser parser;
    ml_parser_init(&parser, tokens, count, &arena);
    assert(ml_parser_parse(&parser) == 0);
    assert(parser.error == ML_PARSE_DEPTH_ERROR);
    ml_ast_arena_destroy(&arena);
}

static void test_increment_decrement(void)
{
    const Token tokens[] = {
        TOKEN(TOKEN_FN, "fn"), TOKEN(TOKEN_IDENTIFIER, "main"),
        TOKEN(TOKEN_LPAREN, "("), TOKEN(TOKEN_RPAREN, ")"),
        TOKEN(TOKEN_ARROW, "->"), TOKEN(TOKEN_IDENTIFIER, "i64"),
        TOKEN(TOKEN_LBRACE, "{"), TOKEN(TOKEN_VAR, "var"),
        TOKEN(TOKEN_IDENTIFIER, "i"), TOKEN(TOKEN_ASSIGN, "="),
        TOKEN(TOKEN_INTEGER, "1"), TOKEN(TOKEN_SEMICOLON, ";"),
        TOKEN(TOKEN_RETURN, "return"), TOKEN(TOKEN_IDENTIFIER, "i"),
        TOKEN(TOKEN_INCREMENT, "++"), TOKEN(TOKEN_SEMICOLON, ";"),
        TOKEN(TOKEN_RBRACE, "}"), END_TOKEN};
    MlAstArena arena = {0};
    Parser parser;
    ml_parser_init(&parser, tokens, sizeof(tokens) / sizeof(tokens[0]), &arena);
    MlNodeId root_id = ml_parser_parse(&parser);
    const MlAst *root = ml_ast_get(&arena, root_id);
    assert(root && parser.error == ML_PARSE_OK);

    const MlAst *function = child(&arena, root, 0);
    const MlAst *body = child(&arena, function, 2);
    const MlAst *binding = child(&arena, body, 0);
    const MlAst *returned = child(&arena, body, 1);
    const MlAst *postfix = child(&arena, returned, 0);
    assert(binding->kind == ML_AST_BINDING);
    assert(postfix->kind == ML_AST_UNARY);
    assert(postfix->op == ML_OP_INCREMENT && postfix->flags == 1u);
    ml_ast_arena_destroy(&arena);
}

static void test_typedef_struct(void)
{
    const Token tokens[] = {
        TOKEN(TOKEN_IDENTIFIER, "typedef"), TOKEN(TOKEN_IDENTIFIER, "struct"),
        TOKEN(TOKEN_IDENTIFIER, "Point"), TOKEN(TOKEN_LBRACE, "{"),
        TOKEN(TOKEN_IDENTIFIER, "i32"), TOKEN(TOKEN_IDENTIFIER, "x"),
        TOKEN(TOKEN_SEMICOLON, ";"), TOKEN(TOKEN_IDENTIFIER, "i32"),
        TOKEN(TOKEN_IDENTIFIER, "y"), TOKEN(TOKEN_SEMICOLON, ";"),
        TOKEN(TOKEN_RBRACE, "}"), TOKEN(TOKEN_IDENTIFIER, "Point"),
        TOKEN(TOKEN_SEMICOLON, ";"),
        TOKEN(TOKEN_IDENTIFIER, "typedef"), TOKEN(TOKEN_IDENTIFIER, "struct"),
        TOKEN(TOKEN_LBRACE, "{"), TOKEN(TOKEN_IDENTIFIER, "i32"),
        TOKEN(TOKEN_IDENTIFIER, "value"), TOKEN(TOKEN_SEMICOLON, ";"),
        TOKEN(TOKEN_RBRACE, "}"), TOKEN(TOKEN_IDENTIFIER, "Value"),
        TOKEN(TOKEN_SEMICOLON, ";"), END_TOKEN};
    MlAstArena arena = {0};
    Parser parser;
    ml_parser_init(&parser, tokens, sizeof(tokens) / sizeof(tokens[0]), &arena);

    MlNodeId root_id = ml_parser_parse(&parser);
    const MlAst *root = ml_ast_get(&arena, root_id);
    const MlAst *alias = child(&arena, root, 0);
    const MlAst *structure = child(&arena, alias, 0);
    const MlAst *first_member = child(&arena, structure, 0);
    const MlAst *second_member = child(&arena, structure, 1);
    const MlAst *anonymous_alias = child(&arena, root, 1);
    const MlAst *anonymous_structure = child(&arena, anonymous_alias, 0);
    const MlAst *anonymous_member = child(&arena, anonymous_structure, 0);

    assert(parser.error == ML_PARSE_OK);
    assert(root && child_count(&arena, root) == 2);
    assert(alias->kind == ML_AST_TYPEDEF);
    assert(alias->text_length == 5);
    assert(structure->kind == ML_AST_STRUCT_DECLARATION);
    assert(structure->text_length == 5);
    assert(child_count(&arena, structure) == 2);
    assert(first_member->kind == ML_AST_STRUCT_MEMBER);
    assert(first_member->text_length == 1 && first_member->text[0] == 'x');
    assert(child(&arena, first_member, 0)->kind == ML_AST_TYPE);
    assert(second_member->kind == ML_AST_STRUCT_MEMBER);
    assert(second_member->text_length == 1 && second_member->text[0] == 'y');
    assert(anonymous_alias->kind == ML_AST_TYPEDEF);
    assert(anonymous_structure->kind == ML_AST_STRUCT_DECLARATION);
    assert(anonymous_structure->text_length == 0);
    assert(anonymous_member->kind == ML_AST_STRUCT_MEMBER);
    assert(anonymous_member->text_length == 5);
    ml_ast_arena_destroy(&arena);
}

static void test_class_declaration(void)
{
    const Token tokens[] = {
        TOKEN(TOKEN_IDENTIFIER, "class"), TOKEN(TOKEN_IDENTIFIER, "MainClass"),
        TOKEN(TOKEN_LBRACE, "{"), TOKEN(TOKEN_IDENTIFIER, "initialize"),
        TOKEN(TOKEN_LBRACE, "{"), TOKEN(TOKEN_IDENTIFIER, "int"),
        TOKEN(TOKEN_IDENTIFIER, "a"), TOKEN(TOKEN_SEMICOLON, ";"),
        TOKEN(TOKEN_IDENTIFIER, "bool"), TOKEN(TOKEN_IDENTIFIER, "active"),
        TOKEN(TOKEN_SEMICOLON, ";"), TOKEN(TOKEN_RBRACE, "}"),
        TOKEN(TOKEN_RBRACE, "}"), END_TOKEN};
    MlAstArena arena = {0};
    Parser parser;
    ml_parser_init(&parser, tokens, sizeof(tokens) / sizeof(tokens[0]), &arena);

    MlNodeId root_id = ml_parser_parse(&parser);
    const MlAst *root = ml_ast_get(&arena, root_id);
    const MlAst *class_node = child(&arena, root, 0);
    const MlAst *constructor = child(&arena, class_node, 0);
    const MlAst *first_member = child(&arena, constructor, 0);
    const MlAst *second_member = child(&arena, constructor, 1);

    assert(parser.error == ML_PARSE_OK);
    assert(root && child_count(&arena, root) == 1);
    assert(class_node->kind == ML_AST_CLASS_DECLARATION);
    assert(class_node->text_length == 9);
    assert(constructor->kind == ML_AST_CONSTRUCTOR);
    assert(child_count(&arena, constructor) == 2);
    assert(first_member->kind == ML_AST_CLASS_MEMBER);
    assert(first_member->text_length == 1 && first_member->text[0] == 'a');
    assert(child(&arena, first_member, 0)->kind == ML_AST_TYPE);
    assert(second_member->kind == ML_AST_CLASS_MEMBER);
    assert(second_member->text_length == 6);
    ml_ast_arena_destroy(&arena);
}

static void test_class_access_blocks(void)
{
    const Token tokens[] = {
        TOKEN(TOKEN_IDENTIFIER, "class"), TOKEN(TOKEN_IDENTIFIER, "C"),
        TOKEN(TOKEN_LBRACE, "{"), TOKEN(TOKEN_PRIVATE, "private"),
        TOKEN(TOKEN_LBRACE, "{"), TOKEN(TOKEN_IDENTIFIER, "initialize"),
        TOKEN(TOKEN_LBRACE, "{"), TOKEN(TOKEN_IDENTIFIER, "int"),
        TOKEN(TOKEN_IDENTIFIER, "x"), TOKEN(TOKEN_SEMICOLON, ";"),
        TOKEN(TOKEN_RBRACE, "}"), TOKEN(TOKEN_RBRACE, "}"),
        TOKEN(TOKEN_PUBLIC, "public"), TOKEN(TOKEN_LBRACE, "{"),
        TOKEN(TOKEN_LET, "let"), TOKEN(TOKEN_IDENTIFIER, "get"),
        TOKEN(TOKEN_ASSIGN, "="), TOKEN(TOKEN_IDENTIFIER, "func"),
        TOKEN(TOKEN_LPAREN, "("), TOKEN(TOKEN_RPAREN, ")"),
        TOKEN(TOKEN_ARROW, "->"), TOKEN(TOKEN_IDENTIFIER, "int"),
        TOKEN(TOKEN_LBRACE, "{"), TOKEN(TOKEN_RETURN, "return"),
        TOKEN(TOKEN_IDENTIFIER, "this"), TOKEN(TOKEN_DOT, "."),
        TOKEN(TOKEN_IDENTIFIER, "x"), TOKEN(TOKEN_SEMICOLON, ";"),
        TOKEN(TOKEN_RBRACE, "}"), TOKEN(TOKEN_SEMICOLON, ";"),
        TOKEN(TOKEN_RBRACE, "}"), TOKEN(TOKEN_RBRACE, "}"), END_TOKEN};
    MlAstArena arena = {0};
    Parser parser;
    ml_parser_init(&parser, tokens, sizeof(tokens) / sizeof(tokens[0]), &arena);

    const MlAst *root = ml_ast_get(&arena, ml_parser_parse(&parser));
    assert(root && parser.error == ML_PARSE_OK);
    const MlAst *class_node = child(&arena, root, 0);
    const MlAst *initializer = child(&arena, class_node, 0);
    const MlAst *method = child(&arena, class_node, 1);
    assert(initializer->kind == ML_AST_CONSTRUCTOR && initializer->flags == ML_AST_CLASS_PRIVATE);
    assert(child(&arena, initializer, 0)->flags == ML_AST_CLASS_PRIVATE);
    assert(method->kind == ML_AST_METHOD && method->flags == 0u);
    assert(child_count(&arena, method) == 3);
    ml_ast_arena_destroy(&arena);
}

int main(void)
{
    test_function_and_precedence();
    test_control_flow_and_array();
    test_invalid_syntax();
    test_postfix_binds_before_prefix();
    test_increment_decrement();
    test_nesting_limit();
    test_typedef_struct();
    test_class_declaration();
    test_class_access_blocks();
    puts("Frontend parser tests passed.");
    return 0;
}
