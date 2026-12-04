#include <user/riostd.h>

/**
 * init is the first user space process created by the kernel. Conceptually,
 * this means to replicate UNIX pid 1. Every other user process should 
 * ideally descend from this.
 */

process init(void) {
    write("----------------\n");
    write(" Welcome to RIO \n");
    write("----------------\n");
    return OK;
}

