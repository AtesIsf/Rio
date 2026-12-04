#ifndef UART_DRIVER_H
#define UART_DRIVER_H

#include <kernel/ktypes.h>

/* the buffers are defined in uartdriver.c to keep them private */

[[noreturn]]
process uart_reader();

[[noreturn]]
process uart_writer();

#endif
