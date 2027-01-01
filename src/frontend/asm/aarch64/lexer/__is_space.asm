.text
.p2align 2
.global __is_space
.def __is_space; .scl 2; .type 32; .endef

__is_space:
    // x0 = UINT32 c
    /**
      * return (c >= 0x09 && c <= 0x0d) || c == 0x20 || c == 0xa0 || c == 0x1680 || (c > 0x2000 && c <= 0x200a) || c == 0x2028 || c == 0x2029 || c == 0x202f || c == 0x205f || c == 0x3000 || c == 0xfeff
      */
    b .is_space_end

.is_space_end:
    // 1. Check ASCII range: (c >= 0x09 && c <= 0x0d)
    sub     w1, w0, #0x09
    cmp     w1, #(0x0d - 0x09)
    b.ls    .Ltrue

    // 2. Check single common values: 0x20, 0xa0, 0x1680
    cmp     w0, #0x20
    b.eq    .Ltrue

    cmp     w0, #0xa0
    b.eq    .Ltrue

    mov     w1, #0x1680
    cmp     w0, w1

    b.eq    .Ltrue

    // 3. Check range: (c > 0x2000 && c <= 0x200a) -> [0x2001, 0x200a]
    mov     w1, #0x2001
    sub     w1, w0, w1

    cmp     w1, #(0x200a - 0x2001)
    b.ls    .Ltrue

    // 4. Check remaining 0x20xx values: 0x2028, 0x2029, 0x202f, 0x205f
    mov     w1, #0x2028

    cmp     w0, w1
    b.eq    .Ltrue

    mov     w1, #0x2029

    cmp     w0, w1
    b.eq    .Ltrue

    mov     w1, #0x202f

    cmp     w0, w1
    b.eq    .Ltrue

    mov     w1, #0x205f

    cmp     w0, w1
    b.eq    .Ltrue

    // 5. Check 0x3000 and 0xfeff
    mov     w1, #0x3000

    cmp     w0, w1
    b.eq    .Ltrue

    mov     w1, #0xfeff
    
    cmp     w0, w1
    b.eq    .Ltrue

.Lfalse:
    mov     w0, #0
    ret

.Ltrue:
    mov     w0, #1
    ret  
