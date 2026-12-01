#include "check.h"

int32 g_pass = 0;
int32 g_fail = 0;

process init(void) {
    kputs("============================");
    kputs("    RIO KERNEL TEST SUITE   ");
    kputs("============================");

    kputs("\n[+] Subsystem Unit Tests:");

    test_lobby();
    test_klib();
    test_interrupt();
    test_process();
    test_scheduler();
    test_semaphore();
    test_timed();
    test_memory();
    test_vm();
    test_kprint(); // may crash the kernel
    test_uvm(); // last: user_vm_init panics until Phase 0.2

    kputs("\n============================");
    kputs("    TEST RESULT SUMMARY    ");
    kputs("============================");
    kprintf("  Verified Invariants:\t%d\n", g_pass);
    kprintf("  Defects Exposed:\t%d\n", g_fail);
    kputs("============================");

    *FINISHER = g_fail ? FINISH_FAIL : FINISH_PASS;
    return OK;
}
