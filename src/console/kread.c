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

    uint64 i = 0;
    while (i < len) {
        char c = kgetc();
        if (c == '\r' || c == '\n') {
            kputc('\n');
            buf[i] = '\0';
            break;
        } else if (c == '\b' || c == 127) { // ctrl H or backspace
            if (i > 0) {
                i--;
                // apparently this sequence achieves deletion
                kprint("\b \b");
            }
            continue;
        }
        kputc(c);
        buf[i++] = c;
    }

    return OK;
}

