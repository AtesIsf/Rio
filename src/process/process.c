#include <rio.h>

#include <stdckdint.h>

/* exported by the linker, needed by kill */
extern byte utext_start;
extern byte udata_end;

/**
 * process_table_init() must be called on startup!
 */

struct ProcessTableEntry g_process_table[N_PROCS];

void process_table_init() {
    for (int32 i = 1; i < N_PROCS; i++) {
        g_process_table[i].ctx = (struct Context) { 0 };
        g_process_table[i].stack_base = nullptr;
        g_process_table[i].heap_start = nullptr;
        g_process_table[i].name = "";
        g_process_table[i].page_table_root = nullptr;
        g_process_table[i].priority = 0;
        g_process_table[i].n_stack_pages = 0;
        g_process_table[i].n_heap_pages = 0;
        g_process_table[i].sem_id = PROC_NOSEM;
        g_process_table[i].state = PROC_EMPTY;
    }
    g_process_table[0].page_table_root = kernel_page_table;
}

/**
 * Creates a new process using the given parameters and returns its pid.
 * Returns ERR if an error is encountered.
 */

syscall create(void *fn, bool user_space, int32 priority,
        uint32 n_stack_pages, uint32 n_heap_pages, const char *name,
        int32 n_args, ...) {
    intmask mask = interrupt_save();

    if (fn == nullptr || priority < 1 || n_args < 0) {
        interrupt_restore(mask);
        return ERR;
    }

    pid id = get_valid_pid();
    // no valid pid left
    if (id == -1) {
        interrupt_restore(mask);
        return ERR;
    }

    /* physical memory allocation */

    // else, you use the kernel page table
    pte_t *root;
    if (user_space) {
        root = (pte_t *) kalloc(1);
        if (root == nullptr) {
            interrupt_restore(mask);
            return ERR;
        }
        kmemset((byte *) root, 0, PAGE_SIZE);
    } else {
        root = kernel_page_table;
    }

    // allocate proc heap space first to ensure init isn't screwed
    byte *hp = kalloc(n_heap_pages);
    if (hp == nullptr) {
        if (user_space) {
            status_code result = free_page_table(root);
            if (result == ERR) panic("create: PTE free fail after heap fail");
        }
        interrupt_restore(mask);
        return ERR;
    }

    byte *stk = kalloc(n_stack_pages);
    if (stk == nullptr) {
        if (user_space) {
            status_code result = free_page_table(root);
            if (result == ERR) panic("create: PTE free fail after heap fail");
        }
        kfree(hp, n_heap_pages);
        interrupt_restore(mask);
        return ERR;
    }

    // kernel stack
    byte *kernel_stack = kalloc(1);
    if (kernel_stack == nullptr) {
        if (user_space) {
            status_code result = free_page_table(root);
            if (result == ERR) panic("create: PTE free fail after heap fail");
        }
        kfree(hp, n_heap_pages);
        kfree(stk, n_stack_pages);
        interrupt_restore(mask);
        return ERR;
    }

    /* vm here */
    struct ProcImageData data = (struct ProcImageData) { 0 };
    if (user_space) {
        data = user_vm_init(root, stk, n_stack_pages,
                                          hp, n_heap_pages);
        if (data.image_start == nullptr) {
            status_code result = free_page_table(root);
            if (result == ERR) panic("create: PTE free fail after heap fail");
            kfree(hp, n_heap_pages);
            kfree(stk, n_stack_pages);
            kfree(kernel_stack, 1);
            interrupt_restore(mask);
            return ERR;
        }
    }

    // already 16-byte aligned, move sp to top
    uint64 sp = ((uint64) stk) + (n_stack_pages * PAGE_SIZE);
    // if n_args > 8, then the rest are placed on the stack in risc-v
    // must be in 16-byte aligned chunks.
    if (n_args > 8) {
        int32 extra = n_args - 8;
        sp -= ((extra * sizeof(uint64) + 15) & ~0xF);
    }

    struct Context *ctx = &g_process_table[id].ctx;
    if (user_space) {
        // populate with fake trap frame for the first run
        struct TrapFrame *frame = (struct TrapFrame *) data.trap_frame_page;
        frame->sepc = (uint64) fn;
        // - sp in case there are args in the stack
        frame->sp = MAX_VIRT_ADDR
                    - ((uint64) stk + n_stack_pages * PAGE_SIZE - sp);
        frame->ra = (uint64) user_proc_exit;

        ctx->sstatus = 0;
        ctx->sp = (uint64) kernel_stack + PAGE_SIZE;
        ctx->ra = (uint64) first_user_run;
    } else {
        ctx->sstatus =  SSTATUS_SIE | SSTATUS_SPP;
        ctx->sp = sp;
        ctx->ra = (uint64) first_run_wrapper;
    }
    ctx->s0 = (uint64) fn;
    // sets the remainder to 0
    kmemset((byte *) &ctx->s1, 0, sizeof(uint64) * 11);

    va_list ap;
    va_start(ap, n_args);

    uint64 *stack_args = (uint64 *) sp;
    struct TrapFrame *frame = (struct TrapFrame *) data.trap_frame_page;
    for (int32 i = 0; i < n_args; i++) {
        uint64 arg = va_arg(ap, uint64);
        switch (i) {
            case 0: ctx->s1 = arg; if (user_space) frame->a0 = arg; break;
            case 1: ctx->s2 = arg; if (user_space) frame->a1 = arg; break;
            case 2: ctx->s3 = arg; if (user_space) frame->a2 = arg; break;
            case 3: ctx->s4 = arg; if (user_space) frame->a3 = arg; break;
            case 4: ctx->s5 = arg; if (user_space) frame->a4 = arg; break;
            case 5: ctx->s6 = arg; if (user_space) frame->a5 = arg; break;
            case 6: ctx->s7 = arg; if (user_space) frame->a6 = arg; break;
            case 7: ctx->s8 = arg; if (user_space) frame->a7 = arg; break;
            default:
                stack_args[i - 8] = arg;
                break;
        }
    }
    va_end(ap);

    g_process_table[id].stack_base = stk;
    g_process_table[id].n_stack_pages = n_stack_pages;
    g_process_table[id].heap_start = hp;
    g_process_table[id].n_heap_pages = n_heap_pages;
    g_process_table[id].kernel_stack = kernel_stack;
    g_process_table[id].name = name;
    g_process_table[id].page_table_root = root; // kernel's page if kernel proc
    g_process_table[id].data = data; // nullptr image field if kernel proc
    g_process_table[id].priority = priority;
    g_process_table[id].state = PROC_SUSP;

    interrupt_restore(mask);
    return id;
}

/**
 * Enqueues a process into the ready list. Returns OK on success and ERR on
 * error.
 */

syscall resume(pid id) {
    intmask mask = interrupt_save();

    if (!validpid(id) || g_process_table[id].state == PROC_CURR
        || g_process_table[id].state == PROC_EMPTY
        || g_process_table[id].state == PROC_READY) {
        interrupt_restore(mask);
        return ERR;
    }

    status_code code = scheduler_add(id);
    if (code == ERR) {
        interrupt_restore(mask);
        return ERR;
    }

    g_process_table[id].state = PROC_READY;

    // preserves the invariant
    yield();
    
    interrupt_restore(mask);
    return OK;
}

/**
 * Kills the given process.
 */

syscall kill(pid id) {
    intmask mask = interrupt_save();

    // can't be the NULL proc, so id != 0
    if (!validpid(id) || id == 0 || g_process_table[id].state == PROC_EMPTY) {
        interrupt_restore(mask);
        return ERR;
    }

    // Potential danger? Stack freed while the current proc is still active
    // It works right now because the stack (or heap) isn't realloced
    // until a switch occurs
    struct ProcessTableEntry *proc = &g_process_table[id];

    kfree(proc->stack_base, proc->n_stack_pages);
    kfree(proc->heap_start, proc->n_heap_pages);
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

        status_code val = unmap_pages(root, &utext_start, n_image_pages, false);
        if (val == ERR) panic("kill: can't unmap user proc image");

        val = unmap_pages(root, &udata_end, n_heap_pages, false);
        if (val == ERR) panic("kill: can't unmap user proc heap");

        val = unmap_pages(root, (byte *) MAX_VIRT_ADDR, n_stack_pages, false);
        if (val == ERR) panic("kill: can't unmap user proc stack");

        val = free_page_table(root);
        if (val == ERR) panic("kill: couldn't free page table entries");
    }

    // TODO: update as more process states are defined
    switch (proc->state) {
        case PROC_CURR:
            proc->state = PROC_EMPTY;
            yield();
            break;

        case PROC_READY:
            scheduler_remove(id);
            proc->state = PROC_EMPTY;
            break;

        case PROC_WAIT:
            sem_abort(g_process_table[id].sem_id, id);
            proc->sem_id = PROC_NOSEM;
            proc->state = PROC_EMPTY;
            break;

        case PROC_SLEEP:
            sleep_abort(id);
            proc->state = PROC_EMPTY;
            break;

        case PROC_EMPTY:
        case PROC_SUSP:
        default:
            proc->state = PROC_EMPTY;
    }

    interrupt_restore(mask);
    return OK;
}

/**
 * Gets called when a process terminates
 */

void procend() {
    kill(curr_pid);
    panic("procend: kill returned");
}

int32 get_valid_pid() {
    int32 curr = -1;

    for (int32 i = 0; i < N_PROCS; i++) {
        if (g_process_table[i].state != PROC_EMPTY) {
            continue;
        }
        curr = i;
        break;
    }

    return curr;
}

