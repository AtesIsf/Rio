#include <user/riostd.h>

#include <stdarg.h>

status_code exit() {
    uint64 args[7];
    return syscall(SYS_EXIT, args);
}

// cannot create kernel processes by design
// may need a heap allocator for better param delegation in the future
pid create(void *fn, int32 priority, uint32 n_stack_pages,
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

    va_list ap;
    va_start(ap, n_args);
    for (uint64 i = 0; i < n_args; i++) {
        params[i] = va_arg(ap, uint64);
    }
    va_end(ap);

    return syscall(SYS_CREATE, args);
}

status_code resume(pid id) {
    uint64 args[7];
    args[0] = id;
    return syscall(SYS_RESUME, args);
}

status_code kill(pid id) {
    uint64 args[7];
    args[0] = id;
    return syscall(SYS_KILL, args);
}

pid get_pid() {
    uint64 args[7];
    return syscall(SYS_GETPID, args);
}

status_code proclist() {
    uint64 args[7];
    return syscall(SYS_LISTPROCS, args);
}

status_code shutdown(status_code code) {
    uint64 args[7];
    args[0] = code;
    return syscall(SYS_SHUTDOWN, args);
}

// this is basically enum ProcState
uint8 procstate(pid proc) {
    uint64 args[7];
    args[0] = proc;
    return syscall(SYS_GETPROCSTATE, args);
}

status_code yield() {
    uint64 args[7];
    return syscall(SYS_YIELD, args);
}

