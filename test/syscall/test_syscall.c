#include "check.h"
#include "user/ufix.h"

// User VAs (g_ufix_data slots, ufix_text) are passed as values only: the
// runner is on kernel_page_table, where 0xC000_xxxx is unmapped.
extern byte utext_start, utext_lma, udata_end, kernel_end;
extern uint64 g_ufix_data[UFIX_N];
uint64 ufix_text(void);

static const uint64 none[7];
static const uint64 kword = 0x5EC2E7; // kernel memory, U=0
// page-aligned: a leak prints exactly this line
alignas(4096) static const char leak[] = "  [LEAK] kernel page via write\n";

#define NAME ((uint64) &g_ufix_data[UFIX_NAME])
#define STATE(p) (g_process_table[p].state)

static pid ufix_run(enum ufix_slot fn, const uint64 a[7],
                    uint64 out[7], uint64 *r);

static struct TrapFrame *frame(pid p) {
    return (struct TrapFrame *) g_process_table[p].data.trap_frame_page;
}

static uint64 *udata(pid p) { // p's private copy of g_ufix_data
    return (uint64 *) (g_process_table[p].data.image_start
                       + ((byte *) g_ufix_data - &utext_start));
}

// U-mode entry published in slot s (static fns are not -G exported)
static void *ufn(enum ufix_slot s) {
    uint64 off = (byte *) &g_ufix_data[s] - &utext_start;
    return (void *) *(uint64 *) (&utext_lma + off);
}

// suspended U-mode proc that will run syscall(code, a)
static pid uproc(uint64 code, const uint64 a[7]) {
    int32 prio = g_process_table[curr_pid].priority;
    pid p = create(ufn(UFIX_FN_SYS), true, prio, 1, 1, "usys", 0);
    if (validpid(p)) {
        uint64 *d = udata(p);
        d[UFIX_CODE] = code;
        kmemcpy((byte *) &d[UFIX_A1], (byte *) a, 7 * sizeof(uint64));
        kmemcpy((byte *) &d[UFIX_NAME], (byte *) "kid", 4);
    }
    return p;
}

// run the suspended proc p: p once it exited (else ERR), a0 in *r
static pid urun(pid p, uint64 *r) {
    *r = (uint64) ERR;
    if (!validpid(p)) {
        return ERR;
    }
    uint64 *d = udata(p);
    resume(p);
    bool done = reaped(p);
    // shortcut: reads p's freed image like test_uproc.c; kfree does not
    // scrub and nothing kallocs before this read
    *r = d[UFIX_RET];
    return done ? p : ERR;
}

// syscall(code, a) from U-mode: p once it exited (else ERR), a0 in *r
static pid usys(uint64 code, const uint64 a[7], uint64 *r) {
    return urun(uproc(code, a), r);
}

// kill p and make sure the hunter reaped it
static void drop(pid p) {
    if (validpid(p)) {
        kill(p);
        reaped(p);
    }
}

static void getpid_returns_caller(void) {
    uint64 r;
    pid p = usys(SYS_GETPID, none, &r);

    CHECK("sys_getpid_returns_caller", validpid(p) && r == (uint64) p);
}

static void bad_codes_return_err(void) {
    uint64 r1, r2;
    pid p1 = usys(SYS_NCODES, none, &r1);
    pid p2 = usys(UINT64_MAX, none, &r2);

    CHECK("sys_bad_codes_return_err",
          validpid(p1) && (int64) r1 == ERR
          && validpid(p2) && (int64) r2 == ERR);
}

static void sem_ops_from_umode(void) {
    sid s;
    bool ok = sem_create(1, &s) == OK;
    if (ok) {
        uint64 a[7] = { (uint64) s }, r;
        pid p = usys(SYS_SEMWAIT, a, &r);
        ok = validpid(p) && r == OK && g_semaphores[s].count == 0;
        p = usys(SYS_SEMRELEASE, a, &r);
        ok = ok && validpid(p) && r == OK && g_semaphores[s].count == 1;
        p = usys(SYS_SEMFREE, a, &r);
        ok = ok && validpid(p) && r == OK
          && g_semaphores[s].state == SEM_FREE;
        if (g_semaphores[s].state != SEM_FREE) {
            sem_free(s);
        }
    }

    CHECK("sys_sem_ops_from_umode", ok);
}

// +15 ABI: a0 must be the sid, not a status_code-wide value
static void newsem_a0_is_sid(void) {
    uint64 r;
    pid p = usys(SYS_NEWSEM, (uint64[7]){ 1 }, &r);
    sem_free((sid) r);

    CHECK("sys_newsem_a0_is_sid", validpid(p) && r < N_SEM);
}

// +25 truncation: a 64-bit arg whose low 32 bits name w is not w
static void kill_rejects_wide_pid(void) {
    pid w = uproc(SYS_GETPID, none);
    uint64 r = 0;
    pid p = ERR;
    bool alive = false;
    if (validpid(w)) {
        uint64 a[7] = { (1UL << 32) | (uint32) w };
        p = usys(SYS_KILL, a, &r);
        alive = STATE(w) == PROC_SUSP;
    }
    drop(w);

    CHECK("sys_kill_rejects_wide_pid",
          validpid(p) && (int64) r == ERR && alive);
}

static void sleep_blocks_caller(void) {
    pid v = uproc(SYS_SLEEP, (uint64[7]){ 100000 });
    bool ok = validpid(v);
    if (ok) {
        resume(v);
        ok = STATE(v) == PROC_SLEEP;
        sleep_abort(v);
        drop(v);
    }

    CHECK("sys_sleep_blocks_caller", ok);
}

static void write_user_str_ok(void) {
    uint64 r;
    kputs("  [EXPECTED] U-mode write() prints kid, no [LEAK] line:");
    pid p = usys(SYS_WRITE, (uint64[7]){ NAME }, &r);
    kputs("");

    CHECK("sys_write_user_str_ok", validpid(p) && r == OK);
}

// +100 disclosure: write() of a kernel VA must not print it
static void write_rejects_kernel_va(void) {
    uint64 r;
    pid p = usys(SYS_WRITE, (uint64[7]){ (uint64) leak }, &r);
    kputs("");

    CHECK("sys_write_rejects_kernel_va", validpid(p) && (int64) r == ERR);
}

static void read_rejects_non_user_va(void) {
    uint64 r1, r2;
    pid p1 = usys(SYS_READ, (uint64[7]){ TRAP_FRAME_ADDR, 8 }, &r1);
    pid p2 = usys(SYS_READ, (uint64[7]){ (uint64) &kword, 8 }, &r2);

    CHECK("sys_read_rejects_non_user_va", validpid(p1) && validpid(p2)
          && (int64) r1 == ERR && (int64) r2 == ERR);
}

static void read_fills_user_buf(void) {
    kputs("  [EXPECTED] echo of the injected 'o':");
    if (!uart_inject("o\r")) {
        kputs("  [SKIP] sys_read_fills_user_buf: no UART loopback");
        return;
    }
    uint64 r;
    pid p = usys(SYS_READ, (uint64[7]){ NAME, 8 }, &r);
    kputs("");
    byte *b = (byte *) &udata(p)[UFIX_NAME]; // freed image, as in usys

    CHECK("sys_read_fills_user_buf", validpid(p) && r == OK
          && b[0] == 'o' && b[1] == 0 && b[2] == 'd');
}

static void getprocstate_reports_state(void) {
    uint64 r1 = 0, r2 = 0;
    pid w = uproc(SYS_GETPID, none);
    pid p1 = usys(SYS_GETPROCSTATE, (uint64[7]){ (uint64) w }, &r1);
    drop(w);
    bool empty = STATE(N_PROCS - 1) == PROC_EMPTY;
    pid p2 = usys(SYS_GETPROCSTATE, (uint64[7]){ N_PROCS - 1 }, &r2);

    CHECK("sys_getprocstate_reports_state", validpid(w) && empty
          && validpid(p1) && validpid(p2)
          && r1 == PROC_SUSP && r2 == PROC_EMPTY);
}

static void yield_returns_ok(void) {
    uint64 r;
    pid p = usys(SYS_YIELD, none, &r);

    CHECK("sys_yield_returns_ok", validpid(p) && r == OK);
}

static void listprocs_returns_ok(void) {
    uint64 r;
    kputs("  [EXPECTED] process table:");
    pid p = usys(SYS_LISTPROCS, none, &r);
    kputs("");

    CHECK("sys_listprocs_returns_ok", validpid(p) && r == OK);
}

// usys(SYS_CREATE, ...) with fn = ufix_text; the child (or ERR) in *c.
// ABI: a6 = arg count, a7 = pointer to the args array
static pid create_run(uint64 n, uint64 argv, pid *c, uint64 *r) {
    uint64 a[7] = { (uint64) ufix_text, 1, 1, 1, NAME, n, argv };
    pid p = usys(SYS_CREATE, a, r);
    *c = validpid(p) ? (pid) *r : ERR;
    return p;
}

static void create_enters_fn_and_keeps_name(void) {
    uint64 r;
    pid c, p = create_run(0, 0, &c, &r);
    const char *n = validpid(c) ? g_process_table[c].name : "";
    bool name = n[0] == 'k' && n[1] == 'i' && n[2] == 'd' && n[3] == 0;
    bool entry = validpid(c) && frame(c)->sepc == (uint64) ufix_text;
    drop(c);

    CHECK("sys_create_enters_fn", validpid(p) && entry);
    CHECK("sys_create_keeps_name", validpid(c) && name);
}

// +100 disclosure: a kernel VA passed as a user arg must not be read
static void create_args_no_kernel_read(void) {
    uint64 r;
    pid c, p = create_run(1, (uint64) &kword, &c, &r);
    bool leaked = validpid(c) && frame(c)->a0 == kword;
    drop(c);

    CHECK("sys_create_args_no_kernel_read", validpid(p) && !leaked);
}

// a0 = used_page_count() at the ecall, the caller's own pages
// included; reaping the caller hands all of them back
static void memusage_is_used_pages(void) {
    uint64 base = used_page_count(), r;
    pid u = uproc(SYS_MEMUSAGE, none);
    uint64 want = used_page_count();
    pid p = urun(u, &r);

    CHECK("sys_memusage_is_used_pages", validpid(p) && r == want);
    CHECK("sys_memusage_reap_restores", validpid(p)
          && used_page_count() == base);
}

// boot.s sets scounteren.TM; without it U-mode rdtime traps (panic)
static void uptime_reads_time(void) {
    int32 prio = g_process_table[curr_pid].priority;
    uint64 t0 = read_time(), r;
    pid p = urun(create(ufn(UFIX_FN_TIME), true, prio, 1, 1, "ut", 0),
                 &r);

    CHECK("user_uptime_reads_time",
          validpid(p) && t0 <= r && r <= read_time());
}

static void migrate_rejects_non_user_va(void) {
    uint64 base = used_page_count(), r = 0;
    pid p = usys(SYS_MIGRATE, (uint64[7]){ TRAP_FRAME_ADDR, 1 }, &r);

    CHECK("sys_migrate_rejects_non_user_va",
          validpid(p) && (int64) r == ERR && used_page_count() == base);
}

static void migrate_rejects_wide_n_pages(void) {
    uint64 r = 0;
    uint64 a[7] = { (uint64) &udata_end, (1UL << 32) | 1 };
    pid p = usys(SYS_MIGRATE, a, &r);

    CHECK("sys_migrate_rejects_wide_n_pages",
          validpid(p) && (int64) r == ERR);
}

static void migrate_image_reap_restores(void) {
    uint64 base = used_page_count(), r = 0;
    pid p = usys(SYS_MIGRATE, (uint64[7]){ (uint64) &utext_start, 1 }, &r);

    CHECK("sys_migrate_image_reap_restores",
          validpid(p) && used_page_count() == base);
}

static void migrate_wrapper_contract(void) {
    uint64 r = 0, out[7] = {};
    uint64 a1[7] = { 0, 1, 0 };
    pid p1 = ufix_run(UFIX_FN_MIG, a1, nullptr, &r);
    CHECK("migrate_null_returns_err", validpid(p1) && (int64) r == ERR);

    uint64 a2[7] = { (uint64) &udata_end + 128, 1, 1 };
    pid p2 = ufix_run(UFIX_FN_MIG, a2, out, &r);
    CHECK("migrate_unaligned_preserves_data",
          validpid(p2) && (int64) r == OK && out[3] == 0x5A5A'A5A5);

    uint64 a3[7] = { (uint64) &udata_end + 128, 2, 0 };
    pid p3 = ufix_run(UFIX_FN_MIG, a3, nullptr, &r);
    CHECK("migrate_partial_unmapped_err",
          validpid(p3) && (int64) r == ERR);
}

void test_syscall(void) {
    getpid_returns_caller();
    bad_codes_return_err();
    sem_ops_from_umode();
    newsem_a0_is_sid();
    kill_rejects_wide_pid();
    sleep_blocks_caller();
    write_user_str_ok();
    write_rejects_kernel_va();
    read_rejects_non_user_va();
    read_fills_user_buf();
    getprocstate_reports_state();
    yield_returns_ok();
    listprocs_returns_ok();
    create_enters_fn_and_keeps_name();
    create_args_no_kernel_read();
    memusage_is_used_pages();
    uptime_reads_time();
    migrate_rejects_non_user_va();
    migrate_rejects_wide_n_pages();
    migrate_image_reap_restores();
    migrate_wrapper_contract();
}

// +50 panic: the kernel must read a user-VA arg through the user's table
void test_syscall_tail(void) {
    uint64 r;
    pid c, p = create_run(1, (uint64) &g_ufix_data[0], &c, &r);
    bool ok = validpid(p) && validpid(c) && frame(c)->a0 == 0x5EED;
    drop(c);

    CHECK("sys_create_passes_user_args", ok);
}

static pid ufix_run(enum ufix_slot fn, const uint64 a[7],
                    uint64 out[7], uint64 *r) {
    int32 prio = g_process_table[curr_pid].priority;
    pid p = create(ufn(fn), true, prio, 1, 1, "ufix", 0);
    if (validpid(p)) {
        kmemcpy((byte *) &udata(p)[UFIX_A1], (byte *) a,
                7 * sizeof(uint64));
    }
    pid res = urun(p, r);
    if (out != nullptr && validpid(p)) {
        kmemcpy((byte *) out, (byte *) &udata(p)[UFIX_A1],
                7 * sizeof(uint64));
    }
    return res;
}

void test_heap_tail(void) {
    uint64 base = used_page_count(), r = 0, out[7] = {};
    uint64 a[7] = { 2 * PAGE_SIZE, 0 };
    pid p = ufix_run(UFIX_FN_HEAP, a, out, &r);
    bool ptr_ok = validpid(p) && r != 0 && (int64) r != ERR;
    CHECK("sys_getmem_returns_user_ptr", ptr_ok);
    bool rw_ok = ptr_ok && out[2] == 0x5A && out[3] == 0xA5
              && (int64) out[4] == OK;
    CHECK("uproc_demand_page_heap_rw", rw_ok);
    // security: freshly demand-paged page must be zero-filled
    CHECK("uproc_demand_page_zeroed", rw_ok && out[5] == 0);
    CHECK("uproc_heap_reap_restores",
          validpid(p) && used_page_count() == base);

    pid p_get = usys(SYS_GETMEM, (uint64[7]){ (uint64) -PAGE_SIZE }, &r);
    CHECK("sys_getmem_rejects_huge", validpid(p_get) && r == 0);

    uint64 r1 = 0, r2 = 0;
    pid pf1 = usys(SYS_FREEMEM, (uint64[7]){ (uint64) -PAGE_SIZE }, &r1);
    pid pf2 = usys(SYS_FREEMEM,
                   (uint64[7]){ (uint64) INT64_MAX + 1 }, &r2);
    CHECK("sys_freemem_rejects_huge",
          validpid(pf1) && r1 == 0 && validpid(pf2) && r2 == 0);

    uint64 ak[7] = { (uint64) &kernel_end };
    CHECK("uproc_read_kernel_end_kills",
          validpid(ufix_run(UFIX_FN_PEEK, ak, nullptr, &r)));

    uint64 ao[7] = { (uint64) &udata_end + PAGE_SIZE };
    CHECK("uproc_heap_oob_kills",
          validpid(ufix_run(UFIX_FN_PEEK, ao, nullptr, &r)));

    uint64 az[7] = { PAGE_SIZE, 1, (uint64) &udata_end };
    pid pz = ufix_run(UFIX_FN_HEAP, az, nullptr, &r);
    CHECK("uproc_zero_heap_fault_kills",
          validpid(pz) && (int64) r == OK);
}
