#include "check.h"

int32 g_pass = 0;
int32 g_fail = 0;

bool reaped(pid p) {
    if (!validpid(p)) {
        return false;
    }
    enum ProcState *st = &g_process_table[p].state;
    // a same-priority printer costs ~1 yield per char (writer handoff)
    // yields let a signaled hunter (or a stuck p) run; bounded so a
    // reaping bug fails a CHECK instead of hanging the suite
    for (int32 i = 0; i < 1024 && *st != PROC_EMPTY; i++) {
        yield();
    }
    bool ok = *st == PROC_EMPTY;
    // cleanup: a live p is killed (kill reaps it); a zombie gets the
    // hunter re-signaled with the release kill() sends
    if (!ok && kill(p) == ERR) {
        sem_release(hunter_sem);
    }
    return ok;
}

// test/kmain.c starts this as a kernel thread in place of the user init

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
    test_hunter(); // after the kernel-thread exits above
    test_memory();
    test_vm();
    test_migration();
    test_kprint(); // may crash the kernel
    test_uvm();
    test_uproc(); // runs U-mode code: a defect here may panic
    test_syscall(); // U-mode syscalls: no rdtime access (scounteren) panics

    kputs("\n============================");
    kputs("    TEST RESULT SUMMARY    ");
    kputs("============================");
    kprintf("  Verified Invariants:\t%d\n", g_pass);
    kprintf("  Defects Exposed:\t%d\n", g_fail);
    kputs("============================");

    kputs("  [RUN] null process dispatch (a hang here is a defect)");
    test_null_proc(); // may hang
    kputs("  [RUN] U-mode create() with 1 arg (a panic here is a defect)");
    test_syscall_tail(); // last: may panic
    kputs("  [RUN] U-mode heap/demand-paging tail (may hang or panic)");
    test_heap_tail();
    kputs("  [RUN] page migration tail (may panic)");
    test_migration_tail();

    *FINISHER = g_fail ? FINISH_FAIL : FINISH_PASS;
    while (true);
}
