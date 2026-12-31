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
    uint64 bytes = (uint64) n_pages * PAGE_SIZE;
    if (va == nullptr || (uint64) va >= MAX_VIRT_ADDR
                  || n_pages <= 0 || MAX_VIRT_ADDR - (uint64) bytes < bytes) {
        return ERR;
    }

    struct ProcessTableEntry *proc = &g_process_table[curr_pid];
    pte_t *pte = pte_walk(proc->page_table_root, va, false);
    // check validity for all pages to be accessed
    for (uint32 i = 0; i < n_pages; i++) {
        byte *curr_va = va + (uint64) i * PAGE_SIZE;
        pte_t *curr_pte = pte_walk(proc->page_table_root, curr_va, false);
        if (curr_pte == nullptr || (*curr_pte & PTE_V) == 0) {
            return ERR;
        }
    }

    byte *pa = (byte *) PAGE_ROUND_DOWN(PTE2PA(*pte));
    // even if the next n_pages are allocated, the record doesn't display
    // ownership. So, for now, I will not check the next n_pages and will
    // merely copy them to the new n_pages -> unmap should throw anyway
    
    byte *new_pages = kalloc(n_pages);
    if (new_pages == nullptr) {
        return ERR;
    }

    /* THIS IS THE CRITICAL OPERATION */

    // would need a fence here for multiple cores

    // bug: there is no guarantee the pages are contiguous anymore!!!
    // imagine 2 consecutive migrate_pages calls!!!
    // kmemcpy(new_pages, pa, n_pages * PAGE_SIZE);
    vmemcpy(proc->page_table_root, new_pages, pa, n_pages);

    // would need a fence here for multiple cores

    uint64 flags = PTE_FLAGS(*pte);

    // unmap & map
    status_code result = unmap_pages(proc->page_table_root, va, n_pages, true);
    if (result == ERR) {
        kfree(new_pages, n_pages);
        return ERR;
    }

    result = map_pages(proc->page_table_root, va, new_pages, n_pages, flags);
    if (result == ERR) {
        kfree(new_pages, n_pages);
        return ERR;
    }

    sfence_vma();
    /* critical section end */

    return OK;
}

