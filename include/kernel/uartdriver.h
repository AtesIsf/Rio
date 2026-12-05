#ifndef UART_DRIVER_H
#define UART_DRIVER_H

#include <kernel/ktypes.h>

/* the buffers are defined in uartdriver.c to keep them private */

extern bool uart_ready;

status_code uart_init();

[[noreturn]]
process uart_reader();

[[noreturn]]
process uart_writer();

status_code uart_sendchar(char c);

char uart_readchar();

#endif
