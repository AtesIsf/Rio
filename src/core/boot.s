/* Setting up the stack then jumping to the kernel */
/* Taken from the OSDev wiki */

.section .init

.option norvc

.type start, @function
.global start
start:
	.cfi_startproc
	
.option push
.option norelax
	la gp, global_pointer
.option pop
	
	/* Reset satp */
	csrw satp, zero
	
	/* Setup stack */
	la sp, stack_top
	
	/* Clear the BSS section */
	la t5, bss_start
	la t6, bss_end
bss_clear:
	sd zero, (t5)
	addi t5, t5, 8
	bltu t5, t6, bss_clear
	
    /* give S/U modes full RAM access */
    li t0, 0x3fffffffffffff
    csrw pmpaddr0, t0
    li t0, 0x0f
    csrw pmpcfg0, t0

    /* let s-mode handle interrupts */
    li t0, 0xffff
    csrw medeleg, t0
    csrw mideleg, t0

    /* enable interrupts in the SIE register */
    /* this was done in C in xv6, but I didn't wanna do that */
    li t0, (1 << 5) # enable supervisor timer interrupts
    csrs sie, t0
    li t0, (1 << 9) # enable supervisor external interrupts
    csrs sie, t0

    /* let s-mode access the hardware clock */
    /* this was done in C in xv6, but I didn't wanna do that */

    # supervisor timer counter enable
    li t0, (1 << 63) # MENVCFG_STCE in xv6
    csrs menvcfg, t0

    # allow s-mode (and u-mode) to read the timer
    li t0, 2
    csrs mcounteren, t0
    csrs scounteren, t0

    /* set mstatus.MPP to S-mode */
    csrr t0, mstatus
    li t1, ~(3 << 11)
    and t0, t0, t1
    li t1, (1 << 11)
    or t0, t0, t1
    csrw mstatus, t0

    /* set mepc and jump with mret */
    la t0, __kentry
    csrw mepc, t0
    mret
	
	.cfi_endproc

.end
