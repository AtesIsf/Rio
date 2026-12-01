#include <rio.h>

status_code kmemcpy(byte *dest, byte *src, uint64 len) {
    if (dest == nullptr || src == nullptr) {
        return ERR;
    }

    for (uint64 i = 0; i < len; i++) {
        *dest++ = *src++;
    }

    return OK;
}
