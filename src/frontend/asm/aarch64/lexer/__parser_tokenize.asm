.equ PARSER_ERROR,       72

.equ PARSE_SYNTAX,       1

.equ TOKEN_IDENTIFIER,   0
.equ TOKEN_INTEGER,      1
.equ TOKEN_DOUBLE,       2
.equ TOKEN_STRING,       3
.equ TOKEN_SYMBOL,       5
.equ TOKEN_EOF,          6

.equ TOKEN_KIND,         104
.equ TOKEN_TEXT,         112
.equ TOKEN_LENGTH,       120
.equ TOKEN_VALUE,        128
.equ TOKEN_VALUE_LENGTH, 136
.equ CODEPOINT,          96

.text
.p2align 2
.global __parser_tokenize
.def __parser_tokenize; .scl 2; .type 32; .endef

__parser_tokenize:
    // x0 = Parser* parser, x1 = source, x2 = source length
    stp x29, x30, [sp, #-160]!
    mov x29, sp
    stp x19, x20, [sp, #16]
    stp x21, x22, [sp, #32]
    stp x23, x24, [sp, #48]
    stp x25, x26, [sp, #64]
    stp x27, x28, [sp, #80]

    mov x19, x0
    mov x20, x1
    mov x21, x2
    mov x22, #0

.L_pt_next:
    cmp x22, x21
    b.hs .L_pt_eof

    add x0, x20, x22
    sub x1, x21, x22
    add x2, sp, #CODEPOINT

    bl minilang_lexer_decode_utf8

    cbz x0, .L_pt_syntax

    mov x24, x0

    ldr w23, [sp, #CODEPOINT]

    mov w0, w23

    bl minilang_lexer_is_space
    cbnz w0, .L_pt_skip_character

    cmp w23, #'/'
    b.ne .L_pt_token_start

    add x9, x22, #1

    cmp x9, x21
    b.hs .L_pt_token_start

    ldrb w10, [x20, x9]

    cmp w10, #'/'
    b.eq .L_pt_line_comment

    cmp w10, #'*'
    b.eq .L_pt_block_comment

    b .L_pt_token_start

.L_pt_skip_character:
    add x22, x22, x24
    b .L_pt_next

.L_pt_line_comment:
    add x22, x22, #2

.L_pt_line_comment_loop:
    cmp x22, x21
    b.hs .L_pt_next

    ldrb w9, [x20, x22]

    cmp w9, #'\n'
    b.eq .L_pt_next

    cmp w9, #'\r'
    b.eq .L_pt_next

    add x0, x20, x22
    sub x1, x21, x22
    add x2, sp, #CODEPOINT

    bl minilang_lexer_decode_utf8

    cbz x0, .L_pt_syntax
    add x22, x22, x0

    b .L_pt_line_comment_loop

.L_pt_block_comment:
    add x22, x22, #2

.L_pt_block_comment_loop:
    cmp x22, x21
    b.hs .L_pt_syntax

    add x0, x20, x22
    sub x1, x21, x22
    add x2, sp, #CODEPOINT

    bl minilang_lexer_decode_utf8

    cbz x0, .L_pt_syntax

    mov x24, x0
    ldr w23, [sp, #CODEPOINT]

    cmp w23, #'*'
    b.ne .L_pt_block_comment_advance

    add x9, x22, #1

    cmp x9, x21
    b.hs .L_pt_block_comment_advance

    ldrb w10, [x20, x9]

    cmp w10, #'/'
    b.eq .L_pt_block_comment_end

.L_pt_block_comment_advance:
    add x22, x22, x24
    b .L_pt_block_comment_loop

.L_pt_block_comment_end:
    add x22, x22, #2
    b .L_pt_next

.L_pt_token_start:
    mov x25, x22
    mov x26, #TOKEN_IDENTIFIER
    mov x27, #0
    mov x28, #0

    cmp w23, #'_'
    b.eq .L_pt_identifier_start

    mov w0, w23

    bl minilang_lexer_is_letter

    cbnz w0, .L_pt_identifier_start

    cmp w23, #'0'
    b.lo .L_pt_not_number

    cmp w23, #'9'
    b.hi .L_pt_not_number

    mov x26, #TOKEN_INTEGER

.L_pt_integer_digits:
    cmp x22, x21
    b.hs .L_pt_integer_done

    ldrb w9, [x20, x22]

    cmp w9, #'0'
    b.lo .L_pt_integer_done

    cmp w9, #'9'
    b.hi .L_pt_integer_done

    add x22, x22, #1
    b .L_pt_integer_digits

.L_pt_integer_done:
    add x11, x22, #1

    cmp x11, x21
    b.hs .L_pt_push_token

    ldrb w9, [x20, x22]

    cmp w9, #'.'
    b.ne .L_pt_push_token

    ldrb w10, [x20, x11]

    cmp w10, #'0'
    b.lo .L_pt_push_token

    cmp w10, #'9'
    b.hi .L_pt_push_token

    mov x26, #TOKEN_DOUBLE

    add x22, x22, #1

.L_pt_fraction_digits:
    cmp x22, x21
    b.hs .L_pt_push_token

    ldrb w9, [x20, x22]

    cmp w9, #'0'
    b.lo .L_pt_push_token

    cmp w9, #'9'
    b.hi .L_pt_push_token

    add x22, x22, #1
    b .L_pt_fraction_digits

.L_pt_identifier_start:
    add x22, x22, x24

.L_pt_identifier_loop:
    cmp x22, x21
    b.hs .L_pt_push_token

    add x0, x20, x22
    sub x1, x21, x22
    add x2, sp, #CODEPOINT

    bl minilang_lexer_decode_utf8

    cbz x0, .L_pt_syntax

    mov x24, x0

    ldr w23, [sp, #CODEPOINT]

    cmp w23, #'_'
    b.eq .L_pt_identifier_advance

    mov w0, w23

    bl minilang_lexer_is_letter

    cbnz w0, .L_pt_identifier_advance

    mov w0, w23
    bl minilang_lexer_is_number

    cbz w0, .L_pt_push_token

.L_pt_identifier_advance:
    add x22, x22, x24
    b .L_pt_identifier_loop

.L_pt_not_number:
    cmp w23, #'"'
    b.eq .L_pt_string_start

    b .L_pt_symbol

.L_pt_string_start:
    mov x26, #TOKEN_STRING
    add x22, x22, #1
    mov x27, x22
    mov x28, #0

.L_pt_string_scan:
    cmp x27, x21
    b.hs .L_pt_syntax

    add x0, x20, x27
    sub x1, x21, x27
    add x2, sp, #CODEPOINT

    bl minilang_lexer_decode_utf8

    cbz x0, .L_pt_syntax

    mov x24, x0
    ldr w23, [sp, #CODEPOINT]

    cmp w23, #'\n'
    b.eq .L_pt_syntax

    cmp w23, #'\r'
    b.eq .L_pt_syntax

    cmp w23, #'"'
    b.eq .L_pt_string_closed

    cmp w23, #'\\'
    b.ne .L_pt_string_scan_raw

    add x9, x27, #1

    cmp x9, x21
    b.hs .L_pt_syntax

    ldrb w10, [x20, x9]

    cmp w10, #'"'
    b.eq .L_pt_string_escape_valid

    cmp w10, #'\\'
    b.eq .L_pt_string_escape_valid

    cmp w10, #'n'
    b.eq .L_pt_string_escape_valid

    cmp w10, #'r'
    b.eq .L_pt_string_escape_valid

    cmp w10, #'t'
    b.eq .L_pt_string_escape_valid

    cmp w10, #'0'
    b.ne .L_pt_syntax

.L_pt_string_escape_valid:
    add x27, x27, #2
    add x28, x28, #1

    b .L_pt_string_scan

.L_pt_string_scan_raw:
    add x27, x27, x24
    add x28, x28, x24

    b .L_pt_string_scan

.L_pt_string_closed:
    mov x0, x19

    cbnz x28, .L_pt_allocate_string

    mov x1, #1
    b .L_pt_allocate

.L_pt_allocate_string:
    mov x1, x28

.L_pt_allocate:
    bl parser_allocate

    cbz x0, .L_pt_return
    str x0, [sp, #TOKEN_VALUE]

    mov x28, #0

.L_pt_string_copy:
    cmp x22, x27
    b.hs .L_pt_string_copy_done

    add x0, x20, x22
    sub x1, x21, x22
    add x2, sp, #CODEPOINT

    bl minilang_lexer_decode_utf8

    cbz x0, .L_pt_syntax

    mov x24, x0
    ldr w23, [sp, #CODEPOINT]
    ldr x16, [sp, #TOKEN_VALUE]

    cmp w23, #'\\'
    b.eq .L_pt_string_copy_escape

.L_pt_string_copy_raw:
    cbz x24, .L_pt_syntax
    ldrb w9, [x20, x22]
    strb w9, [x16, x28]

    add x22, x22, #1
    add x28, x28, #1
    subs x24, x24, #1

    b.ne .L_pt_string_copy_raw

    b .L_pt_string_copy

.L_pt_string_copy_escape:
    add x22, x22, #1
    ldrb w9, [x20, x22]

    cmp w9, #'"'
    b.eq .L_pt_string_copy_escape_done

    cmp w9, #'\\'
    b.eq .L_pt_string_copy_escape_done

    cmp w9, #'n'
    b.eq .L_pt_string_copy_newline

    cmp w9, #'r'
    b.eq .L_pt_string_copy_return

    cmp w9, #'t'
    b.eq .L_pt_string_copy_tab

    cmp w9, #'0'
    b.eq .L_pt_string_copy_nul

    b .L_pt_syntax

.L_pt_string_copy_newline:
    mov w9, #'\n'
    b .L_pt_string_copy_escape_done

.L_pt_string_copy_return:
    mov w9, #'\r'
    b .L_pt_string_copy_escape_done

.L_pt_string_copy_tab:
    mov w9, #'\t'
    b .L_pt_string_copy_escape_done

.L_pt_string_copy_nul:
    mov w9, #0

.L_pt_string_copy_escape_done:
    strb w9, [x16, x28]

    add x28, x28, #1
    add x22, x22, #1

    b .L_pt_string_copy

.L_pt_string_copy_done:
    add x22, x22, #1
    str x28, [sp, #TOKEN_VALUE_LENGTH]

    b .L_pt_push_token

.L_pt_symbol:
    mov x26, #TOKEN_SYMBOL

    add x9, x22, #1

    cmp x9, x21
    b.hs .L_pt_single_symbol

    ldrb w10, [x20, x22]
    ldrb w11, [x20, x9]

    cmp w10, #'='
    b.eq .L_pt_pair_equal

    cmp w10, #'!'
    b.eq .L_pt_pair_bang

    cmp w10, #'<'
    b.eq .L_pt_pair_less

    cmp w10, #'>'
    b.eq .L_pt_pair_greater

    cmp w10, #'&'
    b.eq .L_pt_pair_ampersand

    cmp w10, #'|'
    b.eq .L_pt_pair_pipe

    cmp w10, #'-'
    b.eq .L_pt_pair_minus

    cmp w10, #'+'
    b.eq .L_pt_pair_plus

    b .L_pt_single_symbol

.L_pt_pair_equal:
    cmp w11, #'='
    b.eq .L_pt_double_symbol

    b .L_pt_single_symbol

.L_pt_pair_bang:
    cmp w11, #'='
    b.eq .L_pt_double_symbol

    b .L_pt_single_symbol

.L_pt_pair_less:
    cmp w11, #'='
    b.eq .L_pt_double_symbol

    b .L_pt_single_symbol

.L_pt_pair_greater:
    cmp w11, #'='
    b.eq .L_pt_double_symbol

    b .L_pt_single_symbol

.L_pt_pair_ampersand:
    cmp w11, #'&'
    b.eq .L_pt_double_symbol

    b .L_pt_single_symbol

.L_pt_pair_pipe:
    cmp w11, #'|'
    b.eq .L_pt_double_symbol

    b .L_pt_single_symbol

.L_pt_pair_minus:
    cmp w11, #'>'
    b.eq .L_pt_double_symbol

    cmp w11, #'-'
    b.eq .L_pt_double_symbol

    b .L_pt_single_symbol

.L_pt_pair_plus:
    cmp w11, #'+'
    b.eq .L_pt_double_symbol

    b .L_pt_single_symbol

.L_pt_double_symbol:
    add x22, x22, #2

    b .L_pt_push_token

.L_pt_single_symbol:
    cmp w23, #'+'
    b.eq .L_pt_single_symbol_valid

    cmp w23, #'-'
    b.eq .L_pt_single_symbol_valid

    cmp w23, #'*'
    b.eq .L_pt_single_symbol_valid

    cmp w23, #'/'
    b.eq .L_pt_single_symbol_valid

    cmp w23, #'='
    b.eq .L_pt_single_symbol_valid

    cmp w23, #'!'
    b.eq .L_pt_single_symbol_valid

    cmp w23, #'<'
    b.eq .L_pt_single_symbol_valid

    cmp w23, #'>'
    b.eq .L_pt_single_symbol_valid

    cmp w23, #'('
    b.eq .L_pt_single_symbol_valid

    cmp w23, #')'
    b.eq .L_pt_single_symbol_valid

    cmp w23, #'{'
    b.eq .L_pt_single_symbol_valid

    cmp w23, #'}'
    b.eq .L_pt_single_symbol_valid

    cmp w23, #'['
    b.eq .L_pt_single_symbol_valid

    cmp w23, #']'
    b.eq .L_pt_single_symbol_valid

    cmp w23, #','
    b.eq .L_pt_single_symbol_valid

    cmp w23, #';'
    b.eq .L_pt_single_symbol_valid

    cmp w23, #':'
    b.eq .L_pt_single_symbol_valid

    cmp w23, #'.'
    b.ne .L_pt_syntax

.L_pt_single_symbol_valid:
    add x22, x22, #1

.L_pt_push_token:
    str w26, [sp, #TOKEN_KIND]
    add x9, x20, x25

    str x9, [sp, #TOKEN_TEXT]
    sub x9, x22, x25

    str x9, [sp, #TOKEN_LENGTH]

    cmp x26, #TOKEN_STRING
    b.eq .L_pt_push_string

    str xzr, [sp, #TOKEN_VALUE]
    str xzr, [sp, #TOKEN_VALUE_LENGTH]

.L_pt_push_string:
    mov x0, x19
    add x1, sp, #TOKEN_KIND

    bl minilang_lexer_push_token

    cbz w0, .L_pt_return
    b .L_pt_next

.L_pt_eof:
    mov w9, #TOKEN_EOF
    str w9, [sp, #TOKEN_KIND]

    add x9, x20, x21
    str x9, [sp, #TOKEN_TEXT]

    stp xzr, xzr, [sp, #TOKEN_LENGTH]
    stp xzr, xzr, [sp, #TOKEN_VALUE]

    mov x0, x19
    add x1, sp, #TOKEN_KIND

    bl minilang_lexer_push_token

    b .L_pt_epilogue

.L_pt_syntax:
    mov w9, #PARSE_SYNTAX
    str w9, [x19, #PARSER_ERROR]

    mov w0, #0

    b .L_pt_epilogue

.L_pt_return:
    mov w0, #0

.L_pt_epilogue:
    ldp x27, x28, [sp, #80]
    ldp x25, x26, [sp, #64]
    ldp x23, x24, [sp, #48]
    ldp x21, x22, [sp, #32]
    ldp x19, x20, [sp, #16]
    ldp x29, x30, [sp], #160
    
    ret
