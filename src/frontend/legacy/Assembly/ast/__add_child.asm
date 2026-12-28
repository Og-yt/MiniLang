.text
.p2align 2
.global __add_child
.def __add_child; .scl 2; .type 32; .endef

__add_child:
    // x0 = parent
    // x1 = child

    // Check if parent and child are not null
    cbz x0, .L_error
    cbz x1, .L_error

    // if (parent->last) parent->last->next = child;
    ldr x2, [x0, #8] // load parent->last
    cbz x2, .L_no_last

    str x1, [x2, #8] // parent->last->next = child
    str x1, [x0, #8] // parent->last = child
    b .L_done

    str x0, [x1, #56] // child->parent = parent

.L_no_last:
    str x1, [x0, #8] // parent->last = child
    str x1, [x0, #32] // parent->first = child

.L_done:
    // 11010010100 0000000000000001, 00000
    mov x0, #1
    ret

.L_error:
    mov x0, #0
    ret