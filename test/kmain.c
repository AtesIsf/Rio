#include "check.h"

// Test build: the Makefile links this in place of src/core/kmain.c. Same
// boot order; init is test/init.c's runner, kernel code, so it starts as
// a kernel thread (user_space = false) instead of in U-mode.

pid g_hunter = -1;

process kmain(void) {
    // hunter process -- handles zombies
    g_hunter = create(hunter, false, INT32_MAX, 1, 1, "hunter", 0);
    resume(g_hunter);

    resume(create(uart_reader, false, 64, 1, 1, "uart_reader", 0));
    resume(create(uart_writer, false, 64, 1, 1, "uart_writer", 0));

    resume(create(init, false, 64, 1, 1, "init", 0));

    return OK;
}
