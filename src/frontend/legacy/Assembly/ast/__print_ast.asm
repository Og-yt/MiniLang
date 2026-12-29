.macro FPUTS str, out 
    mov  x1, \out
    adrp x0, \str
    add  x0, x0, :lo12:\str

    bl   fputs
.endm

.macro FPUTC char, out
    mov x1, \out
    mov w0, \char

    bl  fputc
.endm

.text
.p2align 2
.global __print_ast
.type __print_ast, %function

__print_ast:
    stp x29, x30, [sp, #-16]!
    mov x29, sp

    stp x19, x20, [sp, #16]
    stp x21, x22, [sp, #32]

    mov x19, x0 // output
    mov x20, x1 // value
    mov x21, x1 // root

.L_loop:
    // fputs("{\"kind\":", output);
    FPUTS .L_json_kind, x19

    // strlen(value->kind)
    ldr x22, [x20, #8]     // value->kind
    mov x0, x22

    bl  strlen

    // print_json_string(output, value->kind, length);
    mov x2, x0
    mov x1, x22
    mov x0, x19

    bl  __print_json_string

    // if (value->value)
    ldr   x22, [x20, #16]
    cbz   x22, .L_children

    FPUTS .L_json_value, x19

    mov x0, x19

    ldr x1, [x20, #16]     // value->value
    ldr x2, [x20, #24]     // value->value_length

    bl  __print_json_string

.L_children:
    FPUTS .L_json_children, x19

    // if (value->first)
    ldr x22, [x20, #32]     // value->first
    cbz x22, .L_end

    mov x20, x0

    b   .L_loop

.L_close:
    FPUTS .L_json_close, x19

.L_while:
    // value != root
    cmp  x20, x21
    b.eq .L_end

    // !value->next
    ldr  x0, [x20, #40]     // value->next
    cbnz x0, .L_next

    // value = value->parent
    ldr   x20, [x20, #48]  // value->parent
    
    FPUTS .L_json_close, x19
    b     .L_while

.L_next:
    FPUTC 0x2C, x19

    // value = value->next
    ldr   x20, [x20, #40]  // value->next
    b     .L_loop

.L_end:
    ldp x21, x22, [sp, #32]
    ldp x19, x20, [sp, #16]
    ldp x29, x30, [sp], #48

    ret

.section .rdata

.L_json_kind:
    .asciz "{\"kind\":"

.L_json_value:
    .asciz ",\"value\":"

.L_json_children:
    .asciz ",\"children\":["

.L_json_close:
    .asciz "]}"