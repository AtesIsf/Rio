/* saves & restores user space data and jumps to the interrupt handling code */
# void usertrap(struct TrapFrame *data)

# assembly couldn't see the C declaration
.equ TRAP_FRAME_ADDR, 0x40000000

.globl usertrap

.align 4 # probably needed
usertrap:
    # move page table into sscratch -- makes it saveable later
    csrw sscratch, a0
    li a0, TRAP_FRAME_ADDR

    # save the struct TrapFrame

    sret

.globl userret
userret:
    sret
