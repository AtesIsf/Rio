#ifndef VM_H
#define VM_H

#include <kernel/ktypes.h>
#include <kernel/hardwaredef.h>

/* RIO uses SV-39 paging -- bottom 39 bits are used for virtual addresses */
/* RISC-V also has other types of paging for bigger pages such as SV-48 */
/* Not suprisingly, RISC-V has a TLB */

// 0x4000000000
static constexpr uint64 MAX_VIRT_ADDR = 1UL << (9 + 9 + 9 + 12 - 1);
// This ensures user space is always 2GiB apart from kernel, so no access
static constexpr uint64 VIRT_USER_BASE = 0xC000'0000;

/* PTE flags */
static constexpr uint64 PTE_V = 1UL << 0; // valid
static constexpr uint64 PTE_R = 1UL << 1; // readable
static constexpr uint64 PTE_W = 1UL << 2; // writeable
static constexpr uint64 PTE_X = 1UL << 3; // executable
static constexpr uint64 PTE_U = 1UL << 4; // user-space accessible

extern pte_t *kernel_page_table;

/**
 * Page table layout for user procs:
 * Index    |       range               |       includes
 * 0        | 0x0000'0000 - 0x3FFF'FFFF |   Magic IO Addresses
 * 1        | 0x4000'0000 - 0x7000'0000 |   Unused
 * 2        | 0x8000'0000 - 0xBFFF'FFFF |   Physical RAM (kernel + data)
 * 3        | 0xC000'0000 - ...         |   User Image + heap start
 * 255      | Below 1 << 38 (sv39 limit)|   User stack
 *
 * So, the kernel page table's indices 0 & 2 are mapped to every user proc.
 * This allows interrupt handling without flushing the TLB, unlike the xv6
 * trampoline page. Apparently this is like what Linux does as well.
 */

/* returned by user_vm_init */
struct ProcImageData {
    byte *image_start;
    byte *trap_frame_page;
    uint64 n_pages;
};

/**
 * trap frame -- saved user state in interrupts -- inspired by xv6
 * Sits in the page starting at 0x4000'0000 by itself
 *
 * We don't need xv6's page table things, and neither do we need hartID yet
 */ 

struct TrapFrame {
    uint64 kernel_sp;   // physical sp
    uint64 sepc;        // saved user program counter

    // below are x1...x31, the general purpose registers to be saved
    uint64 ra;
    uint64 sp;
    uint64 gp;
    uint64 tp;
    uint64 t0;
    uint64 t1;
    uint64 t2;
    uint64 s0;
    uint64 s1;
    uint64 a0;
    uint64 a1;
    uint64 a2;
    uint64 a3;
    uint64 a4;
    uint64 a5;
    uint64 a6;
    uint64 a7;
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
    uint64 t3;
    uint64 t4;
    uint64 t5;
    uint64 t6;
    // to much refactoring if I move this to the top
    uint64 kernel_trap;
};

static constexpr uint64 TRAP_FRAME_ADDR = 0x4000'0000;
extern void usertrap(struct TrapFrame *data);

/* function declerations */

void vm_init();

void kernel_vm_init();

[[nodiscard]]
struct ProcImageData user_vm_init(pte_t *root, byte *stack,
                        uint32 n_stack_pages, byte *heap, uint32 n_heap_pages);

[[nodiscard]]
status_code free_page_table(pte_t *root);

[[nodiscard]]
pte_t *pte_walk(pte_t *page_table_root, byte *virt_addr, bool alloc);

status_code demand_page(byte *cause_addr);

byte *grow_heap(pte_t *root, int64 increment);

[[nodiscard]]
status_code map_pages(pte_t *page_table_root, byte *virt, byte *phys,
                      uint64 n_pages, uint64 flags);

[[nodiscard]]
status_code unmap_pages(pte_t *table, byte *addr, uint64 n_pages, bool free);

status_code vmemcpy(pte_t *root, byte *dest, byte *src, uint64 n_pages);

/* macros */

// indexes the given level for the given virt_addr
#define VPN_INDEX(level, virt_addr) \
   ((((uint64) (virt_addr)) >> (12 + 9 * (level))) & 0x1FF) 

#define PTE2PA(pte) (((pte) >> 10) << 12)
#define PA2PTE(pa) ((((uint64)pa) >> 12) << 10)

#define PTE_FLAGS(pte) ((pte) & 0x3FF)

#endif
