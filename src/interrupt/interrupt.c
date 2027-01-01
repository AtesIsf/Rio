#include <rio.h>

extern byte udata_end;

void *interrupt_handler_table[IRQ_COUNT];

void interrupts_init() {
    interrupt_handler_table[0] = nullptr;
    interrupt_handler_table[1] = handler_clock;
    interrupt_handler_table[2] = handler_page_fault;
    interrupt_handler_table[3] = handler_syscall;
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
    case SCAUSE_INSTRUCTION_PF: // TODO: may need to implement later
        break;
    case SCAUSE_LOAD_PF:
    case SCAUSE_STORE_PF:
        code = IRQ_PAGE_FAULT;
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
 * Handles user-space interrupts. This means both errors and syscalls.
 * Called from and returns to usertrap.s. Loosely inspired by xv6.
 */

void handler_user_trap() {
    if ((read_sstatus() & SSTATUS_SPP) != 0) {
        panic("handler_user_trap: somehow got here from s-mode");
    }

    write_stvec((uint64) dispatch_interrupt);

    handle_interrupt();
    prepare_return();
}

/* basically xv6's prepare_return(), but modified for xinu */

void prepare_return() {
    clear_sstatus(SSTATUS_SIE);

    struct ProcessTableEntry *proc = &g_process_table[curr_pid];

    write_stvec((uint64) usertrap);

    // setup trapframe
    struct TrapFrame *frame = (struct TrapFrame *) TRAP_FRAME_ADDR;
    frame->kernel_sp = ((uint64) proc->kernel_stack) + PAGE_SIZE;
    frame->kernel_trap = (uint64) handler_user_trap; 

    write_sepc(frame->sepc);

    uint64 mode = read_sstatus();
    mode &= ~SSTATUS_SPP; // back to user mode
    mode |= SSTATUS_SPIE; // restore interrupts
    write_sstatus(mode);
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

status_code handler_page_fault() {
    intmask mask = interrupt_save();

    uint64 val = read_sstatus();
    uint64 cause = read_stval();

    if ((val & SSTATUS_SPP) != 0) {
        panic("kernel space page fault");
    }

    struct ProcessTableEntry *proc = &g_process_table[curr_pid];
    uint64 end = (uint64) &udata_end
               + (uint64) proc->n_heap_pages * PAGE_SIZE;
    if (cause >= end || cause < (uint64) &udata_end) {
        interrupt_restore(mask);
        kill(curr_pid); // segfault
        return ERR;
    }

    status_code result = demand_page((byte *) cause);
    if (result == ERR) {
        interrupt_restore(mask);
        kill(curr_pid);
        return result;
    }

    interrupt_restore(mask);
    return result;
}

status_code handler_syscall() {
    struct TrapFrame *frame = (struct TrapFrame *) TRAP_FRAME_ADDR;
    frame->sepc += 4; // prevents forever loop by advancing user pc

    // better to make this uint64 instead of status code due to SYS_GETPID
    int64 result = OK;

    switch (frame->a0) {
        case SYS_EXIT:
            result = kill(curr_pid);
            break;
        case SYS_CREATE:
            result = handle_syscreate(frame);
            break;
        case SYS_RESUME:
            result = resume(frame->a1);
            break;
        case SYS_KILL:
            if (frame->a1 >= N_PROCS) {
                result = ERR;
            } else {
                result = kill(frame->a1);
            }
            break;
        case SYS_GETPID:
            result = curr_pid;
            break;
        case SYS_LISTPROCS:
            handle_syslistprocs();
            break;
        case SYS_SHUTDOWN:
            *FINISHER = frame->a1 == OK ? FINISH_PASS : FINISH_FAIL;
            break;
        case SYS_GETPROCSTATE:
            pid id = frame->a1;
            if (!validpid(id)) {
                result = PROC_EMPTY;
            } else {
                result = g_process_table[id].state;
            }
            break;
        case SYS_YIELD:
            yield();
            break;

        case SYS_NEWSEM:
            sid sem;
            result = sem_create(frame->a1, &sem) == OK ? sem : ERR;
            break;
        case SYS_SEMWAIT:
            if (frame->a1 >= N_SEM) {
                result = ERR;
            } else {
                result = sem_wait(frame->a1);
            }
            break;
        case SYS_SEMRELEASE:
            if (frame->a1 >= N_SEM) {
                result = ERR;
            } else {
                result = sem_release(frame->a1);
            }
            break;
        case SYS_SEMFREE:
            if (frame->a1 >= N_SEM) {
                result = ERR;
            } else {
                result = sem_free(frame->a1);
            }
            break;

        case SYS_SLEEP:
            result = sleep(frame->a1);
            break;

        case SYS_WRITE:
            pte_t *pte = pte_walk(g_process_table[curr_pid].page_table_root,
                                    (byte *) frame->a1, false);
            if (pte == nullptr
                    || ((*pte & (PTE_V | PTE_R | PTE_U))
                            != (PTE_V | PTE_R | PTE_U))) {
                result = ERR;
            } else {
                char *str = (char *) PTE2PA((uint64) *pte);
                str = (char *) (((uint64) str) + (frame->a1 % PAGE_SIZE));
                result = kprint((const char *) str);
            }
            break;
        case SYS_READ:
            pte = pte_walk(g_process_table[curr_pid].page_table_root,
                                    (byte *) frame->a1, false);
            if (pte == nullptr
                    || ((*pte & (PTE_V | PTE_R | PTE_U))
                            != (PTE_V | PTE_R | PTE_U))) {
                result = ERR;
            } else {
                byte *str = (byte *) PTE2PA((uint64) *pte);
                str = (byte *) (((uint64) str) + (frame->a1 % PAGE_SIZE));
                result = kread(str, frame->a2);
            }
            break;

        case SYS_GETMEM:
            if (frame->a1 > (uint64) INT64_MAX) {
                result = 0;
            } else {
                result = (uint64) grow_heap(
                        g_process_table[curr_pid].page_table_root,
                        (int64) frame->a1);
            }
            break;
        case SYS_FREEMEM:
            if (frame->a1 > (uint64) INT64_MAX) {
                result = 0;
            } else {
                result = (uint64) grow_heap(
                        g_process_table[curr_pid].page_table_root,
                        -(int64) frame->a1);
            }
            break;
        case SYS_MEMUSAGE:
            result = used_page_count();
            break;
        case SYS_MIGRATE:
            result = handle_migration((byte *) frame->a1, frame->a2);
            break;

        default:
            result = ERR;
    }

    // a0 takes the return value
    frame->a0 = result;
    return result;
}

pid handle_syscreate(struct TrapFrame *frame) {
    if (frame == nullptr || frame->a6 > 16) {
        return ERR;
    }

    pte_t *pte = pte_walk(g_process_table[curr_pid].page_table_root,
                            (byte *) frame->a1, false);
    if (pte == nullptr || ((*pte & (PTE_V | PTE_R | PTE_U))
                            != (PTE_V | PTE_R | PTE_U))) {
        return ERR;
    }
    void *fn = (void *) frame->a1;

    pte = pte_walk(g_process_table[curr_pid].page_table_root,
                            (byte *) frame->a5, false);
    if (pte == nullptr || ((*pte & (PTE_V | PTE_R | PTE_U))
                            != (PTE_V | PTE_R | PTE_U))) {
        return ERR;
    }

    char *name = (char *) PTE2PA((uint64) *pte);
    name = (char *) (((uint64) name) + (frame->a5 % PAGE_SIZE));

    // I'm lowkey cheating the system here

    uint64 args[16];
    for (uint64 i = 0; i < frame->a6; i++) {
        uint64 va = frame->a7 + i * sizeof(uint64);
        pte = pte_walk(g_process_table[curr_pid].page_table_root,
                       (byte *) va, false);
        if (va % sizeof(uint64) != 0 || pte == nullptr
                || (*pte & (PTE_V | PTE_R | PTE_U))
                        != (PTE_V | PTE_R | PTE_U)) {
            return ERR;
        }
        args[i] = *(uint64 *) (PTE2PA((uint64) *pte) + va % PAGE_SIZE);
    }

    pid proc = create(fn, true, frame->a2, frame->a3, frame->a4,
                    name, frame->a6, args[0], args[1], args[2], args[3],
                    args[4], args[5], args[6], args[7], args[8], args[9],
                    args[10], args[11], args[12], args[13], args[14], args[15]);

    return proc;
}

void handle_syslistprocs() {
    kputs("\nList of Processes:\n");
    kprint("\tPID 0:\tNULL\n");

    for (uint64 i = 1; i < N_PROCS; i++) {
        struct ProcessTableEntry *proc = &g_process_table[i];
        if (proc->state == PROC_EMPTY) {
            continue;
        }
        kprintf("\tPID %d:\t%s\n", i, proc->name);
    }
    kputs("");
}

status_code handle_migration(byte *va, uint64 n_pages) {
    if (va == nullptr || va < &udata_end || va >= (byte *) MAX_VIRT_ADDR
                      || MAX_VIRT_ADDR - (uint64) va < n_pages * PAGE_SIZE
                      || n_pages == 0) {
        return ERR;
    }

    status_code result = OK;

    struct ProcessTableEntry *proc = &g_process_table[curr_pid];
    for (uint64 i = 0; i < n_pages; i++) {
        pte_t *curr = pte_walk(proc->page_table_root,
                               (byte *) va + i * PAGE_SIZE, false);
        if (curr == nullptr || (*curr & (PTE_V | PTE_U)) != (PTE_V | PTE_U)) {
            result = ERR;
            break;
        }
    }

    return result == OK ? OK : migrate_pages(va, n_pages);
}
