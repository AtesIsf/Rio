#include "kernel/semaphore.h"
#include <rio.h>

static unsigned char *uart = UART_ADDR;
bool uart_ready = false;

/* not defined at uartdriver.h to keep them private */

static constexpr uint64 UART_BUF_SIZE = 512;

static byte read_buf[UART_BUF_SIZE];
static sid read_prod;
static sid read_cons;
static uint64 read_head;
static uint64 read_tail;

static byte write_buf[UART_BUF_SIZE];
static sid write_prod;
static sid write_cons;
static uint64 write_head;
static uint64 write_tail;

status_code uart_init() {
    status_code result = OK;

    result = sem_create(UART_BUF_SIZE, &read_prod);
    if (result == ERR) return ERR;
    result = sem_create(0, &read_cons);
    if (result == ERR) return ERR;

    result = sem_create(UART_BUF_SIZE, &write_prod);
    if (result == ERR) return ERR;
    result = sem_create(0, &write_cons);
    if (result == ERR) return ERR;

    read_head = 0;
    read_tail = 0;

    write_head = 0;
    write_tail = 0;

    kmemset(read_buf, 0, UART_BUF_SIZE);
    kmemset(write_buf, 0, UART_BUF_SIZE);

    uart_ready = true;
    return OK;
}

/**
 * Constantly reads from UART, placing them in a buffer. Never returns.
 */

process uart_reader() {
    while (true) {
        // this bit controls whether you can read
        while ((uart[UART_LSR_OFFSET] & (1 << 0)) == 0) {
            yield();
        }

        char c = uart[0];
        sem_wait(read_prod);

        read_buf[read_tail] = c;

        // may wanna move this somewhere else later
        if (c == '\n' || c == '\r') {
            // clear line and move cursor to the left
            kprint("\r\x1b[2K");
        } else {
            uart_sendchar(c);
        }

        read_tail = (read_tail + 1) % UART_BUF_SIZE;
        sem_release(read_cons);
    }
}

/**
 * Constantly writes to UART from a buffer. Never returns.
 */

process uart_writer() {
    while (true) {
        sem_wait(write_cons);
        char c = write_buf[write_head];
        write_head = (write_head + 1) % UART_BUF_SIZE;

        // this bit controls whether you can write
        while ((uart[UART_LSR_OFFSET] & (1 << 5)) == 0);

        uart[0] = c;
        sem_release(write_prod);
    }
}

/**
 * Sends a char to the uart_writer process. Returns OK on success and ERR
 * on failure.
 */

status_code uart_sendchar(char c) {
    sem_wait(write_prod);
    intmask mask = interrupt_save();

    write_buf[write_tail] = c;
    write_tail = (write_tail + 1) % UART_BUF_SIZE;

    interrupt_restore(mask);
    sem_release(write_cons);
    return OK;
}

/**
 * Reads a char from the uart_reader process. Returns the char on success.
 */

char uart_readchar() {
    char c = '\0';
    sem_wait(read_cons);

    c = read_buf[read_head];
    read_head = (read_head + 1) % UART_BUF_SIZE;

    sem_release(read_prod);
    return c;
}

