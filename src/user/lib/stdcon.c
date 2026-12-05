#include <user/riostd.h>

#include <stdarg.h>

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

status_code putc(char c) {
    char buf[2];
    buf[0] = c;
    buf[1] = '\0';
    return write((const char *) buf);
}

// used in kvprintf
static inline char to_hex(int8 digit) {
    if (digit < 10) return '0' + digit;
    else return 'a' + (digit - 10);
}

/**
 * vprintf for the kernel space. Called by kprintf
 *
 * based on the implementation from the OSdev wiki
 */

static void vprintf(const char *format, va_list arg) {
    while (*format) {
        if (*format == '%') {
            ++format;
            if (!*format) return;

            switch (*format) {
                case 'i':
                case 'd': {
                    int32 n = va_arg(arg, int);
                    if (n == INT32_MIN) {
                        write("-2147483648");
                        break;
                    }
                    if (n < 0) {
                        write("-");
                        n = ~n + 1;
                    }

                    char least_sig = '0' + n % 10;
                    n /= 10;
                    char buf[9];
                    char *bptr = buf;
                    while (n) {
                        *bptr++ = '0' + n % 10;
                        n /= 10;
                    }
                    while (bptr != buf) {
                        putc(*--bptr);
                    }
                    putc(least_sig);
                }
                break;

                case 'u': {
                    uint32 u = va_arg(arg, uint32);
                    char least_sig = '0' + u % 10;
                    u /= 10;
                    char buf[9];
                    char *bptr = buf;
                    while (u) {
                        *bptr++ = '0' + u % 10;
                        u /= 10;
                    }
                    while (bptr != buf) {
                        putc(*--bptr);
                    }
                    putc(least_sig);
                }
                break;

                case 'o': {
                    uint32 u = va_arg(arg, uint32);
                    char least_sig = '0' + u % 8;
                    u /= 8;
                    char buf[10];
                    char *bptr = buf;
                    while (u) {
                        *bptr++ = '0' + u % 8;
                        u /= 8;
                    }
                    while (bptr != buf) {
                        putc(*--bptr);
                    }
                    putc(least_sig);
                }
                break;

                case 'x': {
                    uint32 u = va_arg(arg, uint32);
                    char least_sig = to_hex(u % 16);
                    u /= 16;
                    char buf[7];
                    char *bptr = buf;
                    while (u) {
                        *bptr++ = to_hex(u % 16);
                        u /= 16;
                    }
                    while (bptr != buf) {
                        putc(*--bptr);
                    }
                    putc(least_sig);
                }
                break;

                case 'p': {
                    write("0x");
                    uint64 n = va_arg(arg, uint64);
                    char least_sig = to_hex(n % 16);
                    n /= 16;
                    char buf[16];
                    char *bptr = buf;
                    while (n) {
                        *bptr++ = to_hex(n % 16);
                        n /= 16;
                    }
                    while (bptr != buf) {
                        putc(*--bptr);
                    }
                    putc(least_sig);
                }
                break;

                case 'c':
                    putc(va_arg(arg, int32));
                    break;
                case 's':
                    write(va_arg(arg, char *));
                    break;

                default:
                    putc('%');
                    putc(*format);
            }
            format++;
        } else {
            putc(*format++);
        }
    }
}

/**
 * printf for the kernel space
 *
 * based on the implementation from the OSdev wiki
 */

void printf(const char *format, ...) {
    va_list arg;
    va_start(arg, format);
    vprintf(format, arg);
    va_end(arg);
}

