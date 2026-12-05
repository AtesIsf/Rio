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
 * Page faults on purpose if ptrs are nullptr
 */

int32 strncmp(const char *s1, const char *s2, int32 n) {
    while (--n >= 0 && *s1 == *s2++) {
        if (*s1++ == '\0') {
            return 0;
        }
    }
    return (n < 0 ? 0 : *s1 - *--s2);
}
