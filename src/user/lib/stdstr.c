#include <user/riostd.h>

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

/**
 * Page faults on purpose if str is nullptr
 */

uint64 strlen(const char *str) {
    uint64 i = 0;
    while (str[i] != '\0') {
        i++;
    }
    return i;
}

/**
 * Throws page fault on purpose if str is nullptr
 */

int32 atoi(const char *str) {
    int result = 0;
    int i = 0;

    while (str[i] >= '0' && str[i] <= '9') {
        result = result * 10 + (str[i] - '0');
        i++;
    }

    return result;
}

