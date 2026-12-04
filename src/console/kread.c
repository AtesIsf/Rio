#include <rio.h>

// static unsigned char *uart = UART_ADDR;

byte kgetc() {
    return '\0';
}

status_code kread(byte *buf, uint64 len) {
    if (buf == nullptr) {
        len++;
        return ERR;
    }
    return ERR;
}

