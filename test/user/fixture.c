// test ELF drops src/user/init.o (Makefile), so this fills the user
// image; linker.ld puts */user/?* objects at 0xC000_0000
#include <user/riostd.h>

#include "ufix.h"

extern uint64 g_kcanary; // kernel .data (U=0), see test_uproc.c

static void ufix_sys(void);
static void ufix_time(void);
// .udata; RET keeps its seed unless the syscall returned (the seed is
// never a sid, so the kernel-side sem_free cleanup stays harmless)
uint64 g_ufix_data[UFIX_N] = {
    0x5EED, 0xC0DE, [UFIX_FN_SYS] = (uint64) ufix_sys,
    [UFIX_FN_TIME] = (uint64) ufix_time,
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
