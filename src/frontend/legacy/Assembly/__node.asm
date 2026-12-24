.text
.p2align 2
.global __node
.def __node; .scl 2; .type 32; .endef

__node:
    ldr w4, [x0, #72]
    cbnz w4, .L_error

    stp x29, x30, [sp, #-48]!
    mov x29, sp

    stp x19, x20, [sp, #16]
    str x21, [sp, #32]

    mov x19, x1
    mov x20, x2
    mov x21, x3

    mov x1, #56
    bl __parser_allocate

    cbz x0, .L_return

    stp x19, x20, [x0]
    str x21, [x0, #16]

    stp xzr, xzr, [x0, #24]
    stp xzr, xzr, [x0, #40]

.L_return:
    ldp x19, x20, [sp, #16]
    ldr x21, [sp, #32]

    ldp x29, x30, [sp], #48
    ret

.L_error:
    mov x0, #0
    ret