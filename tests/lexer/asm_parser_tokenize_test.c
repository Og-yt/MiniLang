#include "../../src/frontend/legacy/minilang-internal.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int __parser_tokenize(Parser *parser, const char *source, size_t length);

static void check_token(const Parser *parser, size_t index, TokenKind kind,
                        const char *text, size_t text_length)
{
    assert(index < parser->count);
    const Token *token = &parser->tokens[index];
    assert(token->kind == kind);
    assert(token->length == text_length);
    assert(!text_length || memcmp(token->text, text, text_length) == 0);
}

static void test_comments_numbers_and_string_escapes(void)
{
    const char source[] =
        "// comment\r\nlet 変数_2 = 12.5; /* block */ print(\"x\\0\\n\");";
    Parser parser = {.memory_limit = 1024 * 1024};

    assert(__parser_tokenize(&parser, source, sizeof(source) - 1));
    assert(parser.error == PARSE_OK);
    assert(parser.count == 11);
    check_token(&parser, 0, TOKEN_IDENTIFIER, "let", 3);
    check_token(&parser, 1, TOKEN_IDENTIFIER, "変数_2", strlen("変数_2"));
    check_token(&parser, 2, TOKEN_SYMBOL, "=", 1);
    check_token(&parser, 3, TOKEN_DOUBLE, "12.5", 4);
    check_token(&parser, 4, TOKEN_SYMBOL, ";", 1);
    check_token(&parser, 5, TOKEN_IDENTIFIER, "print", 5);
    check_token(&parser, 6, TOKEN_SYMBOL, "(", 1);
    check_token(&parser, 7, TOKEN_STRING, "\"x\\0\\n\"", 7);
    assert(parser.tokens[7].value_length == 3);
    assert(parser.tokens[7].value[0] == 'x');
    assert(parser.tokens[7].value[1] == '\0');
    assert(parser.tokens[7].value[2] == '\n');
    check_token(&parser, 8, TOKEN_SYMBOL, ")", 1);
    check_token(&parser, 9, TOKEN_SYMBOL, ";", 1);
    check_token(&parser, 10, TOKEN_EOF, source + sizeof(source) - 1, 0);
    parser_destroy(&parser);
}

static void test_operators(void)
{
    const char source[] = "== != <= >= && || -> ++ --";
    static const char *const operators[] = {
        "==", "!=", "<=", ">=", "&&", "||", "->", "++", "--"};
    Parser parser = {.memory_limit = 1024 * 1024};

    assert(__parser_tokenize(&parser, source, sizeof(source) - 1));
    assert(parser.count == sizeof(operators) / sizeof(operators[0]) + 1);
    for (size_t i = 0; i < sizeof(operators) / sizeof(operators[0]); i++)
        check_token(&parser, i, TOKEN_SYMBOL, operators[i], 2);
    check_token(&parser, parser.count - 1, TOKEN_EOF, source + sizeof(source) - 1, 0);
    parser_destroy(&parser);
}

static void test_invalid_source(void)
{
    const char invalid_utf8[] = {(char)0xf0, (char)0x80, (char)0x80, (char)0x80};
    const char *const invalid[] = {
        "/* not closed", "\"not closed", "\"bad\\q\"", invalid_utf8};

    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++)
    {
        Parser parser = {.memory_limit = 1024 * 1024};
        size_t length = i == 3 ? sizeof(invalid_utf8) : strlen(invalid[i]);
        assert(!__parser_tokenize(&parser, invalid[i], length));
        assert(parser.error == PARSE_SYNTAX);
        parser_destroy(&parser);
    }
}

static void check_lexer_parity(const char *source, size_t length, size_t memory_limit)
{
    Parser reference = {.memory_limit = memory_limit};
    Parser assembly = {.memory_limit = memory_limit};
    int reference_result = parser_tokenize(&reference, source, length);
    int assembly_result = __parser_tokenize(&assembly, source, length);

    assert(reference_result == assembly_result);
    assert(reference.error == assembly.error);
    assert(reference.count == assembly.count);
    for (size_t i = 0; i < reference.count; i++)
    {
        const Token *left = &reference.tokens[i];
        const Token *right = &assembly.tokens[i];
        assert(left->kind == right->kind);
        assert(left->length == right->length);
        assert(left->value_length == right->value_length);
        assert(!left->length || memcmp(left->text, right->text, left->length) == 0);
        assert(!left->value_length ||
               memcmp(left->value, right->value, left->value_length) == 0);
    }

    parser_destroy(&reference);
    parser_destroy(&assembly);
}

static void test_reference_parity(void)
{
    static const char *const inputs[] = {
        "",
        " \t\r\n\u00a0\u1680\u2000\u200a\u2028\u2029\u202f\u205f\u3000\ufeff",
        "// comment with Unicode あ\r\nx",
        "/* a valid block comment */",
        "0 9 10.0 0.1 1. 1..2",
        "== != <= >= && || -> ++ -- + - * / = ! < > ( ) { } [ ] , ; : .",
        "\"\" \"a\\\"b\\\\c\\n\\r\\t\\0あ\"",
        "名前𞥑_2 // identifier continuation",
        "\"unterminated",
        "/* unterminated",
        "\"invalid\\escape\"",
        "@",
    };

    for (size_t i = 0; i < sizeof(inputs) / sizeof(inputs[0]); i++)
    {
        check_lexer_parity(inputs[i], strlen(inputs[i]), 1024 * 1024);
    }
    static const char many_tokens[] = "many tokens many tokens many tokens";
    check_lexer_parity(many_tokens, sizeof(many_tokens) - 1, 1);
}

int main(void)
{
    test_comments_numbers_and_string_escapes();
    test_operators();
    test_invalid_source();
    test_reference_parity();
    puts("Assembly lexer tests passed.");
    return 0;
}
