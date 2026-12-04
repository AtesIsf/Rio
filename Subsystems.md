# Subsystems

This document describes each subsystem shown in the architecture
flowchart, including all contributing files and the public API endpoints
(functions) exposed by each subsystem.

## Table of Contents

- [Boot and Kernel Processes](#boot-and-kernel-processes)
- [Memory Manager](#memory-manager)
- [Virtual Memory Manager](#virtual-memory-manager)
- [Process Manager](#process-manager)
- [Interrupt Manager](#interrupt-manager)
- [User Space](#user-space)
- [CPU Scheduler](#cpu-scheduler)
- [Semaphore Manager](#semaphore-manager)
- [Timed Event Manager](#timed-event-manager)
- [Lobby Queues](#lobby-queues)
- [Kernel Library](#kernel-library)
- [Console Driver](#console-driver)

## Boot and Kernel Processes
**Files:** `src/core/boot.s`, `src/core/kernel.c`, `include/kernel/kprocs.h`, `src/core/kmain.c`, `src/core/hunter.c`, `include/kernel/panic.h`, `src/core/panic.c`

| Endpoint | Description |
| :--- | :--- |
| `process kmain(void)` | Main kernel process, created by the boot sequence (priority 64, kernel thread). Creates and resumes `hunter` (priority `INT32_MAX`), then the user-space `init` (priority 64), and returns. |
| `process hunter(void)` | Reaper daemon. Creates `hunter_sem` (count 0), then waits on it. Each time it wakes, it scans pids `1..N_PROCS-1` and frees every `PROC_ZOMBIE`: stack, heap, kernel stack, user image, trap frame and private page tables. The slot then becomes `PROC_EMPTY`. Never returns. |
| `extern sid hunter_sem` | Semaphore that `kill` releases to wake `hunter`. |
| `void panic(const char *msg)` | Prints `msg`, disables interrupts and halts. Never returns. |

## Memory Manager
**Files:** `include/kernel/memory.h`, `src/memory/memory.c`

| Endpoint | Description |
| :--- | :--- |
| `void mem_init(void)` | Initializes the physical page allocator and its bitmap metadata. |
| `byte *kalloc(int32 n)` | Allocates `n` contiguous 4 KiB physical pages. Returns the starting address, or `nullptr` if `n <= 0` or no such run is free. Pages are not zeroed. |
| `syscall kfree(byte *base, int32 n)` | Deallocates `n` contiguous 4 KiB physical pages starting at `base`. Returns `ERR` for `nullptr`, `n <= 0`, or a page that is already free; `OK` otherwise. |

## Virtual Memory Manager
**Files:** `include/kernel/vm.h`, `src/memory/vm.c`, `include/kernel/hardwaredef.h`

| Endpoint | Description |
| :--- | :--- |
| `void vm_init(void)` | Builds the kernel page table and enables Sv39 paging (`satp`). |
| `void kernel_vm_init(void)` | Identity-maps MMIO (root slot 0) and RAM (root slot 2) into `kernel_page_table`: kernel text `R\|X`, everything else `R\|W`, no `U`. |
| `struct ProcImageData user_vm_init(pte_t *root, byte *stack, uint32 n_stack_pages, byte *heap, uint32 n_heap_pages)` | Builds a user address space in `root`. Maps the stack below `MAX_VIRT_ADDR`, the heap at `udata_end`, a private copy of the user image at `0xC000_0000` (`.utext` `U\|R\|X`, `.urodata` `U\|R`, `.udata` `U\|R\|W`), and the trap frame at `TRAP_FRAME_ADDR` (`R\|W`, no `U`). Shares root slots 0 and 2 with the kernel. On failure, `image_start` is `nullptr`. |
| `status_code map_pages(pte_t *root, byte *src, byte *dest, uint64 n_pages, uint64 flags)` | Maps `n_pages` virtual pages at `src` to physical pages at `dest` with `flags \| PTE_V`. Both must be page-aligned. Panics on remapping a valid PTE. |
| `status_code unmap_pages(pte_t *root, byte *addr, uint64 n_pages, bool free)` | Clears the leaf PTEs of `n_pages` pages at `addr`. Frees each mapped page if `free` is true. |
| `pte_t *pte_walk(pte_t *root, byte *va, bool alloc)` | Returns the leaf PTE address for `va`, allocating intermediate tables if `alloc` is true. Returns `nullptr` on error or `va >= MAX_VIRT_ADDR`. |
| `status_code free_page_table(pte_t *root)` | Frees a user root and its private intermediate tables. Skips the shared slots 0 and 2. Returns `ERR` for `nullptr` or `kernel_page_table`. |
| `INIT_SATP(root)` | Macro: the `satp` value (Sv39 mode + root PPN) for a page table root. |

## Process Manager
**Files:** `include/kernel/process.h`, `src/process/process.c`, `src/process/firstrunwrapper.s`, `src/process/firstuserrun.s`

| Endpoint | Description |
| :--- | :--- |
| `syscall create(void *fn, bool user_space, int32 priority, uint32 n_stack_pages, uint32 n_heap_pages, const char *name, int32 n_args, ...)` | Allocates the stack, heap and kernel stack, and sets up a new suspended process (`PROC_SUSP`). For a user process, also builds its address space (`user_vm_init`) and a trap frame that enters `fn` in U-mode, with its arguments in `a0..a7` and the rest on the user stack. Returns the pid or `ERR`. |
| `syscall resume(pid id)` | Transitions a process to `PROC_READY`, inserts it into the scheduler ready queue, and calls `yield()`. Returns `ERR` for `PROC_CURR`, `PROC_READY`, `PROC_EMPTY` and `PROC_ZOMBIE` processes. |
| `syscall kill(pid id)` | Removes a process from its queue (ready queue, semaphore lobby, or delta list), marks it `PROC_ZOMBIE` and releases `hunter_sem`. The hunter frees its resources before `kill` returns. Never returns when killing the current process. Rejects pid 0, `PROC_EMPTY` and `PROC_ZOMBIE`. |
| `void procend(void)` | Return address of every kernel thread; kills the current process. |
| `int32 get_valid_pid(void)` | Returns the lowest `PROC_EMPTY` slot, or -1 if the table is full. |
| `void first_run_wrapper(void)` | Assembly entry for a new kernel thread: moves its arguments into `a0..a7` and jumps to `fn` with `ra = procend`. |
| `void first_user_run(void)` | Assembly entry for a new user process: calls `prepare_return` and jumps to `userret`. |

## Interrupt Manager
**Files:** `include/kernel/interrupt.h`, `src/interrupt/interrupt.c`, `src/interrupt/interruptdispatcher.s`, `include/kernel/hardwaredef.h`

| Endpoint | Description |
| :--- | :--- |
| `void interrupts_init(void)` | Fills the handler table and points `stvec` at `dispatch_interrupt`. |
| `void dispatch_interrupt(void)` | Assembly S-mode trap vector: saves caller-saved registers on the kernel stack, calls `handle_interrupt`, restores them and runs `sret`. |
| `status_code handle_interrupt(void)` | Maps `scause` to an IRQ (`get_irq`) and calls its handler. |
| `irq get_irq(void)` | Returns `IRQ_CLOCK`, `IRQ_PG_FAULT` (instruction, load and store page faults) or `IRQ_SYSCALL` for the current `scause`. Panics on any other cause. |
| `status_code handler_clock(void)` | Re-arms `stimecmp`, advances the delta list, and yields every `QUANTUM` ticks. |
| `status_code handler_page_fault(void)` | Kills the current process for a U-mode fault; panics for an S-mode fault. |
| `status_code handler_syscall(void)` | Advances the user `sepc` past `ecall` and dispatches on `a7` (see [User Space](#user-space)). |
| `intmask interrupt_save(void)` | Atomically disables supervisor interrupts (`sstatus.SIE`) and returns the previous interrupt mask (enters a critical section). |
| `void interrupt_restore(intmask mask)` | Restores supervisor interrupts to the given mask state (exits a critical section). |

## User Space
**Files:** `src/memory/usertrap.s`, `src/interrupt/interrupt.c`, `src/user/userexit.s`, `include/user/init.h`, `src/user/init.c`, `include/user/riostd.h`

| Endpoint | Description |
| :--- | :--- |
| `void usertrap(void)` | Assembly U-mode trap vector: saves all 31 user registers and `sepc` into the trap frame (`TRAP_FRAME_ADDR`), switches to the process's kernel stack, and calls `kernel_trap` (`handler_user_trap`). |
| `void userret(void)` | Restores the user registers from the trap frame, runs `fence.i`, and runs `sret` into U-mode. |
| `void handler_user_trap(void)` | Points `stvec` at `dispatch_interrupt`, handles the trap via `handle_interrupt`, then calls `prepare_return`. |
| `void prepare_return(void)` | Before returning to U-mode: disables interrupts, sets `stvec = usertrap`, fills the trap frame's `kernel_sp` and `kernel_trap`, sets `sepc`, and sets `sstatus` (`SPP = 0`, `SPIE = 1`). |
| `void user_proc_exit(void)` | User-mode return address of every user process (`.utext`): calls `sys_exit`. |
| `process init(void)` | First user-space process, started by `kmain`. |

| Syscall | `a7` | Description |
| :--- | :---: | :--- |
| `sys_exit` | 1 | Kills the calling process. |

## CPU Scheduler
**Files:** `include/kernel/scheduler.h`, `src/scheduler/scheduler.c`, `src/scheduler/cswtch.s`, `include/kernel/schedqueue.h`, `src/scheduler/schedqueue.c`

| Endpoint | Description |
| :--- | :--- |
| `syscall yield(void)` | Core scheduler endpoint. Re-enqueues the current process if it is still running, dequeues the highest-priority ready process, and switches to it, including its page table (`satp`). |
| `void cswtch(struct Context *prev, struct Context *next, uint64 satp)` | Assembly context switch: saves `ra`, `sp`, `sstatus` and `s0..s11`, loads the next context, installs `satp`, and runs `sfence.vma`. |
| `syscall scheduler_add(pid id)` | Inserts a process into the scheduler's ready queue according to its priority. Equal priorities are FIFO. |
| `syscall scheduler_remove(pid id)` | Removes a process from the scheduler's ready queue by pid. |
| `bool sched_queue_includes(pid id)` | Returns whether a process is in the ready queue. |

## Semaphore Manager
**Files:** `include/kernel/semaphore.h`, `src/semaphore/semaphore.c`

| Endpoint | Description |
| :--- | :--- |
| `syscall sem_create(int32 count, sid *id)` | Allocates an unused semaphore initialized with `count` and returns its descriptor ID. |
| `syscall sem_wait(sid id)` | Decrements the semaphore count; if it goes negative, places the calling process into the semaphore wait lobby and yields the CPU. |
| `syscall sem_release(sid id)` | Increments the semaphore count; if processes are waiting, dequeues the next process from the lobby and resumes it. |
| `syscall sem_free(sid id)` | Deallocates a semaphore and unblocks/resumes all waiting processes. |
| `syscall sem_abort(sid id, pid proc_id)` | Removes a waiting process from a semaphore without granting the resource. |

## Timed Event Manager
**Files:** `include/kernel/delta.h`, `src/timed/delta.c`, `include/kernel/sleep.h`, `src/timed/sleep.c`, `include/kernel/clock.h`, `src/timed/clock.c`

| Endpoint | Description |
| :--- | :--- |
| `void clock_init(void)` | Arms the first timer interrupt (`stimecmp`). |
| `status_code delta_tick(void)` | Called from the clock handler: decrements the head of the delta list and resumes every process whose delay reached zero. |
| `syscall sleep(uint64 ms)` | Suspends the calling process for `ms` milliseconds by inserting it into the delta list and calling `yield()`. `sleep(0)` just yields. |
| `syscall unsleep(pid id)` | Cancels a sleeping process's timer early, removing it from the delta list and calling `resume()`. |
| `syscall sleep_abort(pid id)` | Removes a sleeping process from the delta list without resuming it (used by `kill`). |

## Lobby Queues
**Files:** `include/kernel/lobby.h`, `src/common/lobby.c`

Shared linked-list queues used by the semaphore lobbies and the delta
list. All calls must run with interrupts disabled.

| Endpoint | Description |
| :--- | :--- |
| `void lobby_init(void)` | Initializes the lobby entry pool. |
| `status_code lobby_enqueue(struct LobbyEntry *head, pid id, uint64 delta)` | Inserts `id` ordered by `delta`. Semaphores use `delta = 0` to keep FIFO order. |
| `status_code lobby_dequeue(struct LobbyEntry *head, pid *id)` | Removes the first entry and writes its pid to `id`. |
| `status_code lobby_peek(struct LobbyEntry *head, pid *id, uint64 *delta)` | Reads the first entry without removing it. |
| `status_code lobby_remove(struct LobbyEntry *head, pid id)` | Removes `id` from the queue. |
| `status_code decrement_delta(struct LobbyEntry *head, pid id)` | Decrements the delta of `id` (delta-list helper). |

## Kernel Library
**Files:** `include/kernel/klib.h`, `src/klib/kmemcpy.c`, `src/klib/kmemset.c`

| Endpoint | Description |
| :--- | :--- |
| `status_code kmemcpy(byte *dest, byte *src, uint64 len)` | Copies `len` bytes from `src` to `dest`. Returns `ERR` if either pointer is `nullptr`. |
| `status_code kmemset(byte *dest, byte val, uint64 len)` | Sets `len` bytes at `dest` to `val`. Returns `ERR` if `dest` is `nullptr`. |

## Console Driver
**Files:** `include/kernel/kprint.h`, `src/console/kprint.c`

| Endpoint | Description |
| :--- | :--- |
| `status_code kputc(char c)` | Transmits a single character to the 16550 UART serial transmitter register (`UART_ADDR`). |
| `status_code kprint(const char *str)` | Transmits a null-terminated string to UART by repeatedly calling `kputc`. |
| `status_code kputs(const char *str)` | Transmits a null-terminated string followed by a newline (`\n`) to UART. |
| `void kprintf(const char *format, ...)` | Kernel formatted printing function supporting `%d`, `%i`, `%u`, `%x`, `%p`, `%c`, and `%s`. |
| `void kvprintf(const char *format, va_list arg)` | Core variadic formatted string emitter writing directly to UART. |
