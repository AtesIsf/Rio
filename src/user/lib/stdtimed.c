#include <user/riostd.h>

status_code sleep(uint64 ms) {
    uint64 args[7];
    args[0] = ms;
    return syscall(SYS_SLEEP, args);
}

