#include <user/riostd.h>

status_code write(const char *str) {
    uint64 args[7];
    args[0] = (uint64) str;
    return syscall(SYS_WRITE, args);
}

status_code read(byte *buf, uint64 len) {
    if (buf == nullptr) {
        return ERR;
    }

    uint64 args[7];
    args[0] = (uint64) buf;
    args[1] = len;

    return syscall(SYS_READ, args);
}
