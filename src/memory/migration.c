#include <rio.h>

/**
 * Challenge: implement "correct" page migrations using no interrupt
 * disabling.
 */

/**
 * Takes the n pages starting from the given virtual address, and migrates
 * it into a contiguous block of n_pages pages. Returns OK on success
 * and ERR on error.
 */

status_code migrate_pages(byte *va, uint32 n_pages) {
    if (va == nullptr || (uint64) va >= MAX_VIRT_ADDR || n_pages <= 0) {
        return ERR;
    }

    struct ProcessTableEntry *proc = &g_process_table[curr_pid];
    pte_t *pte = pte_walk(proc->page_table_root, va, false);
    if (pte == nullptr) {
        return ERR;
    }

    byte *pa = (byte *) PAGE_ROUND_DOWN(PTE2PA((uint64) pte));
    // even if the next n_pages are allocated, the record doesn't display
    // ownership. So, for now, I will not check the next n_pages and will
    // merely copy them to the new n_pages -> unmap should throw anyway
    
    byte *new_pages = kalloc(n_pages);
    if (new_pages == nullptr) {
        return ERR;
    }

    /* THIS IS THE CRITICAL OPERATION */
    sfence_vma();

    kmemcpy(new_pages, pa, n_pages);

    uint64 flags = PTE_FLAGS(PA2PTE(pa));

    // unmap & map
    status_code result = unmap_pages(proc->page_table_root, va, n_pages, true);
    if (result == ERR) {
        kfree(new_pages, n_pages);
        return ERR;
    }

    result = map_pages(proc->page_table_root, va, new_pages, n_pages, flags);

    sfence_vma();
    /* critical section end */

    return OK;
}

