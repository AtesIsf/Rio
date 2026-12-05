#include "check.h"

// Test build: the Makefile links this in place of src/core/kmain.c. Same
// boot order; init is test/init.c's runner, kernel code, so it starts as
// a kernel thread (user_space = false) instead of in U-mode.

pid g_hunter = -1;
pid g_reader = -1;
pid g_kmain = -1;
int32 g_kmain_starts = 0;

process kmain(void) {
    g_kmain = curr_pid;
    // the null process restarts a dead kmain: start the suite only once
    if (g_kmain_starts++ == 0) {
        // hunter process -- handles zombies
        g_hunter = create(hunter, false, INT32_MAX, 1, 1, "hunter", 0);
        resume(g_hunter);

        g_reader = create(uart_reader, false, 64, 1, 1, "uart_reader", 0);
        resume(g_reader);
        resume(create(uart_writer, false, 64, 1, 1, "uart_writer", 0));

        resume(create(init, false, 64, 1, 1, "init", 0));
    }

    // stay alive like src/core/kmain.c, so pid 0 never restarts it
    while (true) {
        yield();
    }
    return OK;
}
