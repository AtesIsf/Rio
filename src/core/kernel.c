
/**
 * Entry point for the RIO kernel
 */

#include <rio.h>

/**
 * Entry point for Rio, initializes necessary structs and calls the
 * init process. Also serves as the NULL process afterwards.
 * This takes pid 0 and is unkillable using kill.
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
    pid kmain_id = create(kmain, false, 64, 1, 1, "kmain", 0);
    register_immortal(kmain_id);
    resume(kmain_id);

    // this basically also becomes the NULL process
    while (true) {
        __asm__ volatile("wfi"); // low power mode until interrupt
    }
}
