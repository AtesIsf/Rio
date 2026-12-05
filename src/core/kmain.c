#include <rio.h>

/**
 * The main process of the kernel, created by the boot sequence. Calls the
 * init function and other kernel processes.
 */

process kmain() {
    // hunter process -- handles zombies
    resume(create(hunter, false, INT32_MAX, 1, 1, "hunter", 0));

    resume(create(uart_reader, false, 64, 1, 1, "uart_reader", 0));
    resume(create(uart_writer, false, 64, 1, 1, "uart_writer", 0));

    // init process -- userspace entry point
    // Ideally, init is the only user-space process created by the kernel
    resume(create(init, true, 64, 1, 1, "init", 0));

    return OK;
}
