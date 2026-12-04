#include <rio.h>

static unsigned char *uart = UART_ADDR;

/* not defined at uartdriver.h to keep them private */

static constexpr uint64 UART_BUF_SIZE = 512;

sid uart_read_prod;
sid uart_read_cons;
static byte read_buf[UART_BUF_SIZE];

sid uart_write_prod;
sid uart_write_cons;
static byte write_buf[UART_BUF_SIZE];

status_code uart_init() {
    status_code result = OK;

    result = sem_create(0, &uart_read_prod);
    if (result == ERR) return ERR;
    result = sem_create(0, &uart_read_cons);
    if (result == ERR) return ERR;

    result = sem_create(0, &uart_write_prod);
    if (result == ERR) return ERR;
    result = sem_create(0, &uart_write_cons);
    if (result == ERR) return ERR;

    kmemset(read_buf, 0, UART_BUF_SIZE);
    kmemset(write_buf, 0, UART_BUF_SIZE);
    return OK;
}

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
