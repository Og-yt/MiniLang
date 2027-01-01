.text
.p2align 2
.global __is_letter
.def __is_letter; .scl 2; .type 32; .endef

__is_letter:
    // x0 = uint32_t codepoint
    // return __in_ranges(codepoint, unicode_letters, sizeof(unicode_letters) / sizeof(unicode_letters[0]))
    ldr x1, =unicode_letters
    ldr x2, =sizeof(unicode_letters) / sizeof(unicode_letters[0])
    
    bl __in_ranges
    ret