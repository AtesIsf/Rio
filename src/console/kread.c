#include <rio.h>

static volatile unsigned char *uart = UART_ADDR;

char kgetc() {
    char c = '\0';
    if (uart_ready) {
        c = uart_readchar();
    } else {
        c = *uart;
    }
    return c;
}

status_code kread(byte *buf, uint64 len) {
    if (buf == nullptr) {
        return ERR;
    }

    for (uint64 i = 0; i < len; i++) {
        buf[i] = kgetc();
        if (buf[i] == '\n' || buf[i] == '\r') {
            buf[i] = '\0';
            break;
        }
    }

    return OK;
}

