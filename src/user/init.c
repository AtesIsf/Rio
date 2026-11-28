/**
 * init is the first process (like UNIX PID 1) created by the entry point.
 * Every other process descends from it.
 */

#include <user/riostd.h>

process init(void) {
    return OK;
}

