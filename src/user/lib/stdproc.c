#include <user/riostd.h>

status_code exit() {
    uint64 args[7];
    return syscall(SYS_EXIT, args);
}

// cannot create kernel processes by design
// may need a heap allocator for better param delegation in the future
int32 create(void *fn, int32 priority, uint32 n_stack_pages,
             uint32 n_heap_pages, const char *name, uint32 n_args, ...) {
    if (fn == nullptr || name == nullptr || n_args > 16) {
        return ERR;
    }

    uint64 params[16]; // for the created proc
    uint64 args[7]; // for syscall

    args[0] = (uint64) fn;
    args[1] = priority;
    args[2] = n_stack_pages;
    args[3] = n_heap_pages;
    args[4] = (uint64) name;
    args[5] = n_args;
    args[6] = (uint64) params;

    return syscall(SYS_CREATE, args);
}

int32 resume(int32 pid) {
    uint64 args[7];
    args[0] = pid;
    return syscall(SYS_RESUME, args);
}

status_code kill(int32 pid) {
    uint64 args[7];
    args[0] = pid;
    return syscall(SYS_KILL, args);
}

int32 get_pid() {
    uint64 args[7];
    return syscall(SYS_GETPID, args);
}
