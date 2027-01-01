.text
.p2align 2
.global __in_ranges
.def __in_ranges; .scl 2; .type 32; .endef

__in_ranges:
    // x0 = uint32_t codepoint
    // x1 = const UnicodeRange* ranges
    // x2 = size_t count

    // Keep low and high as an unsigned half-open interval [low, high).
    mov x3, #0
    mov x4, x2

.L_loop:
    // while (low < high)
    cmp x3, x4
    b.hs .L_not_found

    // mid = low + (high - low) / 2
    sub x5, x4, x3
    lsr x5, x5, #1
    add x5, x3, x5

    // ranges[mid] is an 8-byte pair of uint32_t values.
    lsl x6, x5, #3
    add x6, x1, x6

    // if (codepoint < ranges[mid].first) high = mid
    ldr w7, [x6]
    cmp w0, w7
    b.lo .L_search_lower

    // if (codepoint <= ranges[mid].last) return 1
    ldr w7, [x6, #4]
    cmp w0, w7
    b.ls .L_found

    // Otherwise continue with low = mid + 1.
    add x3, x5, #1
    b .L_loop

.L_search_lower:
    mov x4, x5
    b .L_loop

.L_found:
    mov w0, #1
    ret

.L_not_found:
    mov w0, wzr
    ret