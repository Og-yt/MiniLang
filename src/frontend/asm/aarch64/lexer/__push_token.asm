.equ PARSER_TOKENS,       0
.equ PARSER_COUNT,        8
.equ PARSER_CAPACITY,    16
.equ PARSER_MEMORY_LIMIT,24
.equ PARSER_MEMORY_USED, 32
.equ PARSER_ERROR,       72

.equ PARSE_MEMORY,       3
.equ PARSE_MEMORY_LIMIT, 5

.equ TOKEN_SIZE,         32
.equ TOKEN_SHIFT,        5

.text
.p2align 2
.global __push_token
.def __push_token; .scl 2; .type 32; .endef

__push_token:
    // x0 = Parser* parser
    // x1 = pointer to Token copy

    // Prologue
    stp     x29, x30, [sp, #-48]!
    mov     x29, sp

    stp     x19, x20, [sp, #16]
    stp     x21, x22, [sp, #32]

    mov     x19, x0
    mov     x20, x1

    // if (parser->count == parser->capacity)
    ldr     x2, [x19, #PARSER_COUNT]
    ldr     x3, [x19, #PARSER_CAPACITY]

    cmp     x2, x3
    b.ne    .L_append_token

    // capacity = parser->capacity
    //          ? parser->capacity * 2 : 32;
    cbnz    x3, .L_double_capacity

    mov     x21, #32
    b       .L_check_capacity

.L_double_capacity:
    lsl     x21, x3, #1

.L_check_capacity:
    // capacity < parser->capacity
    cmp     x21, x3
    b.lo    .L_parse_memory

    // capacity > SIZE_MAX / sizeof(Token)
    mov     x9, #-1
    lsr     x9, x9, #TOKEN_SHIFT

    cmp     x21, x9
    b.hi    .L_parse_memory

    // growth = (capacity - parser->capacity)
    //          * sizeof(Token)
    sub     x22, x21, x3
    lsl     x22, x22, #TOKEN_SHIFT

    // if (growth > memory_limit - memory_used)
    ldr     x6, [x19, #PARSER_MEMORY_LIMIT]
    ldr     x7, [x19, #PARSER_MEMORY_USED]

    sub     x8, x6, x7

    cmp     x22, x8
    b.hi    .L_parse_memory_limit

    // realloc(parser->tokens,
    //         capacity * sizeof(Token))
    ldr     x0, [x19, #PARSER_TOKENS]
    lsl     x1, x21, #TOKEN_SHIFT

    bl      realloc

    // if (!tokens)
    cbz     x0, .L_parse_memory

    // parser->tokens = tokens
    str     x0, [x19, #PARSER_TOKENS]

    // parser->capacity = capacity
    str     x21, [x19, #PARSER_CAPACITY]

    // parser->memory_used += growth
    ldr     x7, [x19, #PARSER_MEMORY_USED]
    add     x7, x7, x22
    str     x7, [x19, #PARSER_MEMORY_USED]

.L_append_token:
    // parser->tokens[parser->count]
    ldr     x2, [x19, #PARSER_COUNT]
    ldr     x3, [x19, #PARSER_TOKENS]

    add     x3, x3, x2, lsl #TOKEN_SHIFT

    // Copy Token (32 bytes)
    ldp     x4, x5, [x20, #0]
    ldp     x6, x7, [x20, #16]

    stp     x4, x5, [x3, #0]
    stp     x6, x7, [x3, #16]

    // parser->count++
    add     x2, x2, #1
    str     x2, [x19, #PARSER_COUNT]

    // return 1
    mov     w0, #1
    b       .L_epilogue

.L_parse_memory:
    mov     w9, #PARSE_MEMORY
    str     w9, [x19, #PARSER_ERROR]

    mov     w0, #0
    b       .L_epilogue

.L_parse_memory_limit:
    mov     w9, #PARSE_MEMORY_LIMIT
    str     w9, [x19, #PARSER_ERROR]

    mov     w0, #0

.L_epilogue:
    ldp     x21, x22, [sp, #32]
    ldp     x19, x20, [sp, #16]

    ldp     x29, x30, [sp], #48
    ret