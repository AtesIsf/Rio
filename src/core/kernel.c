
/**
 * Entry point for the RIO kernel
 */

#include <rio.h>

/**
 * Entry point for Rio, initializes necessary structs and calls the
 * main process. Also serves as the NULL process afterwards.
 */

[[noreturn]]
void __kentry(void) {
    mem_init();
    interrupts_init();
    vm_init();
    process_table_init();
    lobby_init();
    semaphore_init();
    delta_init();
    sched_queue_init();
    clock_init();

    // enable interrupts (moved here from interrupts_init())
    write_sstatus(SSTATUS_SIE);

    // the init process (main) will have priority 64
    resume(create(main, 64, 1, 1, "main", 0));
    yield();

    // this basically also becomes the NULL process
    while (true);
}
