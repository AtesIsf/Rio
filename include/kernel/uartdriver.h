#ifndef UART_DRIVER_H
#define UART_DRIVER_H

#include <kernel/ktypes.h>

/* the buffers are defined in uartdriver.c to keep them private */

extern sid uart_read_prod;
extern sid uart_read_cons;

extern sid uart_write_prod;
extern sid uart_write_cons;

status_code uart_init();

[[noreturn]]
process uart_reader();

[[noreturn]]
process uart_writer();

#endif
