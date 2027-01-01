.text
.p2align 2
.global __parser_destroy
.def __parser_destroy; .scl 2; .type 32; .endef

__parser_destroy:
    // x0 = parser

    stp x29, x30, [sp, #-16]!
    mov x29, sp

    // free(parser->tokens)
    ldr x1, [x0, #16]
    cbz x1, .L_skip_free

    bl  free

.L_skip_free:
    // while (parser->allocations) {}
    ldr x1, [x0, #24]
    cbz x1, .L_done

.L_loop_allocations:
    // Allocation *next = parser->allocations->next
    // x1 = parser->allocations
    ldr x1, [x0, #64]  // x1 = parser->allocations
    ldr x2, [x1, #8]   // x2 = next
    
    bl free

    mov x1, x2
    cbz x1, .L_done
    b .L_loop_allocations

.L_done:
    ldp x29, x30, [sp], #16

    ret