// test ELF drops src/user/init.o (Makefile), so this fills the user
// image; linker.ld puts */user/?* objects at 0xC000_0000
#include <user/riostd.h>

extern uint64 g_kcanary; // kernel .data (U=0), see test_uproc.c

uint64 g_ufix_data[2] = { 0x5EED, 0xC0DE };       // .udata
const char g_ufix_ro[] = "rio user rodata";       // .urodata
uint64 ufix_text(void) { return g_ufix_data[0]; } // .utext
uint64 ufix_bump(void) { return ++g_ufix_data[1]; } // .udata write
void ufix_poke(void) { g_kcanary = 0; }             // store to U=0
