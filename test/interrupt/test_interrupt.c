#include "check.h"

static bool sie(void) {
    return (read_sstatus() & SSTATUS_SIE) != 0;
}

static void nesting(void) {
    intmask outer = interrupt_save();
    bool off1 = !sie();
    intmask inner = interrupt_save();
    bool off2 = !sie();
    interrupt_restore(inner);
    bool off3 = !sie();
    interrupt_restore(outer);
    bool on = sie();

    CHECK("sie_save_restore_nesting", off1 && off2 && off3 && on);
}

// Every early-return path must give back the SIE state it found.
static bool errors_keep(bool want) {
    sid s = -1;
    bool ok = true;

#define STEP(call) do { ok &= ((call) == ERR) && (sie() == want); } while (0)
    ok &= kalloc(0) == nullptr && sie() == want;
    ok &= kalloc(RAM_SIZE / PAGE_SIZE + 1) == nullptr && sie() == want;
    STEP(kfree(nullptr, 1));
    STEP(create(nullptr, false, 10, 1, 1, "x", 0));
    STEP(resume(-1));
    STEP(kill(-1));
    STEP(scheduler_add(-1));
    STEP(scheduler_remove(-1));
    STEP(sem_create(-1, &s));
    STEP(sem_wait(-1));
    STEP(sem_release(-1));
    STEP(sem_free(-1));
    STEP(sem_abort(-1, 0));
    STEP(sleep_abort(-1));
    STEP(unsleep(-1));
    ok &= grow_heap(nullptr, PAGE_SIZE) == nullptr && sie() == want;
#undef STEP
    return ok;
}

static void errors_with_sie_on(void) {
    bool start_on = sie();
    intmask mask = start_on ? SSTATUS_SIE : 0;
    bool ok = errors_keep(true);
    interrupt_restore(mask);
    CHECK("syscall_errors_keep_sie_on", start_on && ok);
}

static void errors_with_sie_off(void) {
    intmask mask = interrupt_save();
    bool ok = errors_keep(false);
    interrupt_restore(mask);
    CHECK("syscall_errors_keep_sie_off", ok);
}

static void irq_table_wired(void) {
    void **t = interrupt_handler_table;

    CHECK("irq_table_wired",
          t[IRQ_UNKNOWN] == nullptr &&
          t[IRQ_CLOCK] == (void *) handler_clock &&
          t[IRQ_LOAD_FAULT] == (void *) handler_load_fault &&
          t[IRQ_STORE_FAULT] == (void *) handler_store_fault &&
          t[IRQ_SYSCALL] == (void *) handler_syscall);
}

static void get_irq_pf_codes(void) {
    intmask m = interrupt_save();
    uint64 old = read_scause();
    write_scause(SCAUSE_LOAD_PF);
    irq ld = get_irq();
    write_scause(SCAUSE_STORE_PF);
    irq st = get_irq();
    write_scause(old);
    interrupt_restore(m);

    CHECK("get_irq_pf_codes",
          ld == IRQ_LOAD_FAULT && st == IRQ_STORE_FAULT);
}

void test_interrupt(void) {
    nesting();
    errors_with_sie_on();
    errors_with_sie_off();
    irq_table_wired();
    get_irq_pf_codes();
}
