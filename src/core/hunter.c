#include <rio.h>

/* provided by the linker */
extern byte utext_start;
extern byte udata_end;

/* the hunter's semaphore */
sid hunter_sem;

static void free_entry(pid id) {
    intmask mask = interrupt_save();
    if (!validpid(id)) {
        panic("hunter: somehow got invalid pid");
    }

    struct ProcessTableEntry *proc = &g_process_table[id];

    kfree(proc->kernel_stack, 1);

    if (proc->data.image_start != nullptr) {
        kfree(proc->data.image_start, proc->data.n_pages);
    }
    if (proc->data.trap_frame_page != nullptr) {
        kfree(proc->data.trap_frame_page, 1);
    }
    if (proc->page_table_root != nullptr && id != 0
            && proc->page_table_root != kernel_page_table) {

        pte_t *root = proc->page_table_root;
        uint64 n_image_pages = proc->data.n_pages;
        uint64 n_stack_pages = proc->n_stack_pages;
        uint64 n_heap_pages = proc->n_heap_pages;

        status_code val = unmap_pages(root, &utext_start, n_image_pages, true);
        if (val == ERR) panic("hunter: can't unmap user proc image");

        val = unmap_pages(root, (byte *) RAM_END - n_stack_pages * PAGE_SIZE,
                            n_stack_pages, true);
        if (val == ERR) panic("hunter: can't unmap user stack image");
        val = unmap_pages(root, usable_pages_start, n_heap_pages, true);
        if (val == ERR) panic("hunter: can't unmap user heap image");


        val = unmap_pages(root, &udata_end, n_heap_pages, false);
        if (val == ERR) panic("hunter: can't unmap user proc heap");

        val = unmap_pages(root,
                (byte *) MAX_VIRT_ADDR - n_stack_pages * PAGE_SIZE,
                n_stack_pages, false);
        if (val == ERR) panic("hunter: can't unmap user proc stack");

        val = free_page_table(root);
        if (val == ERR) panic("hunter: couldn't free page table entries");
    }
    proc->state = PROC_EMPTY;
    interrupt_restore(mask);
}

/**
 * Hunter process, finds and frees zombie processes' resources. Never returns.
 */

[[noreturn]]
process hunter() {
    status_code result = sem_create(0, &hunter_sem);
    if (result == ERR) {
        panic("hunter: failed to initialize semaphore");
    }

    pid id = 1;
    while (true) {
        if (g_process_table[id].state == PROC_ZOMBIE) {
            free_entry(id);
        }
        id = (id + 1) % N_PROCS;
        // we never wanna check null proc anyway
        if (id == 0) {
            id++;
            sem_wait(hunter_sem);
        }
    }

    sem_free(hunter_sem);
}
