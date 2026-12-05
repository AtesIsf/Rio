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
- [Shell](#shell)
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
| `void __kentry(void)` | S-mode entry point reached from `boot.s`. Initializes memory, interrupts, paging, the process table, lobbies, semaphores, the delta list, the ready queue, the clock and the UART buffers (`uart_init`), enables `sstatus.SIE`, creates `kmain` (priority 64), registers it as immortal and resumes it, then becomes the null process (pid 0, also immortal) and spins forever. Restarts nothing. Never returns. |
| `process kmain(void)` | Boot-time kernel process (priority 64, kernel thread). Creates `hunter` (priority `INT32_MAX`), the console daemons `uart_reader` and `uart_writer` (priority 64), and the user-space `init` (priority 64), registering each as immortal before resuming it. Then unregisters itself and returns, so `procend` kills it and pid 1 becomes free. |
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
| `uint64 used_page_count(void)` | Returns the number of pages in use: the kernel image and the allocator metadata (counted by `mem_init`), plus every page `kalloc` handed out and `kfree` has not taken back. |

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
| `void process_table_init(void)` | Marks every slot except pid 0 as `PROC_EMPTY` with an empty name, gives pid 0 (the null process) `kernel_page_table`, clears the immortal flags and registers pid 0 as immortal. |
| `syscall create(void *fn, bool user_space, int32 priority, uint32 n_stack_pages, uint32 n_heap_pages, const char *name, int32 n_args, ...)` | Allocates the stack, heap and kernel stack, and sets up a new suspended process (`PROC_SUSP`). For a user process, also builds its address space (`user_vm_init`) and a trap frame that enters `fn` in U-mode, with its arguments in `a0..a7` and the rest on the user stack. Copies `name` into the table entry's own `name[PROC_NAMELEN]` (32 bytes, truncated and null-terminated), so it outlives the caller. Returns the pid or `ERR`. |
| `syscall resume(pid id)` | Transitions a process to `PROC_READY`, inserts it into the scheduler ready queue, and calls `yield()`. Returns `ERR` for an invalid pid and for `PROC_CURR`, `PROC_READY`, `PROC_EMPTY` and `PROC_ZOMBIE` processes. Accepts `PROC_SUSP`, `PROC_SLEEP` and `PROC_WAIT`, so the semaphore and delta-list code can wake the processes they dequeue. |
| `syscall kill(pid id)` | Removes a process from its queue (ready queue, semaphore lobby, or delta list), marks it `PROC_ZOMBIE` and releases `hunter_sem`. The hunter frees its resources before `kill` returns. Never returns when killing the current process. Rejects invalid pids, immortal processes, `PROC_EMPTY` and `PROC_ZOMBIE`. |
| `status_code register_immortal(pid id)` | Marks `id` immortal: `kill` refuses it. Returns `ERR` for an invalid pid. |
| `status_code unregister_immortal(pid id)` | Clears the immortal flag of `id`. Returns `ERR` for an invalid pid. |
| `bool is_immortal(pid id)` | Returns whether `id` is immortal; `false` for an invalid pid. |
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
| `irq get_irq(void)` | Returns `IRQ_CLOCK`, `IRQ_PG_FAULT` (instruction, load and store page faults) or `IRQ_SYSCALL` for the current `scause`. External and software interrupts return `IRQ_UNKNOWN` (not handled yet). Panics on any other cause. |
| `status_code handler_clock(void)` | Re-arms `stimecmp`, advances the delta list, and yields every `QUANTUM` ticks. |
| `status_code handler_page_fault(void)` | Kills the current process for a U-mode fault; panics for an S-mode fault. |
| `status_code handler_syscall(void)` | Advances the user `sepc` past `ecall`, dispatches on the syscall number in `a0`, and writes the result back to `a0` (see [User Space](#user-space)). |
| `void handle_syslistprocs(void)` | Kernel side of `SYS_LISTPROCS`. Prints the pid and name of every process that is not `PROC_EMPTY`. |
| `pid handle_syscreate(struct TrapFrame *frame)` | Kernel side of `SYS_CREATE`. Checks that `fn`, `name` and each argument lie in user-readable pages (`PTE_V\|PTE_R\|PTE_U`), copies up to 16 arguments in through their physical addresses, and calls `create` with `user_space = true`. Returns the new pid or `ERR`. |
| `intmask interrupt_save(void)` | Atomically disables supervisor interrupts (`sstatus.SIE`) and returns the previous interrupt mask (enters a critical section). |
| `void interrupt_restore(intmask mask)` | Restores supervisor interrupts to the given mask state (exits a critical section). |

## User Space
**Files:** `src/memory/usertrap.s`, `src/interrupt/interrupt.c`, `src/user/userexit.s`, `include/user/init.h`, `src/user/init.c`, `include/user/riostd.h`, `src/user/lib/syscall.s`, `src/user/lib/stdproc.c`, `src/user/lib/stdsem.c`, `src/user/lib/stdtimed.c`, `src/user/lib/stdcon.c`, `src/user/lib/stdmem.c`, `src/user/lib/stdstr.c`

User code (`src/user/`) is linked at `0xC000_0000` and has its own
symbol namespace: the Makefile links it into one object and keeps only
`init` and `user_proc_exit` global, so user and kernel names never
clash.

| Endpoint | Description |
| :--- | :--- |
| `void usertrap(void)` | Assembly U-mode trap vector: saves all 31 user registers and `sepc` into the trap frame (`TRAP_FRAME_ADDR`), switches to the process's kernel stack, and calls `kernel_trap` (`handler_user_trap`). |
| `void userret(void)` | Restores the user registers from the trap frame, runs `fence.i`, and runs `sret` into U-mode. |
| `void handler_user_trap(void)` | Points `stvec` at `dispatch_interrupt`, handles the trap via `handle_interrupt`, then calls `prepare_return`. |
| `void prepare_return(void)` | Before returning to U-mode: disables interrupts, sets `stvec = usertrap`, fills the trap frame's `kernel_sp` and `kernel_trap`, sets `sepc`, and sets `sstatus` (`SPP = 0`, `SPIE = 1`). |
| `void user_proc_exit(void)` | User-mode return address of every user process (`.utext`): puts `SYS_EXIT` in `a0` and runs `ecall`. |
| `process init(void)` | First user-space process, started by `kmain` and immortal. Creates and resumes `rio_shell` (priority 64), then loops forever: when the shell's slot becomes `PROC_EMPTY` (after `exit`), it starts a new shell. Polls with `yield()`. Never returns. |
| `uint64 syscall(enum SyscallCode code, uint64 args[7])` | Assembly user stub: loads `args[0..6]` into `a1..a7` (the code is already in `a0`), runs `ecall` and returns `a0`. The array must always hold 7 elements. |

### Syscall ABI

`a0` holds the syscall number, `a1..a7` hold up to 7 arguments, and the
result comes back in `a0`. The numbers are `enum SyscallCode`, defined
identically in `include/user/riostd.h` and `include/kernel/ktypes.h`.
Every wrapper below lives in `src/user/lib/` and calls `syscall()`.

| Syscall | `a0` | User wrapper | Kernel behaviour |
| :--- | :---: | :--- | :--- |
| `SYS_EXIT` | 0 | `status_code exit()` | `kill(curr_pid)`. Never returns. |
| `SYS_CREATE` | 1 | `pid create(void *fn, int32 priority, uint32 n_stack_pages, uint32 n_heap_pages, const char *name, uint32 n_args, ...)` | `handle_syscreate`: `a1` fn, `a2` priority, `a3` stack pages, `a4` heap pages, `a5` name, `a6` arg count (at most 16), `a7` pointer to the argument array. Creates a suspended user process and returns its pid, or `ERR`. User space cannot create kernel processes. |
| `SYS_RESUME` | 2 | `status_code resume(pid id)` | `resume(a1)`. |
| `SYS_KILL` | 3 | `status_code kill(pid id)` | `ERR` if `a1 >= N_PROCS`, otherwise `kill(a1)`. |
| `SYS_GETPID` | 4 | `pid get_pid()` | Returns `curr_pid`. |
| `SYS_LISTPROCS` | 5 | `status_code proclist()` | `handle_syslistprocs`: prints every live process. |
| `SYS_SHUTDOWN` | 6 | `status_code shutdown(status_code code)` | Writes `FINISH_PASS` to the QEMU finisher (`0x100000`) if `a1 == OK`, otherwise `FINISH_FAIL`. QEMU exits. |
| `SYS_GETPROCSTATE` | 7 | `uint8 procstate(pid proc)` | Returns the `enum ProcState` of pid `a1`. |
| `SYS_YIELD` | 8 | `status_code yield()` | `yield()`. |
| `SYS_NEWSEM` | 9 | `sid new_semaphore(int32 count)` | `sem_create(a1)` with `a1` as the starting count. Returns the new sid or `ERR`. |
| `SYS_SEMWAIT` | 10 | `status_code semaphore_wait(sid sem)` | `ERR` if `a1 >= N_SEM`, otherwise `sem_wait(a1)`. |
| `SYS_SEMRELEASE` | 11 | `status_code semaphore_release(sid sem)` | `ERR` if `a1 >= N_SEM`, otherwise `sem_release(a1)`. |
| `SYS_SEMFREE` | 12 | `status_code free_semaphore(sid sem)` | `ERR` if `a1 >= N_SEM`, otherwise `sem_free(a1)`. |
| `SYS_SLEEP` | 13 | `status_code sleep(uint64 ms)` | `sleep(a1)`. |
| `SYS_WRITE` | 14 | `status_code write(const char *str)` | Translates `a1` through the caller's page table (requires `PTE_V\|PTE_R\|PTE_U`) and prints it with `kprint`. The string must not cross a page boundary. |
| `SYS_READ` | 15 | `status_code read(byte *buf, uint64 len)` | Translates `a1` like `SYS_WRITE` and fills it with `kread`, reading at most `a2` characters. `kread` echoes the input, handles Backspace, and stops at Enter (`\r` or `\n`), which it replaces with `\0`. The buffer must not cross a page boundary. |
| `SYS_GETPAGES` | 16 | `byte *get_pages(uint64 n_pages)` | Not implemented: returns `ERR`. |
| `SYS_FREEPAGES` | 17 | `status_code free_pages(uint64 n_pages)` | Not implemented: returns `ERR`. |
| `SYS_MEMUSAGE` | 18 | `uint64 mem_usage()` | Returns `used_page_count()`. The wrapper multiplies it by 4 and returns KiB. |
| unknown | ≥ 19 | — | Returns `ERR`. |

### User Library Helpers

Functions in `src/user/lib/` that are not syscall wrappers.

| Endpoint | Description |
| :--- | :--- |
| `status_code memcpy(byte *dest, byte *src, uint64 len)` | Copies `len` bytes. Returns `ERR` if either pointer is `nullptr`. |
| `status_code memset(byte *dest, byte val, uint64 len)` | Sets `len` bytes to `val`. Returns `ERR` if `dest` is `nullptr`. |
| `int32 strncmp(const char *s1, const char *s2, int32 n)` | Compares at most `n` characters, like the C standard function. |
| `uint64 strlen(const char *str)` | Returns the length of `str`. |
| `int32 atoi(const char *str)` | Parses leading decimal digits and stops at the first non-digit. Returns 0 if there are none. |
| `uint64 uptime()` | Returns the `time` CSR (`rdtime`): ticks since boot, no syscall. The shell assumes 10 MHz (10,000,000 ticks per second). |
| `void printf(const char *format, ...)` | User-space `kprintf`: same conversions (`%d`, `%i`, `%u`, `%o`, `%x`, `%p`, `%c`, `%s`). Every piece goes out through `write()`, so each character can cost one `SYS_WRITE`. |

## Shell
**Files:** `include/user/shell.h`, `src/user/shell.c`

A U-mode process started (and restarted) by `init`. It prints a
turquoise welcome banner, then loops: prints `>>> `, reads a line with
`read()`, and runs the matching command from the `cmds` function
pointer table.

| Endpoint | Description |
| :--- | :--- |
| `process rio_shell(void)` | The shell loop. Never returns on its own; `exit` ends it. |
| `uint32 decode_cmd(const byte *buf)` | Returns the `cmds` index of the command that `buf` starts with, or 0 (no command) if none matches. |

| Command | Handler | Behaviour |
| :--- | :--- | :--- |
| `?` | `cmd_help` | Lists the commands. |
| `exit` | `cmd_exit` | Exits the shell; `init` starts a new one. |
| `shutdown` | `cmd_shutdown` | `shutdown(OK)`: QEMU exits. |
| `proclist` | `cmd_proclist` | `proclist()`. |
| `getpid` | `cmd_getpid` | Prints `get_pid()`. |
| `sleep <ms>` | `cmd_sleep` | `sleep(ms)`. |
| `clear` | `cmd_clear` | Sends `ESC[2J ESC[H`: clears the screen and moves the cursor to the top-left. |
| `echo <msg>` | `cmd_echo` | Prints `<msg>`. |
| `kill <pid>` | `cmd_kill` | `kill()` on the `atoi`-parsed `<pid>`. Killing `rio_shell` makes `init` start a new one. Immortal processes (the null process, `hunter`, the UART daemons and `init`) are rejected. |
| `spawn <n>` | `cmd_spawn` | Creates and resumes `foo`, a user process that sleeps forever, with priority `<n>`. `<n>` must be at least 1, and exactly one space must follow `spawn`. |
| `fetch` | `cmd_fetch` | Prints a system info fetch with the bird logo. Uptime comes from `uptime()` and memory use from `mem_usage()` (against a hardcoded 128 MiB); the other values are hardcoded. |

## CPU Scheduler
**Files:** `include/kernel/scheduler.h`, `src/scheduler/scheduler.c`, `src/scheduler/cswtch.s`, `include/kernel/schedqueue.h`, `src/scheduler/schedqueue.c`

| Endpoint | Description |
| :--- | :--- |
| `syscall yield(void)` | Core scheduler endpoint. Re-enqueues the current process if it is still running, dequeues the highest-priority ready process, and switches to it, including its page table (`satp`). |
| `void cswtch(struct Context *prev, struct Context *next, uint64 satp)` | Assembly context switch: saves `ra`, `sp`, `sstatus` and `s0..s11`, loads the next context, installs `satp`, and runs `sfence.vma`. |
| `syscall scheduler_add(pid id)` | Inserts a process into the scheduler's ready queue according to its priority. Equal priorities are FIFO. |
| `syscall scheduler_remove(pid id)` | Removes a process from the scheduler's ready queue by pid. |
| `void sched_queue_init(void)` | Initializes the ready queue's head and tail sentinels and enqueues the null process (pid 0) at priority `INT32_MIN + 1`. |
| `status_code sched_queue_enqueue(pid id, int32 priority)` | Inserts `id` ordered by priority (used by `scheduler_add`). |
| `status_code sched_queue_dequeue(pid *id)` | Removes the highest-priority process and writes its pid to `id`. |
| `status_code sched_queue_remove(pid id)` | Removes `id` from the ready queue (used by `scheduler_remove`). |
| `bool sched_queue_includes(pid id)` | Returns whether a process is in the ready queue. |

## Semaphore Manager
**Files:** `include/kernel/semaphore.h`, `src/semaphore/semaphore.c`

| Endpoint | Description |
| :--- | :--- |
| `void semaphore_init(void)` | Marks all `N_SEM` semaphores as free. |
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
| `void delta_init(void)` | Initializes the delta list head (`g_delta`). |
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
**Files:** `include/kernel/kprint.h`, `src/console/kprint.c`, `include/kernel/kread.h`, `src/console/kread.c`, `include/kernel/uartdriver.h`, `src/console/uartdriver.c`, `include/kernel/hardwaredef.h`

Console I/O goes through two 512-byte ring buffers, one per direction.
Each buffer is a bounded producer/consumer queue with two counting
semaphores: `*_prod` counts free slots (starts at 512) and `*_cons`
counts filled slots (starts at 0). The UART is polled (LSR bits DR and
THRE); its interrupt is not used yet.

```
kputc --uart_sendchar--> write_buf --> uart_writer --> THR
kgetc <--uart_readchar-- read_buf  <-- uart_reader <-- RBR
```

While `uart_ready` is false, `kputc` and `kgetc` access the UART
directly instead.

| Endpoint | Description |
| :--- | :--- |
| `status_code uart_init(void)` | Creates the four buffer semaphores, resets both rings and sets `uart_ready`. Called by `__kentry`. Returns `ERR` if a semaphore cannot be created. |
| `extern bool uart_ready` | Whether `kputc` and `kgetc` use the buffers. |
| `process uart_writer(void)` | Kernel daemon. Waits on `write_cons`, takes the next byte, polls LSR until THRE is set, writes it to THR, and releases `write_prod`. Never returns. |
| `process uart_reader(void)` | Kernel daemon. Polls LSR until DR is set (calling `yield()` meanwhile), reads RBR, waits on `read_prod`, stores the byte and releases `read_cons`. It does not echo; `kread` does. Never returns. |
| `status_code uart_sendchar(char c)` | Producer for `write_buf`. Blocks on `write_prod` while the buffer is full. |
| `char uart_readchar(void)` | Consumer for `read_buf`. Blocks on `read_cons` until a byte arrives. |
| `status_code kputc(char c)` | `uart_sendchar(c)` if `uart_ready`, otherwise writes `c` straight to THR. |
| `status_code kprint(const char *str)` | Prints a null-terminated string with `kputc`. |
| `status_code kputs(const char *str)` | Prints a null-terminated string followed by a newline (`\n`). |
| `void kprintf(const char *format, ...)` | Kernel formatted printing function supporting `%d`, `%i`, `%u`, `%o`, `%x`, `%p`, `%c`, and `%s`. |
| `void kvprintf(const char *format, va_list arg)` | Core of `kprintf`; emits every character with `kputc`. |
| `char kgetc(void)` | `uart_readchar()` if `uart_ready`, otherwise reads RBR directly. |
| `status_code kread(byte *buf, uint64 len)` | Reads characters with `kgetc` until Enter or `len` characters, echoing each with `kputc`. Backspace (`\b` or DEL) drops the last character and prints `\b \b`. Enter (`\r` or `\n`) is echoed as `\n` and replaced with `\0`. Returns `ERR` for `nullptr`. |
