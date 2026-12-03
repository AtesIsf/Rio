# Since standard cswtch saves registers s0-s11, we need a wrapper to ensure
# these registers actually end up as the function arguments when a process
# is run for the first time.
#
# void first_user_run()
#

.equ TRAP_FRAME_ADDR, 0x40000000

.globl first_user_run
first_user_run:
    call prepare_return        # C: fill frame, stvec, sstatus, sepc, satp
    li   a0, TRAP_FRAME_ADDR   # userret expects the frame pointer in a0
    j    userret               # restores user regs from frame, then sret
