#include <rio.h>

/**
 * The main process of the kernel, created by the boot sequence. Calls the
 * init function and other kernel processes. Also keeps kernel processes
 * alive, just like init does so for user processes. The only exception is
 * that kmain keeps init alive as well even though it's a user process.
 */

process kmain() {
    // hunter process -- handles zombies
    pid hntr = create(hunter, false, INT32_MAX, 1, 1, "hunter", 0);
    register_immortal(hntr);
    resume(hntr);

    pid reader = create(uart_reader, false, 64, 1, 1, "uart reader", 0);
    register_immortal(reader);
    resume(reader);

    pid writer = create(uart_writer, false, 64, 1, 1, "uart writer", 0);
    register_immortal(writer);
    resume(writer);

    // init process -- userspace entry point
    // Ideally, init is the only user-space process created by the kernel
    pid init_id = create(init, true, 64, 1, 1, "init", 0);
    register_immortal(init_id);
    resume(init_id);

    unregister_immortal(curr_pid);
    return OK;
}
