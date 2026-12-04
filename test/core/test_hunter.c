#include "check.h"

static process noop(void) {
    return OK;
}

static process sleeper(void) {
    sleep(100000);
    return OK;
}

static process waiter(uint64 s) {
    sem_wait((sid) s);
    return OK;
}

static bool in_state(pid p, enum proc_state st) {
    return validpid(p) && g_process_table[p].state == st;
}

// hunter.c: each scan ends in sem_wait(hunter_sem), so between kills the
// hunter is parked on its lobby (count -1), not spinning in the queue
static bool hunter_blocked(void) {
    return in_state(g_hunter, PROC_WAIT)
        && g_process_table[g_hunter].sem_id == hunter_sem
        && g_semaphores[hunter_sem].count == -1
        && !sched_queue_includes(g_hunter);
}

// kill frees stack, heap and the slot; roadmap 4.1 adds the kernel stack.
// The INT32_MAX hunter preempts inside kill, so all of it holds once kill
// returns: a second kfree of each page is ERR.
static bool kill_reaps(pid p, enum proc_state was) {
    if (!in_state(p, was)) {
        kill(p);
        return false;
    }
    struct ProcessTableEntry *e = &g_process_table[p];
    byte *stk = e->stack_base, *hp = e->heap_start, *ks = e->kernel_stack;
    int32 ns = e->n_stack_pages, nh = e->n_heap_pages;

    status_code k = kill(p);
    bool empty = e->state == PROC_EMPTY;
    bool freed = kfree(stk, ns) == ERR;
    freed &= kfree(hp, nh) == ERR;
    freed &= kfree(ks, 1) == ERR;
    return k == OK && empty && freed;
}

// one child per kill() case; each kill's scan also passes the others
static void kill_each_state(void) {
    sid s = -1;
    (void) sem_create(0, &s);
    pid su = create(noop, false, 10, 2, 3, "susp", 0);
    pid rd = create(noop, false, 10, 1, 1, "ready", 0);
    resume(rd); // below the runner: stays queued, never runs
    pid sl = create(sleeper, false, 100, 1, 1, "sleep", 0);
    resume(sl); // runs until it sleeps
    pid wt = create(waiter, false, 100, 1, 1, "wait", 1, (uint64) s);
    resume(wt); // runs until it blocks on s

    bool susp = kill_reaps(su, PROC_SUSP);
    // that scan passed three live procs: only zombies may be reaped
    bool spared = in_state(rd, PROC_READY) && in_state(sl, PROC_SLEEP)
               && in_state(wt, PROC_WAIT);
    bool ready = kill_reaps(rd, PROC_READY);
    bool asleep = kill_reaps(sl, PROC_SLEEP);
    bool waiting = kill_reaps(wt, PROC_WAIT);
    // su was the lowest EMPTY slot and nothing below it was freed since
    pid again = create(noop, false, 10, 1, 1, "again", 0);
    bool reused = validpid(su) && again == su;
    kill(again);
    sem_free(s);

    CHECK("hunter_reaps_killed_suspended", susp);
    CHECK("hunter_spares_live_procs", spared);
    CHECK("hunter_reaps_killed_ready", ready);
    CHECK("hunter_reaps_killed_sleeping", asleep);
    CHECK("hunter_reaps_killed_waiting", waiting);
    CHECK("hunter_reaped_slot_reused", reused);
}

// hunter.c skips pid 0 ("we never wanna check null proc"). Without the
// skip a zombie-marked null proc would turn EMPTY and be handed out by
// create, so the mark is undone right after one scan.
static void skips_null_proc(void) {
    enum proc_state st = g_process_table[0].state;
    g_process_table[0].state = PROC_ZOMBIE;
    pid bait = create(noop, false, 10, 1, 1, "bait", 0);
    status_code k = kill(bait); // a non-self kill runs one scan
    bool kept = g_process_table[0].state == PROC_ZOMBIE;
    g_process_table[0].state = st;

    CHECK("hunter_never_reaps_pid_0", k == OK && kept);
}

void test_hunter(void) {
    bool idle = hunter_blocked(); // after every exit in earlier files
    kill_each_state();
    skips_null_proc();
    CHECK("hunter_blocks_between_kills", idle && hunter_blocked());
}
