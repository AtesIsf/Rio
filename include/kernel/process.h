#ifndef PROCESS_H
#define PROCESS_H

#include <kernel/ktypes.h>
#include <kernel/hardwaredef.h>
#include <kernel/vm.h>

// constants

#ifndef N_PROCS
#define N_PROCS (1024)
#endif

// always set to the current process's id
extern pid curr_pid;

// for empty sem_id in the process table
static constexpr sid PROC_NOSEM = -1;

// process states
enum ProcState : uint8 {
    PROC_CURR,      // current running proc
    PROC_READY,     // in ready list
    PROC_SLEEP,     // sleeping
    PROC_WAIT,      // waiting on a semaphore
    PROC_EMPTY,     // unused entry
    PROC_SUSP,      // suspended process
    PROC_ZOMBIE,    // Killed, but unfreed -- managed by a kernel process
};

// Process table

static constexpr uint64 PROC_NAMELEN = 32;

// id = index
struct ProcessTableEntry {
    struct Context ctx;
    struct ProcImageData data;
    char name[PROC_NAMELEN];
    byte *stack_base; // not the top of the stack!
    byte *kernel_stack; // used while the proc is at kernel space, unmapped
    byte *heap_start;
    pte_t *page_table_root;
    int32 priority;
    int32 n_stack_pages;
    int32 n_heap_pages;
    sid sem_id;
    enum ProcState state;
};

extern struct ProcessTableEntry g_process_table[N_PROCS];

// function prototypes

void process_table_init();

[[nodiscard]]
syscall create(void *fn, bool user_space, int32 priority, uint32 n_stack_pages,
                uint32 n_heap_pages, const char *name, int32 n_args, ...);

syscall resume(pid id);

syscall kill(pid id);

[[noreturn]]
void procend();

[[nodiscard]] 
int32 get_valid_pid();

status_code register_immortal(pid id);
status_code unregister_immortal(pid id);
bool is_immortal(pid id);

// macros

#define validpid(x) (x < N_PROCS && x >= 0)

#endif
