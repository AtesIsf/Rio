#include <user/riostd.h>
#include <user/shell.h>

/**
 * init is the first user space process created by the kernel. Conceptually,
 * this means to replicate UNIX pid 1. Every other user process should 
 * ideally descend from this.
 */

process init(void) {
    status_code result = OK;

    result = resume(create(rio_shell, 64, 1, 1, "rio_shell", 0));

    return result;
}

