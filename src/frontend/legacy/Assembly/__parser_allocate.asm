.text
.p2align 2
.global __parser_allocate
.def __parser_allocate; .scl 2; .type 32; .endef

.equ ALLOCATION_SIZE, 8

__parser_allocate:
    // x0 = total

    mov x2, #-9

    cmp x1, x2
    b.hi .L_memory_error

    // size_t total = sizeof(Allocation) + size;
    mov x0, #ALLOCATION_SIZE // sizeof(Allocation)
    add x0, x0, x1           // total = sizeof(Allocation) + size

    // if (total > parser->memory_limit - parser->memory_used)
    ldr x3, [x0, #56]
    ldr x4, [x0, #64]

    sub x3, x3, x4

    cmp x0, x3
    b.hi .L_memory_limit

    // Allocation *allocation = malloc(total);
    mov x1, x0
    bl malloc
    cbz x0, .L_memory_error

    // allocation->next = parser->allocations;
    ldr x2, [x0, #72]
    str x2, [x0, #0]

    // parser->allocations = allocation;
    str x0, [x0, #72]

    // parser->memory_used += total;
    ldr x2, [x0, #56]
    add x2, x2, x1
    str x2, [x0, #56]

    // return allocation + 1;
    add x0, x0, #ALLOCATION_SIZE
    ret

.L_memory_limit:
    mov w2, #5
    str w2, [x0, #72]

    mov x0, #0
    ret

.L_memory_error:
    mov w2, #3
    str w2, [x0, #72]

    mov x0, #0
    ret