.text
.p2align 2
.global __parser_enter_nesting
.def __parser_enter_nesting; .scl 2; .type 32; .endef

__parser_enter_nesting:
    // x0 = parser

    // if (parser->error != PARSE_OK)
    ldr     w1, [x0, #72]
    cbnz    w1, .L_return_z

    // if (parser->depth >= 256)
    ldr     x2, [x0, #32]
    cmp     x2, #256

    b.hs    .L_depth_error

    // parser->depth++
    add     x2, x2, #1
    str     x2, [x0, #32]

    // return 1
    mov     w0, #1
    ret

.L_depth_error:
    // parser->error = PARSE_DEPTH
    mov     w1, #PARSE_DEPTH
    
    str     w1, [x0, #72]

.L_return_z:
    // return 0
    mov     w0, wzr
    ret