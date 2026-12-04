#include <rio.h>

static unsigned char *uart = UART_ADDR;

byte kgetc() {
    // this bis says there is a char waiting
    while ((uart[UART_LSR_OFFSET] & (1 << 0)) == 0);
    return *uart;
}

status_code kread(byte *buf, uint64 len) {
    if (buf == nullptr) {
        return ERR;
    }

    for (uint64 i = 0; i < len; i++) {
        buf[i] = kgetc();
    }

    return OK;
}

