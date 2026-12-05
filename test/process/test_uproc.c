#include "check.h"

// U-mode code from test/user/fixture.c, linked at 0xC000_xxxx. The
// runner's kernel table does not map it: take addresses, never deref.
extern byte utext_start, utext_lma;
extern uint64 g_ufix_data[];
uint64 ufix_text(void);
uint64 ufix_bump(void);
void ufix_poke(void);

uint64 g_kcanary = 0x600D; // kernel .data (U=0); ufix_poke stores to it

static struct TrapFrame *frame(pid p) {
    return (struct TrapFrame *) g_process_table[p].data.trap_frame_page;
}

// at the runner's priority, a stuck proc is round-robined out instead of
// hanging the suite; true once p has exited and the hunter reaped it
static bool exited(pid p) {
    resume(p);
    return reaped(p);
}

static pid new_uproc(void *fn) {
    int32 prio = g_process_table[curr_pid].priority;
    return create(fn, true, prio, 1, 1, "u", 0);
}

// roadmap Phase 2.2: a new user process has its args in tf->a0..a7
static void args_in_frame(void) {
    pid p = create(ufix_text, true, 10, 1, 1, "uarg", 8, (uint64) 1,
                   (uint64) 2, (uint64) 3, (uint64) 4, (uint64) 5,
                   (uint64) 6, (uint64) 7, (uint64) 8);
    struct TrapFrame *f = validpid(p) ? frame(p) : nullptr;
    bool ok = f != nullptr && f->a0 == 1 && f->a1 == 2 && f->a2 == 3
           && f->a3 == 4 && f->a4 == 5 && f->a5 == 6 && f->a6 == 7
           && f->a7 == 8;
    kill(p);

    CHECK("uproc_args_in_trap_frame_a0_a7", ok);
}

// roadmap Phase 2.3: args 9+ go through the stack's physical address and
// the user gets the matching virtual sp (psABI: arg 9 at sp, 16-aligned)
static void stack_args(void) {
    pid p = create(ufix_text, true, 10, 1, 1, "uarg", 10, (uint64) 1,
                   (uint64) 2, (uint64) 3, (uint64) 4, (uint64) 5,
                   (uint64) 6, (uint64) 7, (uint64) 8, (uint64) 9,
                   (uint64) 10);
    bool ok = validpid(p);
    if (ok) {
        uint64 *top = (uint64 *) (g_process_table[p].stack_base + PAGE_SIZE);
        ok = frame(p)->sp == MAX_VIRT_ADDR - 16 && top[-2] == 9
          && top[-1] == 10;
    }
    kill(p);

    CHECK("uproc_stack_args_match_user_sp", ok);
}

// roadmap 2.2/2.4/2.5: sret enters fn in U-mode (SPP = 0, SPIE = 1), its
// return runs the user_proc_exit stub (a0 = SYS_EXIT) and the runner
// comes back on kernel_page_table
static void runs_and_exits(void) {
    uint64 off = (byte *) &g_ufix_data[1] - &utext_start;
    pid p = new_uproc(ufix_bump);
    CHECK("uproc_create", validpid(p));
    if (!validpid(p)) {
        return;
    }
    struct TrapFrame *f = frame(p);
    uint64 *mine = (uint64 *) (g_process_table[p].data.image_start + off);
    struct ProcessTableEntry *e = &g_process_table[p];
    byte *root = (byte *) e->page_table_root, *img = e->data.image_start;
    byte *ks = e->kernel_stack, *stk = e->stack_base, *hp = e->heap_start;
    int32 n = (int32) e->data.n_pages;

    bool done = exited(p);
    // shortcut: reads p's freed pages; kfree does not scrub and nothing
    // kallocs between p's exit and these reads
    bool stub = done && f->a0 == SYS_EXIT;
    bool priv = done && *mine == 0xC0DF
             && *(uint64 *) (&utext_lma + off) == 0xC0DE;
    uint64 st = g_process_table[p].ctx.sstatus;
    // roadmap Phase 4.1: exit frees the user pages, tables, image, kernel
    // stack and trap frame; a second kfree of a freed page is ERR
    bool freed = kfree(root, 1) == ERR;
    freed &= kfree(img, n) == ERR;
    freed &= kfree((byte *) f, 1) == ERR;
    freed &= kfree(ks, 1) == ERR;
    freed &= kfree(stk, 1) == ERR;
    freed &= kfree(hp, 1) == ERR;

    CHECK("uproc_return_exits_via_stub", stub);
    CHECK("uproc_sret_to_umode_spie",
          done && (st & SSTATUS_SPP) == 0 && (st & SSTATUS_SPIE) != 0);
    CHECK("uproc_udata_write_private", priv);
    CHECK("uproc_runner_back_on_kernel_table",
          read_satp() == INIT_SATP(kernel_page_table));
    CHECK("uproc_sys_exit_frees_everything", done && freed);
}

// a U-mode store to kernel memory (U=0) page faults and kills only that
// process (interrupt.c:131-136). Its "Page Fault" report is expected.
static void kernel_store_kills(void) {
    pid p = new_uproc(ufix_poke);
    kputs("  [EXPECTED] page fault below: U-mode store to kernel memory");
    bool done = validpid(p) && exited(p);

    CHECK("uproc_kernel_store_faults_and_kills",
          done && g_kcanary == 0x600D);
}

void test_uproc(void) {
    args_in_frame();
    stack_args();
    runs_and_exits();
    kernel_store_kills();
}

// roadmap Phase 2.5: the null process runs on kernel_page_table. With
// only pid 0 ready, sleeping dispatches it (first time since boot); a bad
// satp faults forever there, so init.c runs this last. When it runs, it
// restarts kmain (kernel.c); the restart is the proof it ran
void test_null_proc(void) {
    // both always READY at priority 64: pid 0 is never alone with them
    kill(g_reader);
    kill(g_kmain);
    bool alone = g_sched_queue[SCHED_QUEUE_HEAD].next == 0
              && g_sched_queue[0].next == SCHED_QUEUE_TAIL;
    int32 starts = g_kmain_starts;
    status_code s = alone ? sleep(1) : ERR;
    bool ran = g_kmain_starts == starts + 1;

    CHECK("null_proc_runs_on_kernel_table", s == OK && ran
          && read_satp() == INIT_SATP(kernel_page_table));
    CHECK("null_proc_restarts_kmain", ran && validpid(g_kmain)
          && g_process_table[g_kmain].state != PROC_EMPTY);
}
