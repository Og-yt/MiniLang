.text
.global __strlen

__strlen:
    mov x1, x0

loop:
    ldrb w2, [x1], #1
    cbnz w2, loop
    sub x0, x1, x0
    sub x0, x0, #1

    ret