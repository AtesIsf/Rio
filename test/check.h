#ifndef CHECK_H
#define CHECK_H

#include <rio.h>

extern int32 g_pass;
extern int32 g_fail;

void test_lobby(void);
void test_klib(void);
void test_interrupt(void);
void test_process(void);
void test_scheduler(void);
void test_semaphore(void);
void test_timed(void);
void test_memory(void);
void test_migration(void);
void test_migration_tail(void);
void test_vm(void);
void test_uvm(void);
void test_uproc(void);
void test_syscall(void);
void test_syscall_tail(void);
void test_heap_tail(void);
void test_null_proc(void);
void test_kprint(void);
void test_hunter(void);

extern pid g_hunter; // test/kmain.c
extern pid g_reader; // test/kmain.c
extern pid g_kmain; // test/kmain.c

// test/console/test_kprint.c: raw kprint(s) into the UART RX FIFO
bool uart_inject(const char *s);

// test/init.c: true once the hunter reaped p (bounded wait). On timeout
// a live p is killed and a zombie re-signals the hunter.
bool reaped(pid p);

// cond is evaluated once; keep cleanup out of cond so && cannot skip it.
// Passes are silent; only defects are printed.
#define CHECK(name, cond)                                               \
    do {                                                                \
        bool ok_ = (cond);                                              \
        if (ok_) {                                                      \
            g_pass++;                                                   \
        } else {                                                        \
            g_fail++;                                                   \
            kprintf("  [DEFECT] %s (%s:%d)\n", name, __FILE__, __LINE__); \
        }                                                               \
    } while (0)

#endif
