// test ELF drops src/user/init.o (Makefile), so this fills the user
// image; linker.ld puts */user/?* objects at 0xC000_0000
#include <user/riostd.h>

#include "ufix.h"

extern uint64 g_kcanary; // kernel .data (U=0), see test_uproc.c

static void ufix_sys(void);
static void ufix_time(void);
static void ufix_heap(void);
static void ufix_peek(void);
static void ufix_mig(void);
// .udata; RET keeps its seed unless the syscall returned (the seed is
// never a sid, so the kernel-side sem_free cleanup stays harmless)
uint64 g_ufix_data[UFIX_N] = {
    0x5EED, 0xC0DE, [UFIX_FN_SYS] = (uint64) ufix_sys,
    [UFIX_FN_TIME] = (uint64) ufix_time,
    [UFIX_FN_HEAP] = (uint64) ufix_heap,
    [UFIX_FN_PEEK] = (uint64) ufix_peek,
    [UFIX_FN_MIG] = (uint64) ufix_mig,
    [UFIX_RET] = 0xDEAD'BEEF,
};
const char g_ufix_ro[] = "rio user rodata";       // .urodata
uint64 ufix_text(void) { return g_ufix_data[0]; } // .utext
uint64 ufix_bump(void) { return ++g_ufix_data[1]; } // .udata write
void ufix_poke(void) { g_kcanary = 0; }             // store to U=0
// raw syscall with the code and a1..a7 the kernel wrote into the slots
static void ufix_sys(void) {
    uint64 *d = g_ufix_data;
    d[UFIX_RET] = syscall((enum SyscallCode) d[UFIX_CODE], &d[UFIX_A1]);
}
// U-mode rdtime: needs scounteren.TM (boot.s), else it traps
static void ufix_time(void) { g_ufix_data[UFIX_RET] = uptime(); }

static void ufix_heap(void) {
    uint64 *d = g_ufix_data;
    uint64 bytes = d[UFIX_A1], mode = d[UFIX_A1 + 1];
    if (mode == 0) {
        byte *p = get_mem(bytes);
        d[UFIX_RET] = (uint64) p;
        if (p != nullptr && p != (byte *) ERR) {
            p[0] = 0x5A;
            p[bytes - 1] = 0xA5;
            d[UFIX_A1 + 2] = p[0];
            d[UFIX_A1 + 3] = p[bytes - 1];
            d[UFIX_A1 + 5] = bytes >= 8192
                           ? *(volatile byte *) (p + 4096) : 0;
            d[UFIX_A1 + 4] = (uint64) free_mem(bytes);
        }
    } else {
        d[UFIX_RET] = (uint64) free_mem(bytes);
        *(volatile byte *) d[UFIX_A1 + 2] = 1;
    }
}

static void ufix_peek(void) {
    uint64 *d = g_ufix_data;
    d[UFIX_RET] = *(volatile uint64 *) d[UFIX_A1];
}

static void ufix_mig(void) {
    uint64 *d = g_ufix_data;
    byte *p = (byte *) d[UFIX_A1];
    uint64 n = d[UFIX_A1 + 1], mark = d[UFIX_A1 + 2];
    if (mark != 0) {
        *(volatile uint64 *) p = 0x5A5A'A5A5;
    }
    d[UFIX_RET] = (uint64) migrate(p, n);
    d[UFIX_A1 + 3] = mark != 0 ? *(volatile uint64 *) p : 0;
}
