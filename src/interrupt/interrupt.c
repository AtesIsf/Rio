#include <rio.h>

void *interrupt_handler_table[IRQ_COUNT];

void interrupts_init() {
    interrupt_handler_table[0] = nullptr;
    interrupt_handler_table[1] = handler_clock;
    interrupt_handler_table[2] = handler_page_fault;
    interrupt_handler_table[3] = handler_user_trap;
    write_stvec((uint64) dispatch_interrupt);
    // Moved at the end of the init sequence in kernel.c
    // write_sstatus(SSTATUS_SIE);
}

/**
 * Handles an interrupt that occurs
 */
status_code handle_interrupt() {
    intmask mask = interrupt_save();

    irq code = get_irq();
    // dereference a function pointer that takes no arguments
    status_code (*handler)() = nullptr;

    if (code < IRQ_COUNT) {
        handler = interrupt_handler_table[code];
    }

    // don't dereference if NULL
    status_code return_val = handler == nullptr ? ERR : handler();

    interrupt_restore(mask);
    return return_val;
}

/**
 * When an interrupt occurs, this function returns the relevant IRQ
 * as defined in interrupt.h
 */
irq get_irq() {
    uint64 cause = read_scause();
    irq code = IRQ_UNKNOWN;
    
    switch (cause) {
    case SCAUSE_TIMER: // clock timer
        code = IRQ_CLOCK;
        break;

    case SCAUSE_EXTERNAL: // external device, TODO: must get plic
        break;

    case SCAUSE_SOFTWARE: // unused for now
        break;
    // TODO: you may wanna break this up later
    case SCAUSE_INSTRUCTION_PF:
    case SCAUSE_LOAD_PF:
    case SCAUSE_STORE_PF:
        code = IRQ_PG_FAULT;
        break;
    case SCAUSE_SYSCALL:
        code = IRQ_SYSCALL;
        break;
    default:
        kprintf("\n[Warning] Unknown scause value: %x\n", cause);
        panic("get_irq(): unknown scause");
    }

    return code;
}

/**
 * Handles a clock interrupt. Every 20ms, a context switch occurs.
 */
status_code handler_clock() {
    static int32 tick_counter = 0;
    write_stimecmp(read_time() + TICK_MS);

    tick_counter = (tick_counter + 1) % QUANTUM;
    delta_tick();

    if (tick_counter == 0) {
        yield();
    }

    return OK;
}

/**
 * Handles user-space interrupts. This means both errors and syscalls.
 * Returns OK on success and ERR on failure.
 */

status_code handler_user_trap() {
    return OK;
}

status_code handler_page_fault() {
    kprintf("\nPage Fault:\n\tOccurred at: %x\n\tCause: %x\n",
            read_sepc(), read_stval());
    kill(curr_pid);
    return OK;
}

