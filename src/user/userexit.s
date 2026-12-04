# Where user processes come after they exit
# a0 already holds the function's return thanks to create

.globl user_proc_exit
user_proc_exit:
    li a0, 0 # SYS_EXIT
    ecall
    j .
