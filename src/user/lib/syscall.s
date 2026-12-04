#
# The RIO syscall standard:
#
# a0        -> syscall number
# a1 - a7   -> first 7 arguments
#

.globl syscall
syscall:
    # a0 already has the syscall number
    
    # a1 already has the first argument
    ld a2, 8(a1)
    ld a3, 16(a1)
    ld a4, 24(a1)
    ld a5, 32(a1)
    ld a6, 40(a1)
    ld a7, 48(a1)

    ecall
    ret
