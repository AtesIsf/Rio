#ifndef INTERRUPT_H
#define INTERRUPT_H

#include <kernel/hardwaredef.h>
#include <kernel/ktypes.h>
#include <kernel/vm.h>

/**
 * In RISC-V, there are 3 types of interrupts (traps):
 * 1) system call -> user program uses ecall instruction
 * 2) exception: illegal instruction -> scause MSB = 0
 * 3) device interrupt -> scause MSB = 1
 */

// TODO: Add more later
/* IRQ DEFINITIONS */
typedef enum irq : uint8 {
    IRQ_UNKNOWN,
    IRQ_CLOCK,
    IRQ_LOAD_FAULT,
    IRQ_STORE_FAULT,
    IRQ_SYSCALL,
    IRQ_COUNT, // keep last: sizes the handler table
} irq;

/**
 * Indexed by the IRQ
 */
extern void *interrupt_handler_table[IRQ_COUNT];

/* function prototypes */

extern void dispatch_interrupt();

void interrupts_init();


status_code handle_interrupt();

[[nodiscard]]
irq get_irq();

void handler_user_trap();

void prepare_return();

status_code handler_clock();

status_code handler_load_fault();

status_code handler_store_fault();

status_code handler_page_fault(bool is_load);

status_code handler_syscall();

pid handle_syscreate(struct TrapFrame *frame);

void handle_syslistprocs();

/* inline functions from here */

/**
 * Saves and returns the mask of the current interrupt state. Basically
 * Xinu's disable().
 */
static inline intmask interrupt_save() {
    intmask mask;
    __asm__ volatile("csrrc %0, sstatus, %1"
                     : "=r"(mask)
                     : "r"(SSTATUS_SIE)
                     : "memory");
    return mask;
}

/**
 * Sets the interrupt state to the given mask. Basically Xinu's restore().
 */
static inline void interrupt_restore(intmask mask) {
    if (mask & SSTATUS_SIE) {
        // sets SIE if the bit is one in the mask
        __asm__ volatile("csrs sstatus, %0"
                         :
                         : "r"(SSTATUS_SIE)
                         : "memory");
    } else {
        // clears SIE if the bit is zero in the mask
        __asm__ volatile("csrc sstatus, %0"
                         :
                         : "r"(SSTATUS_SIE)
                         : "memory");
    }
}

#endif
