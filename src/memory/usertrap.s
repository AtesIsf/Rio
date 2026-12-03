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
    
    sd ra, 16(a0)
    sd sp, 24(a0)
    sd gp, 32(a0)
    sd tp, 40(a0)
    sd t0, 48(a0)
    sd t1, 56(a0)
    sd t2, 64(a0)
    sd s0, 72(a0)
    sd s1, 80(a0)
    # sd a0, 88(a0)   
    sd a1, 96(a0)
    sd a2, 104(a0)
    sd a3, 112(a0)
    sd a4, 120(a0)
    sd a5, 128(a0)
    sd a6, 136(a0)
    sd a7, 144(a0)
    sd s2, 152(a0)
    sd s3, 160(a0)
    sd s4, 168(a0)
    sd s5, 176(a0)
    sd s6, 184(a0)
    sd s7, 192(a0)
    sd s8, 200(a0)
    sd s9, 208(a0)
    sd s10, 216(a0)
    sd s11, 224(a0)
    sd t3, 232(a0)
    sd t4, 240(a0)
    sd t5, 248(a0)
    sd t6, 256(a0)

    # sepc -> cant be done before t0 was saved
    csrr t0, sepc
    sd t0, 8(a0)

    # now, load in a0 into the trapframe
    csrr t0, sscratch
    sd t0, 88(a0)

    # intialize kernel sp
    ld sp, 0(a0)
    
    # after multicore, let tp hold the hartid

    # unlike xv6, no need to switch page tables
    # load interrupt handler address, which is kernel_trap in the trapframe
    ld t0, 264(a0)
    jalr t0
    
# returns from the user interrupt handler back to user space
.globl userret
userret:
# "RISC-V does not guarantee that stores to instruction memory will be made
# visible to instruction fetches on a RISC-V hart until that hart executes a
# FENCE.I instruction. A FENCE.I instruction ensures that a subsequent
# instruction fetch on a RISC-V hart will see any previous data stores already
# visible to the same RISC-V hart."
# (riscv-unprivileged.pdf, Ch. 5 "Zifencei" Extension, PDF p.65)
    fence.i
    li a0, TRAP_FRAME_ADDR

    ld ra, 16(a0)
    ld sp, 24(a0)
    ld gp, 32(a0)
    ld tp, 40(a0)
    ld t0, 48(a0)
    ld t1, 56(a0)
    ld t2, 64(a0)
    ld s0, 72(a0)
    ld s1, 80(a0)
    # ld a0, 88(a0)   
    ld a1, 96(a0)
    ld a2, 104(a0)
    ld a3, 112(a0)
    ld a4, 120(a0)
    ld a5, 128(a0)
    ld a6, 136(a0)
    ld a7, 144(a0)
    ld s2, 152(a0)
    ld s3, 160(a0)
    ld s4, 168(a0)
    ld s5, 176(a0)
    ld s6, 184(a0)
    ld s7, 192(a0)
    ld s8, 200(a0)
    ld s9, 208(a0)
    ld s10, 216(a0)
    ld s11, 224(a0)
    ld t3, 232(a0)
    ld t4, 240(a0)
    ld t5, 248(a0)
    ld t6, 256(a0)

    ld a0, 88(a0)   

    sret
