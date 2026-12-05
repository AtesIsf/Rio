#include "check.h"

// 16550 registers; loopback (MCR bit 4) routes TX bytes back into RX
#define UART(off) (*(volatile unsigned char *) (UART_ADDR + (off)))
static constexpr int32 FCR = 2;
static constexpr int32 MCR = 4;
static constexpr int32 LSR = 5;
static constexpr uint8 FIFO_ON_RESET = 0x07;
static constexpr uint8 LOOPBACK = 0x10;
static constexpr uint8 DATA_READY = 0x01;
static constexpr int32 FIFO_LEN = 16;

static bool was_ready;

// raw mode: the reader would steal looped-back bytes
static intmask cap_begin(void) {
    intmask mask = interrupt_save();
    was_ready = uart_ready;
    uart_ready = false;
    UART(FCR) = FIFO_ON_RESET;
    UART(MCR) = LOOPBACK;
    return mask;
}

static bool cap_end(intmask mask, const char *want) {
    char got[FIFO_LEN + 1];
    int32 n = 0;
    while (n < FIFO_LEN && (UART(LSR) & DATA_READY)) {
        got[n++] = UART(0);
    }
    got[n] = '\0';
    UART(MCR) = 0;
    UART(FCR) = 0;
    uart_ready = was_ready;
    interrupt_restore(mask);

    int32 i = 0;
    while (got[i] != '\0' && got[i] == want[i]) i++;
    return got[i] == want[i];
}

// no FCR write at the end: toggling FIFO enable flushes the RX FIFO
bool uart_inject(const char *s) {
    intmask m = cap_begin();
    kprint(s);
    bool landed = UART(LSR) & DATA_READY;
    UART(MCR) = 0;
    uart_ready = was_ready;
    interrupt_restore(m);
    return landed;
}

static bool loopback_works(void) {
    intmask m = cap_begin();
    kputc('Z');
    return cap_end(m, "Z");
}

static void null_and_empty(void) {
    bool ok = kprint(nullptr) == ERR;
    ok &= kputs(nullptr) == ERR;
    ok &= kprint("") == OK;
    CHECK("kprint_null_and_empty", ok);
    CHECK("kread_null_err", kread(nullptr, 0) == ERR);
}

static volatile int32 g_sent;

static process flooder(void) {
    for (g_sent = 0; g_sent < 513; g_sent++) {
        kputc('.');
    }
    return OK;
}

// 512 slots, writer (prio 64) cannot drain under a prio-100 printer
static void flood(void) {
    kputs("  [EXPECTED] 513 dots from a priority-100 printer:");
    pid p = create(flooder, false, 100, 1, 1, "flood", 0);
    g_sent = 0;
    bool ok = validpid(p);
    if (ok) {
        resume(p);
    }
    CHECK("uart_sendchar_blocks_when_full",
          ok && g_sent == 512 && g_process_table[p].state == PROC_WAIT);
    bool done = reaped(p);
    kputs("");
    CHECK("uart_sendchar_resumes_after_drain", done && g_sent == 513);
}

static void kread_enter_cr_lf(void) {
    byte a[4], b[4];
    kmemset(a, 'S', 4);
    kmemset(b, 'S', 4);
    intmask m = cap_begin();
    kprint("a\rb\nc");
    status_code r1 = kread(a, 4);
    status_code r2 = kread(b, 4);
    // kread echoes each char and '\n' per Enter; loopback queues the
    // echoes behind the unread "c"
    bool rest = cap_end(m, "ca\nb\n");

    CHECK("kread_enter_cr_lf", rest && r1 == OK && r2 == OK
          && a[0] == 'a' && a[1] == 0 && a[2] == 'S'
          && b[0] == 'b' && b[1] == 0 && b[2] == 'S');
}

static void kread_len_bounds(void) {
    byte b[4];
    kmemset(b, 'S', 4);
    intmask m = cap_begin();
    kprint("abc");
    kread(b, 0);
    bool untouched = b[0] == 'S';
    kread(b, 2);
    bool rest = cap_end(m, "cab");

    CHECK("kread_len_bounds", rest && untouched
          && b[0] == 'a' && b[1] == 'b' && b[2] == 'S');
}

// DEL at i == 0 is a no-op; DEL or ^H at i > 0 un-stores the last
// char and echoes "\b \b" (a fall-through would store the backspace)
static void kread_backspace(void) {
    byte b[4];
    kmemset(b, 'S', 4);
    intmask m = cap_begin();
    kprint("\177ab\177\b\bc\r");
    status_code r = kread(b, 4);
    bool echo = cap_end(m, "ab\b \b\b \bc\n");

    CHECK("kread_backspace_edits_buf", r == OK && b[0] == 'c'
          && b[1] == 0 && b[2] == 'S');
    CHECK("kread_backspace_echo", echo);
}

static void formats(void) {
    intmask m = cap_begin();
    kputs("ok");
    CHECK("kputs_appends_newline", cap_end(m, "ok\n"));

    m = cap_begin();
    kprintf("%d", INT32_MIN);
    CHECK("kprintf_d_int_min", cap_end(m, "-2147483648"));

    m = cap_begin();
    kprintf("%d|%i", -7, 0);
    CHECK("kprintf_d_i_signs_and_zero", cap_end(m, "-7|0"));

    m = cap_begin();
    kprintf("%u", UINT32_MAX);
    CHECK("kprintf_u_max", cap_end(m, "4294967295"));

    m = cap_begin();
    kprintf("%x", 0xdeadbeef);
    CHECK("kprintf_x", cap_end(m, "deadbeef"));

    m = cap_begin();
    kprintf("%c%s", 'r', "io");
    CHECK("kprintf_c_s", cap_end(m, "rio"));

    m = cap_begin();
    kprintf("%p", (uint64) 0x80001000);
    CHECK("kprintf_p_32bit", cap_end(m, "0x80001000"));
}

static void p_64bit(void) {
    intmask m = cap_begin();
    kprintf("%p", (uint64) 0x00ffffffffffffff);
    CHECK("kprintf_p_64bit", cap_end(m, "0xffffffffffffff"));
}

void test_kprint(void) {
    null_and_empty();
    flood();
    if (!loopback_works()) {
        kputs("  [SKIP] console format: no UART loopback");
        return;
    }
    formats();
    kread_enter_cr_lf();
    kread_len_bounds();
    kread_backspace();
    p_64bit();
}
