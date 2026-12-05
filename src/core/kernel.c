
/**
 * Entry point for the RIO kernel
 */

#include <rio.h>

/**
 * Entry point for Rio, initializes necessary structs and calls the
 * init process. Also serves as the NULL process afterwards.
 *
 * This takes pid 0 and is unkillable using kill. Also, the NULL process
 * is the final layer of security: it keeps kmain alive, just like init and
 * kmain do for their child procs.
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
    pid kmain_pid = create(kmain, false, 64, 1, 1, "kmain", 0);
    resume(kmain_pid);

    // this basically also becomes the NULL process
    while (true) {
        // this can only run if kmain is dead, so we don't have to check state
        kmain_pid = create(kmain, false, 64, 1, 1, "kmain", 0);
        resume(kmain_pid);
    }
}
