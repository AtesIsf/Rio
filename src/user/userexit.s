# Where user processes come after they exit
# a0 already holds the function's return thanks to create

.globl user_proc_exit
user_proc_exit:
    li a7, 1 # let sys_exit be 1, will be defined in more detail later
    ecall
    j .
