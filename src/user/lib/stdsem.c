#include <user/riostd.h>

sid new_semaphore(int32 count) {
    uint64 args[7];
    args[0] = count;
    return syscall(SYS_NEWSEM, args);
}

status_code semaphore_wait(sid sem) {
    uint64 args[7];
    args[0] = sem;
    return syscall(SYS_SEMWAIT, args);
}

status_code semaphore_release(sid sem) {
    uint64 args[7];
    args[0] = sem;
    return syscall(SYS_SEMRELEASE, args);
}

status_code free_semaphore(sid sem) {
    uint64 args[7];
    args[0] = sem;
    return syscall(SYS_SEMFREE, args);
}

