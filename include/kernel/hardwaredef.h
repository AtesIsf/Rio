#ifndef HARDWAREDEF_H
#define HARDWAREDEF_H

#include <kernel/ktypes.h>

/**
 * There are multiple structs to be defined to ensure compatibility with
 * what RISC-V expects. They are defined in this file.
 */


static constexpr uint64 PAGE_SIZE = 4096; // assume 4 KiB page size
// QEMU gives 128 MB of RAM by default
static constexpr uint64 RAM_SIZE = 128 * 1024 * 1024;

/* qemu virt devices */

/**
 * UART important registers (NS16550A, byte offsets from UART_ADDR)
 * Source: pc16550d.pdf, Table 1 p.17 (column order), Table 2 p.18
 *
 * Offset   DLAB  Read                          Write
 * ---      ----  ----------------------------  ------------------
 * 0        0     RBR (received byte)           THR (byte to send)
 * 1        0     IER                           IER
 * 0/1      1     DLL / DLM (divisor low/high)  DLL / DLM
 * 2        x     IIR                           FCR
 * 3        x     LCR                           LCR
 * 4        x     MCR                           MCR
 * 5        x     LSR                           (do not write)
 * 7        x     Scratch                       Scratch
 */

#define UART_ADDR ((byte *) 0x10000000) 
static constexpr uint32 UART_IRQ = 10;

static constexpr uint64 UART_LSR_OFFSET = 5;

#define VIRTIO_ADDR ((byte *) 0x10001000)
static constexpr uint32 VIRTIO_IRQ = 1;

#define PLIC_ADDR            ((byte *) 0x0c000000L)
#define PLIC_PRIORITY        ((uint64) PLIC + 0x0)
#define PLIC_PENDING         ((uint64) PLIC + 0x1000)
#define PLIC_SENABLE(hart)   ((uint64) PLIC + 0x2080 + (hart) * 0x100)
#define PLIC_SPRIORITY(hart) ((uint64) PLIC + 0x201000 + (hart) * 0x2000)
#define PLIC_SCLAIM(hart)    ((uint64) PLIC + 0x201004 + (hart) * 0x2000)

// QEMU finisher: exit status is value >> 16, so failure needs bit 16 set
#define FINISHER ((volatile uint32 *) 0x100000)
static constexpr uint32 FINISH_PASS = 0x5555;
static constexpr uint32 FINISH_FAIL = (1U << 16) | 0x3333;

// Inspired by xv6-riscv. It defines the 64-bit registers for context switches
struct Context {
    uint64 ra; // return address
    uint64 sp; // stack pointer
    uint64 sstatus; // interrupt flags, required since I use the Xinu system

    // s registers are saved in risc-v
    uint64 s0; // frame pointer
    uint64 s1;
    uint64 s2;
    uint64 s3;
    uint64 s4;
    uint64 s5;
    uint64 s6;
    uint64 s7;
    uint64 s8;
    uint64 s9;
    uint64 s10;
    uint64 s11;
};

/* Interrupt Hardware Definitions */

/**
 * I used the xv6 textbook to learn about these. I prefer to use "interrupt"
 * instead of "trap" though. The helper functions below are to be used by
 * interrupt.c and interrupt.h.
 *
 * **stvec**: hardware register where the kernel places the address of the
 * interrupt handler code. RISC-V jumps here to handle the interrupt.
 *
 * **sepc**: When an interrupt occurs, RISC-V stores the pc here since it is
 * overwritten afterwards. The sret instruction copies sepc into pc. The
 * kernel can write to sepc to control where sret goes.
 *
 * **scause**: RISC-V writes the reason for the interrupt here.
 *
 * **sscratch**: The kernel interrupt handler code uses this register to not
 * overwrite user registers before saving them.
 *
 * **sstatus**: The SIE bit (Supervisor Interrupt Enable) controls whether
 * device interrupts are enabled. If the kernel clears SIE, RISC-V will defer
 * interrupts until the kernel sets the SIE. The SPP bit (Supervisor Previous
 * Priviledge) indicates whether the interrupt came from User mode or
 * Supervisor mode, and controls to what mode sret returns to.
 *
 * **stval**: the address involved with the fault
 */

/* definitions from xv6 */
// Previous mode, 1 = Supervisor, 0 = User
static constexpr uint64 SSTATUS_SPP  = 1UL << 8;
// Supervisor Previous Interrupt Enable
static constexpr uint64 SSTATUS_SPIE = 1UL << 5;
// User Previous Interrupt Enable
static constexpr uint64 SSTATUS_UPIE = 1UL << 4;
// Supervisor Interrupt Enable
static constexpr uint64 SSTATUS_SIE  = 1UL << 1;
// User Interrupt Enable
static constexpr uint64 SSTATUS_UIE  = 1UL << 0;

/* scause Definitions, from page 71 of the Priviledged ISA pdf */
// Supervisor software interrupt
static constexpr uint64 SCAUSE_SOFTWARE = 0x8000000000000001UL;
// Supervisor timer interrupt
static constexpr uint64 SCAUSE_TIMER    = 0x8000000000000005UL;
// Supervisor external interrupt
static constexpr uint64 SCAUSE_EXTERNAL = 0x8000000000000009UL;
// user-space interrupts
static constexpr uint64 SCAUSE_SYSCALL = 8;
// Supervisor external interrupt
static constexpr uint64 SCAUSE_INSTRUCTION_PF = 12;
static constexpr uint64 SCAUSE_LOAD_PF = 13;
static constexpr uint64 SCAUSE_STORE_PF = 15;

static inline uint64 read_stvec() {
    uint64 val;
    __asm__ volatile("csrr %0, stvec" : "=r"(val));
    return val;
}

static inline void write_stvec(uint64 val) {
    __asm__ volatile("csrw stvec, %0" : : "r"(val));
}

static inline uint64 read_sepc() {
    uint64 val;
    __asm__ volatile("csrr %0, sepc" : "=r"(val));
    return val;
}

static inline void write_sepc(uint64 val) {
    __asm__ volatile("csrw sepc, %0" : : "r"(val));
}

static inline uint64 read_scause() {
    uint64 val;
    __asm__ volatile("csrr %0, scause" : "=r"(val));
    return val;
}

static inline void write_scause(uint64 val) {
    __asm__ volatile("csrw scause, %0" : : "r"(val));
}

static inline uint64 read_sscratch() {
    uint64 val;
    __asm__ volatile("csrr %0, sscratch" : "=r"(val));
    return val;
}

static inline void write_sscratch(uint64 val) {
    __asm__ volatile("csrw sscratch, %0" : : "r"(val));
}

static inline uint64 read_sstatus() {
    uint64 val;
    __asm__ volatile("csrr %0, sstatus" : "=r"(val));
    return val;
}

static inline void write_sstatus(uint64 val) {
    __asm__ volatile("csrw sstatus, %0" : : "r"(val));
}

static inline void clear_sstatus(uint64 val)
{
  __asm__ volatile("csrc sstatus, %0" ::"rK"(val) : "memory");
}

static inline uint64 read_stval() {
    uint64 val;
    __asm__ volatile("csrr %0, stval" : "=r"(val));
    return val;
}

static inline void write_stval(uint64 val) {
    __asm__ volatile("csrw stval, %0" : : "r"(val));
}

/**
 * I used the xv6 textbook for these again. The definitions below are to
 * use the hardware clock of risc-v.
 *
 * Registers for the hardware clock:
 *
 * **time**: contains the timer that the hardware increments in a steady rate.
 * Understandably, there is no helper to write to this register
 *
 * **stimecmp**: contains the timestamp for the next clock interrupt
 */

static inline uint64 read_time() {
    uint64 val;
    __asm__ volatile("csrr %0, time" : "=r"(val));
    return val;
} 

static inline uint64 read_stimecmp() {
    uint64 val;
    __asm__ volatile("csrr %0, stimecmp" : "=r"(val));
    return val;
}

static inline void write_stimecmp(uint64 val) {
    __asm__ volatile("csrw stimecmp, %0" : : "r"(val));
}

/**
 * **satp**: Supervisor Address Translation and Protection register
 *
 * 63:60 | MODE : 0 = Bare, 8 = Sv39, 9 = Sv48, 10 = Sv57
 * 59:44 | ASID : Address-space ID
 * 43:0  | PPN  : Physical Page Number (of the root page table)
 *
 * Currently, satp is set to 0 on boot
 *
 * The kernel must write the address of the root page table into satp.
 * (In multi-core systems, each core has its own satp)
 */

static inline uint64 read_satp() {
    uint64 val;
    __asm__ volatile("csrr %0, satp" : "=r"(val));
    return val;
}

static inline void write_satp(uint64 val) {
    __asm__ volatile("csrw satp, %0" : : "r"(val));
}

// remember, these are in the last 4 bits of 64, so << 60
enum vm_type : uint64 {
    VM_BARE = 0,
    VM_SV39 = 8UL << 60,
    VM_SV48 = 9UL << 60,
    VM_SV57 = 10UL << 60,
};

// per the hardware manuals, divide root page table addr by 2^12 (4096)
// to get the PPN, to be stored in bits 43:0 as seen above
// Intuitively, this is addr / PAGE_SIZE to get some PPN
#define INIT_SATP(root_addr) (VM_SV39 | ((uint64) root_addr) >> 12)

/** 
 * This both:
 * > flushes the TLB 
 * > ensures hardware "walks" match software "walks"
 * You can see how 2 is linked to 1 intuitively
 */
static inline void sfence_vma() {
    // zero, zero means flush all TLB entries apparently
    __asm__ volatile("sfence.vma zero, zero" : : : "memory");
}

#endif
