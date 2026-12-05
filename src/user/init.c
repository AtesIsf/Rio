#include <user/riostd.h>
#include <user/shell.h>

/**
 * init is the first user space process created by the kernel. Conceptually,
 * this means to replicate UNIX pid 1. Every other user process should 
 * ideally descend from this.
 */

process init(void) {
    pid shell_id = create(rio_shell, 64, 1, 1, "rio_shell", 0);
    resume(shell_id);
    yield();

    while (true) {
        // PROC_EMPTY, defined in kernel space
        if (procstate(shell_id) == 4) {
            shell_id = create(rio_shell, 64, 1, 1, "rio_shell", 0);
            resume(shell_id);
        }
        yield();
    }

    return OK;
}

