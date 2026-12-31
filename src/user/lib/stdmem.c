#include <user/riostd.h>

byte *get_mem(uint32 bytes) {
    uint64 args[7];
    args[0] = bytes;
    return (byte *) syscall(SYS_GETMEM, args);
}

status_code free_mem(uint32 bytes) {
    uint64 args[7];
    args[0] = bytes;
    byte *result = (byte *) syscall(SYS_FREEMEM, args);
    return result == nullptr ? ERR : OK;
}

/**
 * Returns the total memory processes use in KiB
 */

uint64 mem_usage() {
    uint64 args[7];
    uint64 n_pages = syscall(SYS_MEMUSAGE, args);
    return n_pages * 4; // pages are 4 KiB -> defined in kernel space
}

/* useful stdlib funtions */

status_code memcpy(byte *dest, byte *src, uint64 len) {
    if (dest == nullptr || src == nullptr) {
        return ERR;
    }

    for (uint64 i = 0; i < len; i++) {
        *dest++ = *src++;
    }

    return OK;
}

status_code memset(byte *dest, byte val, uint64 len) {
    if (dest == nullptr) {
        return ERR;
    }

    for (uint64 i = 0; i < len; i++) {
        *dest++ = val;
    }

    return OK;
}

/**
 * Finds the page of the given addr, then migrates n_pages
 * starting from that page. Returns OK on success and ERR on failure.
 */

status_code migrate(byte *addr, uint64 n_pages) {
    if (addr == nullptr) {
        return ERR;
    }

    // 4096 -> page size
    uint64 aligned_addr = (uint64) addr - ((uint64) addr % 4096);

    uint64 args[7];
    args[0] = aligned_addr;
    args[1] = n_pages;
    return syscall(SYS_MIGRATE, args);
}

