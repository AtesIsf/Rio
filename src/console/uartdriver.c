#include <rio.h>

/* not defined at uartdriver.h to keep them private */

static constexpr uint64 UART_BUF_SIZE = 512;

static byte read_buf[UART_BUF_SIZE];

static byte write_buf[UART_BUF_SIZE];

/**
 * Constantly reads from UART, placing them in a buffer. Never returns.
 */

process uart_reader() {
    while (true) {
    
    }
}

/**
 * Constantly writes to UART from a buffer. Never returns.
 */

process uart_writer() {
    while (true) {
    
    }
}
