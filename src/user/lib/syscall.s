# status_code syscall(enum SyscallCode code)

.globl syscall
syscall:
    # move param to a7 -> syscall argument
    mv a7, a0

    ecall
    ret
