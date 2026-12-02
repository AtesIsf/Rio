/* saves & restores user space data and jumps to the interrupt handling code */
// void usertrap(struct TrapFrame *data)

.globl usertrap

.align 4 // probably needed
usertrap:
    // move page table into sscratch -- makes it saveable later
    csrw sscratch, a0
    li a0, TRAP_FRAME_ADDR

    // save the struct TrapFrame

    ret

.globl userret
userret:
    sret
