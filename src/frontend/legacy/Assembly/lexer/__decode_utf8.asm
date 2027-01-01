.text
.p2align 2
.global __decode_utf8_
.def __decode_utf8_; .scl 2; .type 32; .endef

__decode_utf8_:
    // x0 = const char* text
    // x1 = size_t length
    // x2 = uint32_t* codepoint
    // x3 = const unsigned char* s
    // w4 = current byte
    // x5 = size_t count
    // w6 = uint32_t value
    // x7 = size_t i
    // w8 = temporary

    mov     x3, x0

    // if (!length)
    cbz     x1, .L_return

    // if (s[0] < 0x80)
    ldrb    w4, [x3]
    cmp     w4, #0x80
    b.lo    .L_return_1

    // Determine UTF-8 sequence length
    cmp     w4, #0xc2
    b.lo    .L_return

    cmp     w4, #0xdf
    b.ls    .L_count_2

    cmp     w4, #0xef
    b.ls    .L_count_3

    cmp     w4, #0xf4
    b.ls    .L_count_4

    b       .L_return

.L_count_2:
    mov     x5, #2
    and     w6, w4, #0x1f
    b       .L_check_length

.L_count_3:
    mov     x5, #3
    and     w6, w4, #0x0f
    b       .L_check_length

.L_count_4:
    mov     x5, #4
    and     w6, w4, #0x07

.L_check_length:
    // if (length < count)
    cmp     x1, x5
    b.lo    .L_return

    // size_t i = 1
    mov     x7, #1

.L_loop:
    // i < count
    cmp     x7, x5
    b.hs    .L_done

    // if ((s[i] & 0xc0) != 0x80)
    ldrb    w4, [x3, x7]
    and     w8, w4, #0xc0
    cmp     w8, #0x80
    b.ne    .L_return

    // value = (value << 6) | (s[i] & 0x3f)
    and     w4, w4, #0x3f
    orr     w6, w4, w6, lsl #6

    // i++
    add     x7, x7, #1
    b       .L_loop

.L_done:
    // count == 3 && value < 0x800
    cmp     x5, #3
    b.ne    .L_check_count_4

    cmp     w6, #0x800
    b.lo    .L_return

.L_check_count_4:
    // count == 4 && value < 0x10000
    cmp     x5, #4
    b.ne    .L_check_value

    cmp     w6, #0x10000
    b.lo    .L_return

.L_check_value:
    // value >= 0xd800 && value <= 0xdfff
    mov     w8, #0xd800
    cmp     w6, w8
    b.lo    .L_check_value_upper

    mov     w8, #0xdfff
    cmp     w6, w8
    b.ls    .L_return

.L_check_value_upper:
    // value > 0x10ffff
    movz    w8, #0xffff
    movk    w8, #0x10, lsl #16

    cmp     w6, w8
    b.hi    .L_return

    // *codepoint = value
    str     w6, [x2]

    // return count
    mov     x0, x5
    ret

.L_return_1:
    // *codepoint = s[0]
    str     w4, [x2]

    // return 1
    mov     x0, #1
    ret

.L_return:
    // return 0
    mov     x0, xzr
    ret