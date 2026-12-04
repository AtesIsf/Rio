#include <user/riostd.h>

byte *get_pages(uint64 n_pages) {
    uint64 args[7];
    args[0] = n_pages;
    return (byte *) syscall(SYS_GETPAGES, args);
}

status_code free_pages(uint64 n_pages) {
    uint64 args[7];
    args[0] = n_pages;
    return syscall(SYS_FREEPAGES, args);
}

