.global el0_a64_sync
.global el0_a64_irq
.global el0_a64_fiq
.global el0_a64_serror

.extern current_task_id
.extern __irq_scratch_start

el0_a64_sync:
    stp x9, x10, [sp, #-16]!

    ldr x9, =current_proc
    ldr x9, [x9]

    // 저장부
    stp x0,  x1,  [x9, #(0 * 8)]
    stp x2,  x3,  [x9, #(2 * 8)]
    stp x4,  x5,  [x9, #(4 * 8)]
    stp x6,  x7,  [x9, #(6 * 8)]
    str x8,       [x9, #(8 * 8)]
    ldr x10, [sp]
    str x10,      [x9, #(9 * 8)]
    ldr x10, [sp, #8]
    str x10,      [x9, #(10 * 8)]
    stp x11, x12, [x9, #(11 * 8)]
    stp x13, x14, [x9, #(13 * 8)]
    stp x15, x16, [x9, #(15 * 8)]
    stp x17, x18, [x9, #(17 * 8)]
    stp x19, x20, [x9, #(19 * 8)]
    stp x21, x22, [x9, #(21 * 8)]
    stp x23, x24, [x9, #(23 * 8)]
    stp x25, x26, [x9, #(25 * 8)]
    stp x27, x28, [x9, #(27 * 8)]
    stp x29, x30, [x9, #(29 * 8)]

    mrs x10, sp_el0
    str x10, [x9, #(31 * 8)] 
    mrs x10, spsr_el1
    str x10, [x9, #(32 * 8)] 
    mrs x10, elr_el1
    str x10, [x9, #(33 * 8)] 

    // 시스템 콜
    mov x0, x8
    ldr x1, [x9, #0]
    ldr x2, [x9, #8]
    ldr x3, [x9, #16]
    ldr x4, [x9, #24]
    ldr x5, [x9, #32]

    mrs x6, esr_el1
    lsr x6, x6, #26

    bl sync_handler_main
    
    ldr x9, =current_proc
    ldr x9, [x9]

    str x0, [x9, #0]

    ldp x0,  x1,  [x9, #(0 * 8)]
    ldp x2,  x3,  [x9, #(2 * 8)]
    ldp x4,  x5,  [x9, #(4 * 8)]
    ldp x6,  x7,  [x9, #(6 * 8)]
    ldr x8,       [x9, #(8 * 8)]
    ldp x11, x12, [x9, #(11 * 8)]
    ldp x13, x14, [x9, #(13 * 8)]
    ldp x15, x16, [x9, #(15 * 8)]
    ldp x17, x18, [x9, #(17 * 8)]
    ldp x19, x20, [x9, #(19 * 8)]
    ldp x21, x22, [x9, #(21 * 8)]
    ldp x23, x24, [x9, #(23 * 8)]
    ldp x25, x26, [x9, #(25 * 8)]
    ldp x27, x28, [x9, #(27 * 8)]
    ldp x29, x30, [x9, #(29 * 8)]

    ldr x10, [x9, #(31 * 8)] 
    msr sp_el0, x10
    
    ldr x10, [x9, #(32 * 8)] 
    msr spsr_el1, x10

    ldr x10, [x9, #(33 * 8)] 
    msr elr_el1, x10

    isb // 파이프라인 동기화

    ldr x10, [sp, #8]
    ldr x9, [sp]
    add sp, sp, #16

    eret

el0_a64_irq:

    sub sp, sp, #16
    stp x9, x10, [sp]

    // 단일 CPU 임시 scratch; SMP 전환 시 CPU별 영역으로 분리해야 함
    ldr x9, =__irq_scratch_start
    ldr x10, [sp]
    str x10, [x9]
    ldr x10, [sp, #8]
    str x10, [x9, #8]

    ldr x9, =current_proc
    ldr x9, [x9]

    stp x0,  x1,  [x9, #(0 * 8)]
    stp x2,  x3,  [x9, #(2 * 8)]
    stp x4,  x5,  [x9, #(4 * 8)]
    stp x6,  x7,  [x9, #(6 * 8)]
    str x8,       [x9, #(8 * 8)]
    ldr x10, =__irq_scratch_start
    ldr x10, [x10]
    str x10,      [x9, #(9 * 8)]
    ldr x10, =__irq_scratch_start
    ldr x10, [x10, #8]
    str x10,      [x9, #(10 * 8)]
    stp x11, x12, [x9, #(11 * 8)]
    stp x13, x14, [x9, #(13 * 8)]
    stp x15, x16, [x9, #(15 * 8)]
    stp x17, x18, [x9, #(17 * 8)]
    stp x19, x20, [x9, #(19 * 8)]
    stp x21, x22, [x9, #(21 * 8)]
    stp x23, x24, [x9, #(23 * 8)]
    stp x25, x26, [x9, #(25 * 8)]
    stp x27, x28, [x9, #(27 * 8)]
    stp x29, x30, [x9, #(29 * 8)]

    mrs x10, sp_el0
    str x10, [x9, #(31 * 8)]
    mrs x10, spsr_el1
    str x10, [x9, #(32 * 8)]
    mrs x10, elr_el1
    str x10, [x9, #(33 * 8)]

    add sp, sp, #16
    mov x0, x9
    b irq_handler_main

el0_a64_fiq:
    bl check_inf_loop
    b hang

el0_a64_serror:
    bl check_inf_loop
    b hang

hang:
    b hang