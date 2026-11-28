/**
 * main is the init process (like UNIX PID 1) created by the entry point.
 * Every other process descends from it.
 */

#include <rio.h>

process main(void) {
    kputs("----------------");
    kputs(" Welcome to RIO ");
    kputs("----------------");

    return OK;
}

