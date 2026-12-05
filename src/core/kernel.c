
/**
 * Entry point for the RIO kernel
 */

#include <rio.h>

/**
 * Entry point for Rio, initializes necessary structs and calls the
 * init process. Also serves as the NULL process afterwards.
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
    uart_init();

    // enable interrupts (moved here from interrupts_init())
    write_sstatus(SSTATUS_SIE);
    
    // the kmain process will have priority 64
    resume(create(kmain, false, 64, 1, 1, "kmain", 0));

    // this basically also becomes the NULL process
    while (true);
}
