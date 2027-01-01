.text
.p2align 2
.global __is_number
.def __is_number; .scl 2; .type 32; .endef

__is_number:
    // x0 = uint32_t codepoint
    // return __in_ranges(codepoint, unicode_numbers, sizeof(unicode_numbers) / sizeof(unicode_numbers[0]))
    ldr x1, =unicode_numbers
    ldr x2, =sizeof(unicode_numbers) / sizeof(unicode_numbers[0])
    
    bl __in_ranges
    ret