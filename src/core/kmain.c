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
    resume(hntr);

    pid reader = create(uart_reader, false, 64, 1, 1, "uart reader", 0);
    resume(reader);

    pid writer = create(uart_writer, false, 64, 1, 1, "uart writer", 0);
    resume(writer);

    // init process -- userspace entry point
    // Ideally, init is the only user-space process created by the kernel
    pid init_id = create(init, true, 64, 1, 1, "init", 0);
    resume(init_id);

    while (true) {
        if (g_process_table[hntr].state == PROC_EMPTY) {
            hntr = create(hunter, false, INT32_MAX, 1, 1, "hunter", 0);
            resume(hntr);
        }
        if (g_process_table[reader].state == PROC_EMPTY) {
            reader = create(uart_reader, false, 64, 1, 1, "uart reader", 0);
            resume(reader);
        }
        if (g_process_table[writer].state == PROC_EMPTY) {
            writer = create(uart_writer, false, 64, 1, 1, "uart writer", 0);
            resume(writer);
        }

        // only exception: init is a user proc but kmain keeps it alive
        if (g_process_table[init_id].state == PROC_EMPTY) {
            init_id = create(init, true, 64, 1, 1, "init", 0);
            resume(init_id);
        }

        yield();
    }

    return OK;
}
