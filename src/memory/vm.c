#include <rio.h>

#include <stdckdint.h>

/* linker-provided addresses */
extern byte utext_start;
extern byte utext_end;
extern byte utext_lma;

extern byte udata_start;
extern byte udata_end;
extern byte udata_lma;

extern byte urodata_start;
extern byte urodata_end;
extern byte urodata_lma;

extern byte text_end;
extern byte kernel_end;

pte_t *kernel_page_table;

void vm_init() {
    kernel_vm_init();

    sfence_vma(); // wait previous writes to finish
    write_satp(INIT_SATP(kernel_page_table));
    sfence_vma(); // flush TLB
}

/**
 * Just like xv6, the kernel vm is directly mapped to physical memory
 */

void kernel_vm_init() {
    // this is the file-scoped static variable
    kernel_page_table = (pte_t *) kalloc(1);
    if (kernel_page_table == nullptr) {
        panic("panic: kernel page table kalloc error");
    }
    kmemset((byte *) kernel_page_table, 0, PAGE_SIZE);

    /* qemu virt devices */
    status_code result = OK;

    // UART
    result = map_pages(kernel_page_table, UART_ADDR, UART_ADDR,
                       1, PTE_R | PTE_W);
    if (result == ERR) {
        panic("kernel_vm_init: failed to map uart");
    }

    // virtio mmio disk
    result = map_pages(kernel_page_table, VIRTIO_ADDR, VIRTIO_ADDR,
                       1, PTE_R | PTE_W);
    if (result == ERR) {
        panic("kernel_vm_init: failed to map virtio mmio disk");
    }

    // plic
    result = map_pages(kernel_page_table, PLIC_ADDR, PLIC_ADDR,
                       0x400000 / PAGE_SIZE, PTE_R | PTE_W);
    if (result == ERR) {
        panic("kernel_vm_init: failed to map plic");
    }

    // qemu exit
    result = map_pages(kernel_page_table, (byte *) FINISHER, (byte *) FINISHER,
          1, PTE_R | PTE_W);
    if (result == ERR) {
        panic("kernel_vm_init: failed to map qemu finisher");
    }

    /* kernel things */

    // kernel text => executable & read
    result = map_pages(kernel_page_table, (byte *) KERNEL_BASE, 
           (byte *) KERNEL_BASE, ((uint64) &text_end - KERNEL_BASE) / PAGE_SIZE,
           PTE_R | PTE_X);
    if (result == ERR) {
        panic("kernel_vm_init: failed to map kernel text");
    }

    // kernel data & physical ram => read & write
    result = map_pages(kernel_page_table, (byte *) &text_end, 
           (byte *) &text_end, (RAM_END - (uint64) &text_end) / PAGE_SIZE,
           PTE_R | PTE_W);
    if (result == ERR) {
        panic("kernel_vm_init: failed to map kernel data & ram");
    }
}

/**
 * Generates the VM mapping for a user process. Returns pointer to the process
 * image on success, returns nullptr on error. (inside the returned struct)
 */

struct ProcImageData user_vm_init(pte_t *root, byte *stack,
                    uint32 n_stack_pages, byte *heap, uint32 n_heap_pages) {
    struct ProcImageData data = (struct ProcImageData) { 0 };
    if (root == nullptr || stack == nullptr || heap == nullptr) {
        return data;
    }

    status_code result = OK;

    // mapping stack U | R | W
    result = map_pages(root, (byte *) MAX_VIRT_ADDR - PAGE_SIZE * n_stack_pages,
                       stack, n_stack_pages, PTE_U | PTE_R | PTE_W);
    if (result == ERR) return data;

    // mapping heap U | R | W
    result = map_pages(root, &udata_end, heap, 
                        n_heap_pages, PTE_U | PTE_R | PTE_W);
    if (result == ERR) return data;

    /* For these sections below, allocate a page and map virt_addr there */
    uint64 pages_needed = (&udata_end - &utext_start) / PAGE_SIZE;
    byte *image = kalloc(pages_needed);
    if (image == nullptr) return data;

    // mapping udata & ubss U | R | W
    result = map_pages(root, &udata_start,
                       image + (&udata_start - &utext_start),
                       (&udata_end - &udata_start) / PAGE_SIZE,
                       PTE_U | PTE_R | PTE_W);
    if (result == ERR) {
        kfree(image, pages_needed);
        return data;
    }

    // mapping urodata U | R
    result = map_pages(root, &urodata_start,
                       image + (&urodata_start - &utext_start),
                       (&urodata_end - &urodata_start) / PAGE_SIZE,
                       PTE_U | PTE_R);
    if (result == ERR) {
        kfree(image, pages_needed);
        return data;
    }

    // mapping utext U | R | X
    result = map_pages(root, &utext_start, image,
                       (&utext_end - &utext_start) / PAGE_SIZE,
                       PTE_U | PTE_R | PTE_X);
    if (result == ERR) {
        kfree(image, pages_needed);
        return data;
    }

    // writing necessary blocks into these pages from the linker's actual data
    uint64 bytes;
    ckd_mul(&bytes, pages_needed, PAGE_SIZE);
    kmemcpy(image, &utext_lma, bytes);

    // creating a page for the trap frame, mapping it to 0x4000'0000 (see vm.h)
    byte *trap_frame = kalloc(1);
    if (trap_frame == nullptr) {
        kfree(image, pages_needed);
        return data;
    }
    result = map_pages(root, (byte *) TRAP_FRAME_ADDR, trap_frame,
                        1, PTE_R | PTE_W); // shouldn't be PTE_U, handled in S
    if (result == ERR) {
        kfree(trap_frame, 1);
        kfree(image, pages_needed);
        return data;
    }

    /* Map IO & Physical RAM (Kernel) -- see vm.h */
    // using map_pages would make the kernel panic as the regions are
    // already mapped because of kernel_vm_init() -- safe since no PTE_U
    root[0] = kernel_page_table[0];
    root[2] = kernel_page_table[2];

    data.image_start = image;
    data.trap_frame_page = trap_frame;
    data.n_pages = pages_needed;
    return data;
}

// only to be used by free_page_table()
static status_code free_page_table_helper(pte_t *root, uint64 level) {
    if (root == nullptr || root == kernel_page_table) {
        return ERR;
    }

    // each level has 512 pte's
    for (uint64 i = 0; i < 512; i++) {
        if (level == 0 && (i == 0 || i == 2)) continue; // magic IO & kernel
        
        pte_t pte = root[i];
        if ((pte & PTE_V) == 0) continue; // pass invalid 

        // this means it has children
        if ((pte & (PTE_R | PTE_W | PTE_X)) == 0) {
            // PTE2PA means get the pointer in this PTE intuitively
            pte_t *child = (pte_t *) PTE2PA(pte);
            status_code result = free_page_table_helper(child, level + 1);
            if (result == ERR) {
                panic("free_page_table: unrecoverable fail");
            }
            root[i] = 0;
        }
    }

    return kfree((byte *) root, 1);
}

/**
 * Frees the entries in the given page table root. Skips indices 0 and 2 as
 * those are necessary for literally every proc on the system (see vm.h).
 * Returns ERR on error and OK on success. Should not be called on the
 * kernel's page table.
 */


status_code free_page_table(pte_t *root) {
    return free_page_table_helper(root, 0);
}

/**
 * Inverse of map_pages. Unmaps n_pages pages starting from virtual address
 * addr. Returns OK on success and ERR on failure. Frees pages
 * if th given free = true. Inspired by xv6's approach.
 */

status_code unmap_pages(pte_t *table, byte *addr, uint64 n_pages, bool free) {
    if (table == nullptr || addr == nullptr || (uint64) addr % PAGE_SIZE != 0) {
        return ERR;
    }

    uint64 va = (uint64) addr;
    uint64 end_addr;
    bool overflows = ckd_mul(&end_addr, n_pages, PAGE_SIZE);
    if (overflows) {
        return ERR;
    }
    overflows = ckd_add(&end_addr, end_addr, va);
    if (overflows) {
        return ERR;
    }

    for (; va < end_addr; va += PAGE_SIZE) {
        pte_t *pte = pte_walk(table, (byte *) va, false);
        if (pte == nullptr || (*pte & PTE_V) == 0) continue; // unallocated

        if (free) {
            byte *pa = (byte *) PTE2PA(*pte);
            kfree(pa, 1);
        }
        *pte = 0;
    }

    return OK;
}

/**
 * Maps n_pages virtual pages starting from virt to n_pages physical pages
 * starting from phys. The flags for that page should be passed in flags.
 * The root of the page table in question should be passed. If there is any
 * error, the function returns ERR. Returns OK on success.
 *
 * The virt and phys must be PAGE_SIZE aligned
 */

status_code map_pages(pte_t *page_table_root, byte *virt, byte *phys, 
                      uint64 n_pages, uint64 flags) {
    uint64 buf_for_ckd;
    if (page_table_root == nullptr || virt == nullptr || phys == nullptr
        || (uint64) virt % PAGE_SIZE != 0
        || (uint64) phys % PAGE_SIZE != 0
        || ckd_mul(&buf_for_ckd, n_pages, PAGE_SIZE)
        || ckd_add(&buf_for_ckd, buf_for_ckd, (uint64) usable_pages_start) ) {
        return ERR;
    }

    uint64 va = (uint64) virt;
    uint64 pa = (uint64) phys;

    uint64 bytes;
    bool overflows = ckd_mul(&bytes, n_pages, PAGE_SIZE);
    if (overflows) return ERR;
    uint64 last = va + bytes;

    while (va != last) {
        pte_t *pte = pte_walk(page_table_root, (byte *) va, true);
        if (pte == nullptr) return ERR;

        if (*pte & PTE_V) {
            panic("map_pages: pte already in use");
        }

        *pte = PA2PTE(pa) | flags | PTE_V;
        
        // safe increments
        overflows = ckd_add(&bytes, va, PAGE_SIZE);
        if (overflows) return ERR;
        va = bytes;

        overflows = ckd_add(&bytes, pa, PAGE_SIZE);
        if (overflows) return ERR;
        pa = bytes;
    }

    return OK;
}

/**
 * Returns the PTE address of the given virt_addr. Return the address on
 * success and nullptr on error. Allocates necessary PTE's if alloc is true.
 *
 * This function basically mimics the RISC-V hardware in its search.
 */

pte_t *pte_walk(pte_t *page_table_root, byte *virt_addr, bool alloc) {
    if (page_table_root == nullptr || virt_addr == nullptr 
            || (uint64) virt_addr >= MAX_VIRT_ADDR) {
        return nullptr;
    }

    for (int32 level = 2; level > 0; level--) {
        pte_t *pte = &page_table_root[VPN_INDEX(level, virt_addr)];
        if (*pte & PTE_V) { // basically if the pte valid
            page_table_root = (pte_t *) PTE2PA((uint64) *pte); //next lvl
        } else if (!alloc) {
            return nullptr;
        } else {
            page_table_root = (pte_t *) kalloc(1);
            if (page_table_root == nullptr) return nullptr;
            kmemset((byte *) page_table_root, 0, PAGE_SIZE);
            *pte = PA2PTE(page_table_root) | PTE_V;
        }
    }

    // conceptually, this is just like a linked list walk and returning
    // curr's address at the end
    return &page_table_root[VPN_INDEX(0, virt_addr)];
}

/**
 * Performs demand paging following a page fault. Should not be called
 * manually. Returns OK on success and ERR on failure.
 */

status_code demand_page(byte *cause_addr) {
    struct ProcessTableEntry *proc = &g_process_table[curr_pid];
    if (cause_addr == nullptr || proc->n_heap_pages <= 0) {
        return ERR;
    }

    uint64 start = (uint64) &udata_end;
    uint64 end = start + (uint64) proc->n_heap_pages * PAGE_SIZE;
    uint64 page_addr = PAGE_ROUND_DOWN((uint64) cause_addr);
    if (page_addr < start || page_addr >= end) {
        return ERR;
    }

    pte_t *root = proc->page_table_root;
    pte_t *pte = pte_walk(root, (byte *) page_addr, false);
    if (pte != nullptr && (*pte & PTE_V) != 0) {
        return ERR; // already mapped -> permission fault
    }

    byte *pa = kalloc(1);
    if (pa == nullptr) {
        return ERR;
    }
    kmemset(pa, 0, PAGE_SIZE);
    if (map_pages(root, (byte *) page_addr, pa, 1,
                  PTE_U | PTE_R | PTE_W) == ERR) {
        kfree(pa, 1);
        return ERR;
    }
    return OK;
}

/**
 * Basically sbrk. Returns nullptr on error.
 */

byte *grow_heap(pte_t *root, int64 increment) {
    intmask mask = interrupt_save();
    if (root == nullptr) {
        interrupt_restore(mask);
        return nullptr;
    }

    if (increment == INT64_MIN) {
        interrupt_restore(mask);
        return nullptr;
    }

    int64 abs_increment = increment > 0 ? increment : -increment;
    abs_increment = PAGE_ROUND_UP(abs_increment) / PAGE_SIZE;
    increment = increment > 0 ? abs_increment : -abs_increment;

    struct ProcessTableEntry *proc = &g_process_table[curr_pid];

    // only makes sense for increasing the heap size
    byte *new_start = &udata_end + proc->n_heap_pages * PAGE_SIZE;

    // having a crazy large heap should not be an issue -> demand paging
    int32 next; // cant be int64 -> n_heap_pages is int32
    if (ckd_add(&next, proc->n_heap_pages, increment) || next < 0) {
        interrupt_restore(mask);
        return nullptr;
    }
    if (next < proc->n_heap_pages) {
        byte *va = &udata_end + (uint64) next * PAGE_SIZE;
        if (unmap_pages(root, va, proc->n_heap_pages - next, true) == ERR) {
            interrupt_restore(mask);
            return nullptr;
        }
        sfence_vma();
    }
    proc->n_heap_pages = next;

    interrupt_restore(mask);
    return new_start;
}

/**
 * Basically kmemcpy, but does not assume the n_pages are contiguous becuase
 * there could have been page migrations that mixed this up. Returns OK on
 * success and ERR on error.
 */

status_code vmemcpy(pte_t *root, byte *dest, byte *src, uint64 n_pages) {
    intmask mask = interrupt_save();
    if (root == nullptr || dest == nullptr || src == nullptr) {
        interrupt_restore(mask);
        return ERR;
    }

    for (uint64 i = 0; i < n_pages; i++) {
        pte_t *pte_src = pte_walk(root, (byte *) src + i * PAGE_SIZE, false);
        pte_t *pte_dest = pte_walk(root, (byte *) dest + i * PAGE_SIZE, false);
        if (pte_src == nullptr || pte_dest == nullptr
            || (*pte_src & PTE_V) == false || (*pte_dest & PTE_V) == false) {
            interrupt_restore(mask);
            return ERR;
        }

        kmemcpy((byte *) PTE2PA(*pte_dest),
                (byte *) PTE2PA(*pte_src), PAGE_SIZE);
    }

    interrupt_restore(mask);
    return OK;
}

