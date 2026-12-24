.text
.p2align 2
.global __print_json_string
.def __print_json_string; .scl 2; .type 32; .endef

__print_json_string:
    // x0 = output

    // fputc('"', output);
    mov x1, #'"'
    bl fputc

.L_i_loop:
    // for (size_t i = 0; i++ < length;)
    ldr x2, [sp, #16] // length
    mov x3, #0        // i = 0

    cmp x3, x2
    b.ge .L_i_end

    ldrb w4, [x0, x3]
    mov x1, x4

    bl fputc

    add x3, x3, #1
    b .L_i_loop

.L_i_end:
    mov x1, #'"'
    bl fputc
    
    ret