#include <user/riostd.h>

/*
 * Worker for swarm -> intended for this file only
 */

static process zerg() {
    uint64 *ptr = (uint64 *) get_mem(4096 * 100); // should be freed automatically
    *(ptr + 256) = 0xdeadbeef;
    sleep(1'000);

    *(ptr + 1024) = 0xdeadbeef;
    sleep(1'000);

    *ptr = 0xdeadbeef;
    sleep(10'000);

    return OK;
}

/**
 * "Swarms" the memory subsystem, in order to stress test the page
 * migration system.
 */

process swarm() {
    for (int32 i = 0; i < 1'000'000; i++) {
        resume(create(zerg, 64, 1, 1, "zerg", 0));
        sleep(100);
    }
    return OK;
}
