#ifndef UFIX_H
#define UFIX_H
// g_ufix_data slots shared by test/user/fixture.c (U-mode) and the
// kernel tests. 0 and 1 belong to test_uproc.c.
enum ufix_slot {
    UFIX_FN_SYS = 2,        // &ufix_sys (static: published here)
    UFIX_CODE,              // syscall number for ufix_sys
    UFIX_A1,                // a1..a7: UFIX_A1 + 0..6
    UFIX_RET = UFIX_A1 + 7, // a0 after the ecall
    UFIX_NAME,              // "kid": user string at a nonzero offset
    UFIX_FN_TIME,           // &ufix_time (static: published here)
    UFIX_FN_HEAP,           // &ufix_heap
    UFIX_FN_PEEK,           // &ufix_peek
    UFIX_FN_MIG,            // &ufix_mig
    UFIX_N,
};
#endif
