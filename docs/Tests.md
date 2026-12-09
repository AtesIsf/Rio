# Tests

This document lists every check in the kernel test suite, grouped by
the subsystems of [Subsystems.md](Subsystems.md). Each row is one
`CHECK`: the file it lives in, the name it reports, and what it
verifies.

## Table of Contents

- [Running the Suite](#running-the-suite)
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

## Running the Suite

`make test` builds `rio-test.elf` and runs it in QEMU. The Makefile
links `test/kmain.c` and `test/init.c` in place of the real `kmain` and
`init`. The test `kmain` starts the same processes and stays alive
(`__kentry` registers it immortal), and `init` is the test runner,
started as a kernel thread. It runs each subsystem's tests, prints the
number of passed checks ("Verified Invariants") and failed ones
("Defects Exposed"), and exits QEMU through the finisher with pass or
fail.

`CHECK(name, cond)` (`test/check.h`) is silent on a pass and prints
`[DEFECT] name (file:line)` on a fail. Lines marked `[EXPECTED]` show
output that a test causes on purpose, and `[SKIP]` marks tests that
need UART loopback when it is not available. Three checks run after the
summary because a defect there hangs or panics the kernel instead of
failing a `CHECK`: `kmain_is_immortal`, the null process check and
`sys_create_passes_user_args`.

U-mode tests run code from `test/user/fixture.c`, which replaces
`src/user/init.c` in the test user image. Its `g_ufix_data` slots
(`test/user/ufix.h`) let kernel tests pick a syscall and its arguments
and read back the result.

## Boot and Kernel Processes

| File | Test | What it tests |
| :--- | :--- | :--- |
| `test/core/test_hunter.c` | `hunter_blocks_between_kills` | Before and after the kills below, `hunter` is `PROC_WAIT` on `hunter_sem` (count -1) and not in the ready queue. |
| `test/core/test_hunter.c` | `hunter_reaps_killed_suspended` | Killing a `PROC_SUSP` process empties its slot and frees its stack, heap and kernel stack before `kill` returns. |
| `test/core/test_hunter.c` | `hunter_spares_live_procs` | A hunter scan leaves `PROC_READY`, `PROC_SLEEP` and `PROC_WAIT` processes alone. |
| `test/core/test_hunter.c` | `hunter_reaps_killed_ready` | Same as the suspended case, for a `PROC_READY` process. |
| `test/core/test_hunter.c` | `hunter_reaps_killed_sleeping` | Same as the suspended case, for a `PROC_SLEEP` process. |
| `test/core/test_hunter.c` | `hunter_reaps_killed_waiting` | Same as the suspended case, for a `PROC_WAIT` process. |
| `test/core/test_hunter.c` | `hunter_reaped_slot_reused` | `create` hands out a reaped slot again. |
| `test/core/test_hunter.c` | `hunter_never_reaps_pid_0` | A scan skips pid 0 even when it is marked `PROC_ZOMBIE`. |
| `test/process/test_process.c` | `hunter_reaps_last_slot` | The scan reaches pid `N_PROCS - 1`. |
| `test/process/test_uproc.c` | `kmain_is_immortal` | `kill(kmain)` returns `ERR` while `kmain` is registered immortal. |
| `test/process/test_uproc.c` | `null_proc_runs_on_kernel_table` | With `kmain` unregistered and killed, and `uart_reader` killed, so that only pid 0 is ready, `sleep(1)` returns `OK` (the scheduler switched to the null process and back), and `satp` is `kernel_page_table` afterwards. Runs after the summary: a hang is a defect. |

## Memory Manager

| File | Test | What it tests |
| :--- | :--- | :--- |
| `test/memory/test_memory.c` | `mem_rejects_bad_args` | `kalloc(0)` and `kalloc(-1)` return `nullptr`; `kfree` with `nullptr`, `n = 0` or `n = -1` returns `ERR`. |
| `test/memory/test_memory.c` | `kalloc_aligned_in_ram_disjoint` | Blocks of 1, 3 and 1 pages are page-aligned, above the metadata page, below `RAM_END`, and do not overlap. |
| `test/memory/test_memory.c` | `kfree_double_free_rejected` | Freeing the same page twice returns `ERR` the second time. |
| `test/memory/test_memory.c` | `kfree_partial_overlap_atomic` | Freeing 2 pages when the second is already free returns `ERR` and frees nothing. |
| `test/memory/test_memory.c` | `kfree_rejects_outside_ram` | `kfree` rejects `RAM_END` and `KERNEL_BASE` (the kernel image). |
| `test/memory/test_memory.c` | `kfree_rejects_metadata_page` | `kfree` rejects the page that holds the allocator bitmap. |
| `test/memory/test_memory.c` | `kalloc_oversize_fails` | A request larger than RAM returns `nullptr`. |
| `test/memory/test_memory.c` | `used_pages_kalloc_adds_n` | `kalloc(3)` raises `used_page_count()` by exactly 3. |
| `test/memory/test_memory.c` | `used_pages_kfree_subtracts_n` | `kfree(a, 3)` brings `used_page_count()` back down by exactly 3. |
| `test/memory/test_memory.c` | `used_pages_failed_kalloc_keeps` | A failed `kalloc` leaves `used_page_count()` unchanged. |
| `test/memory/test_memory.c` | `used_pages_rejected_kfree_keeps` | A rejected `kfree` (double free, partly free range) leaves `used_page_count()` unchanged. |
| `test/memory/test_memory.c` | `used_pages_image_plus_bitmap` | `used_page_count()` equals the pages below the metadata page (kernel image) plus the set bits in the bitmap. |

## Virtual Memory Manager

| File | Test | What it tests |
| :--- | :--- | :--- |
| `test/memory/test_memory.c` | `text_end_page_aligned` | The linker symbol `text_end` is page-aligned and lies between `KERNEL_BASE` and `kernel_end`. |
| `test/vm/test_vm.c` | `vm_satp_mode_sv39` | `satp` is in Sv39 mode and its root lies in RAM. |
| `test/vm/test_vm.c` | `vm_kernel_text_data_wx` | The last kernel text page is mapped `R\|X` and the first page after it `R\|W`, both identity-mapped. |
| `test/vm/test_vm.c` | `vm_macros_sv39_layout` | `VPN_INDEX`, `PA2PTE`, `PTE2PA` and `PTE_FLAGS` follow the Sv39 bit layout, including 56-bit physical addresses. |
| `test/vm/test_vm.c` | `pte_walk_null_paths_alloc_nothing` | `pte_walk` returns `nullptr` for a `nullptr` root, a VA above `MAX_VIRT_ADDR`, or an unmapped VA without `alloc`, and allocates nothing. |
| `test/vm/test_vm.c` | `pte_walk_rejects_max_virt_addr` | `pte_walk` rejects `MAX_VIRT_ADDR` itself, which is not a valid Sv39 VA. |
| `test/vm/test_vm.c` | `pte_walk_alloc_builds_path` | With `alloc`, the walk builds valid non-leaf PTEs and an empty leaf table; a second walk finds the same PTE, and the next page's PTE is next to it. |
| `test/vm/test_vm.c` | `map_pages_rejects_bad_args` | `map_pages` rejects a `nullptr` root and an unaligned VA or PA, and maps nothing. |
| `test/vm/test_vm.c` | `map_pages_zero_pages_maps_nothing` | `map_pages` with 0 pages leaves the table empty. |
| `test/vm/test_vm.c` | `map_pages_maps_exactly_n` | Mapping 2 pages sets exactly 2 leaf PTEs with the right PAs and flags, leaving the neighbours empty. |
| `test/vm/test_vm.c` | `user_image_lma_mirrors_vma` | The user image starts at `VIRT_USER_BASE`, its load copy is page-aligned and inside the kernel image, and its section offsets match. |
| `test/vm/test_vm.c` | `free_page_table_frees_root` | `free_page_table` frees the root. |
| `test/vm/test_vm.c` | `free_page_table_frees_private_tables` | `free_page_table` frees the intermediate tables of low and high user mappings. |
| `test/vm/test_vm.c` | `free_page_table_spares_slots_0_2` | `free_page_table` does not free the tables in the shared root slots 0 and 2. |
| `test/vm/test_vm.c` | `free_page_table_setup` | Fails only when the test cannot allocate its tables. |
| `test/vm/test_vm.c` | `uvm_root_layout_shares_kernel_slots` | A user root has its own page but the kernel's slots 0 and 2, and only slots 0-3 and 255 are valid. |
| `test/vm/test_vm.c` | `uvm_trap_frame_kernel_only` | The trap frame is mapped at `TRAP_FRAME_ADDR` as `R\|W` without `U`. |
| `test/vm/test_vm.c` | `uvm_image_private_copy_of_lma` | `.utext`, `.urodata` and `.udata` are mapped `U\|R\|X`, `U\|R` and `U\|R\|W` to a private copy that matches the load image byte for byte. |
| `test/vm/test_vm.c` | `uvm_udata_private_per_process` | Two user processes map `.udata` to different physical copies. |
| `test/vm/test_vm.c` | `uvm_stack_heap_and_guard` | The two stack pages sit below `MAX_VIRT_ADDR` with an unmapped guard page under them, and the heap is at `udata_end`. |

## Process Manager

| File | Test | What it tests |
| :--- | :--- | :--- |
| `test/process/test_process.c` | `create_rejects_bad_args` | `create` rejects a `nullptr` function, a priority of 0 or less, and a negative argument count. |
| `test/process/test_process.c` | `create_sets_up_suspended` | A new process is `PROC_SUSP` with the given priority, page counts and name, page-aligned disjoint stack and heap, and is not in the ready queue. |
| `test/process/test_process.c` | `kill_suspended_frees_pages` | Killing a suspended process empties its slot and frees its stack and heap. |
| `test/process/test_process.c` | `resume_rejects_non_suspended` | `resume` rejects bad pids, the current process and an empty slot. |
| `test/process/test_process.c` | `kill_rejects_bad_targets` | `kill` rejects bad pids, pid 0 and an empty slot. |
| `test/process/test_process.c` | `resume_preempts_passes_10_args` | A higher-priority kernel thread runs at once on `resume` and receives 10 arguments (8 in registers, 2 on the stack). |
| `test/process/test_process.c` | `exit_frees_slot_and_pages` | Returning from a kernel thread (`procend`) empties its slot and frees its stack, heap and kernel stack. |
| `test/process/test_process.c` | `kill_ready_dequeues` | A resumed lower-priority process is `PROC_READY` and queued but has not run, a second `resume` fails, and `kill` removes it before it runs. |
| `test/process/test_process.c` | `kernel_thread_uses_kernel_table` | A kernel thread uses `kernel_page_table` and has no user image. |
| `test/process/test_process.c` | `kill_kernel_thread_keeps_kernel_table` | Killing a kernel thread does not free `kernel_page_table`. |
| `test/process/test_process.c` | `proc_table_exhaustion` | `create` fills every free slot, then returns `ERR`. |
| `test/process/test_process.c` | `create_fail_no_heap_leak` | `create` with 0 stack pages fails without leaking the heap and keeps `sstatus.SIE`. |
| `test/process/test_process.c` | `create_heap_fail_no_side_effects` | `create` with an impossible heap fails without leaking the stack, taking a slot, or changing `sstatus.SIE`. |
| `test/vm/test_vm.c` | `create_user_proc` | `create` with `user_space = true` succeeds. |
| `test/vm/test_vm.c` | `kill_user_proc_frees_tables_and_image` | Killing a user process frees its root, private page tables and image. |
| `test/vm/test_vm.c` | `kill_user_proc_frees_kstack_and_frame` | Killing a user process also frees its kernel stack, trap frame and the trap frame's tables. |

## Interrupt Manager

| File | Test | What it tests |
| :--- | :--- | :--- |
| `test/interrupt/test_interrupt.c` | `sie_save_restore_nesting` | Nested `interrupt_save` / `interrupt_restore` keep `SIE` off until the outer restore turns it back on. |
| `test/interrupt/test_interrupt.c` | `syscall_errors_keep_sie_on` | Every early `ERR` return of the memory, process, scheduler, semaphore and sleep calls leaves `SIE` on when it was on. |
| `test/interrupt/test_interrupt.c` | `syscall_errors_keep_sie_off` | The same calls leave `SIE` off when it was off. |
| `test/interrupt/test_interrupt.c` | `irq_table_wired` | The handler table has no `IRQ_UNKNOWN` handler and points `IRQ_CLOCK` and `IRQ_PG_FAULT` at their handlers. |

## User Space

| File | Test | What it tests |
| :--- | :--- | :--- |
| `test/process/test_uproc.c` | `uproc_args_in_trap_frame_a0_a7` | A user process's first 8 arguments are in the trap frame's `a0..a7`. |
| `test/process/test_uproc.c` | `uproc_stack_args_match_user_sp` | Arguments 9 and 10 are on the user stack and the trap frame's `sp` is `MAX_VIRT_ADDR - 16`. |
| `test/process/test_uproc.c` | `uproc_create` | A user process can be created at the runner's priority. |
| `test/process/test_uproc.c` | `uproc_return_exits_via_stub` | Returning from the user function runs `user_proc_exit` (`a0 = SYS_EXIT`). |
| `test/process/test_uproc.c` | `uproc_sret_to_umode_spie` | The process entered U-mode with `SPP = 0` and `SPIE = 1`. |
| `test/process/test_uproc.c` | `uproc_udata_write_private` | A U-mode write to `.udata` changes the process's copy, not the kernel's load image. |
| `test/process/test_uproc.c` | `uproc_runner_back_on_kernel_table` | After the user process exits, the runner is back on `kernel_page_table`. |
| `test/process/test_uproc.c` | `uproc_sys_exit_frees_everything` | `SYS_EXIT` frees the root, image, trap frame, kernel stack, stack and heap. |
| `test/process/test_uproc.c` | `uproc_kernel_store_faults_and_kills` | A U-mode store to kernel memory page faults and kills the process without changing the memory. |
| `test/syscall/test_syscall.c` | `sys_getpid_returns_caller` | `SYS_GETPID` returns the caller's pid. |
| `test/syscall/test_syscall.c` | `sys_bad_codes_return_err` | `SYS_NCODES` and `UINT64_MAX` return `ERR`; `SYS_GETPAGES` and `SYS_FREEPAGES` return without crashing. |
| `test/syscall/test_syscall.c` | `sys_sem_ops_from_umode` | `SYS_SEMWAIT`, `SYS_SEMRELEASE` and `SYS_SEMFREE` change a kernel semaphore as expected. |
| `test/syscall/test_syscall.c` | `sys_newsem_a0_is_sid` | `SYS_NEWSEM` returns a valid sid in `a0`. |
| `test/syscall/test_syscall.c` | `sys_kill_rejects_wide_pid` | `SYS_KILL` with a 64-bit value whose low 32 bits name a process returns `ERR` and kills nothing. |
| `test/syscall/test_syscall.c` | `sys_sleep_blocks_caller` | `SYS_SLEEP` puts the caller in `PROC_SLEEP`. |
| `test/syscall/test_syscall.c` | `sys_write_user_str_ok` | `SYS_WRITE` of a user string prints it and returns `OK`. |
| `test/syscall/test_syscall.c` | `sys_write_rejects_kernel_va` | `SYS_WRITE` of a kernel address returns `ERR` and prints nothing. |
| `test/syscall/test_syscall.c` | `sys_read_rejects_non_user_va` | `SYS_READ` into the trap frame or kernel memory returns `ERR`. |
| `test/syscall/test_syscall.c` | `sys_read_fills_user_buf` | `SYS_READ` stores injected input in a user buffer, replacing Enter with `\0` and leaving the rest. Skipped without UART loopback. |
| `test/syscall/test_syscall.c` | `sys_getprocstate_reports_state` | `SYS_GETPROCSTATE` returns `PROC_SUSP` and `PROC_EMPTY` for matching slots. |
| `test/syscall/test_syscall.c` | `sys_yield_returns_ok` | `SYS_YIELD` returns `OK`. |
| `test/syscall/test_syscall.c` | `sys_listprocs_returns_ok` | `SYS_LISTPROCS` prints the process table and returns `OK`. |
| `test/syscall/test_syscall.c` | `sys_create_enters_fn` | A process made with `SYS_CREATE` starts at the given function. |
| `test/syscall/test_syscall.c` | `sys_create_keeps_name` | `SYS_CREATE` copies the user-space name into the process table. |
| `test/syscall/test_syscall.c` | `sys_create_args_no_kernel_read` | `SYS_CREATE` with an argument array in kernel memory does not pass its contents to the child. |
| `test/syscall/test_syscall.c` | `sys_memusage_is_used_pages` | `SYS_MEMUSAGE` returns `used_page_count()`, the caller's own pages included. |
| `test/syscall/test_syscall.c` | `sys_memusage_reap_restores` | Once the caller is reaped, `used_page_count()` is back to its value before the caller was created. |
| `test/syscall/test_syscall.c` | `user_uptime_reads_time` | `uptime()` works in U-mode (`scounteren.TM`) and returns a value between two kernel `rdtime` reads. |
| `test/syscall/test_syscall.c` | `sys_create_passes_user_args` | `SYS_CREATE` reads an argument array in user memory through the user's page table. Runs last: a panic is a defect. |

## Shell

No tests yet.

## CPU Scheduler

| File | Test | What it tests |
| :--- | :--- | :--- |
| `test/scheduler/test_scheduler.c` | `sched_rejects_bad_pid` | `scheduler_add` and `scheduler_remove` reject pids outside `0..N_PROCS-1`. |
| `test/scheduler/test_scheduler.c` | `sched_dup_add_absent_remove` | Adding a queued pid again and removing an absent pid return `ERR`. |
| `test/scheduler/test_scheduler.c` | `sched_highest_priority_first` | Processes at priorities 80, 100 and 90 run in the order 100, 90, 80. |
| `test/scheduler/test_scheduler.c` | `sched_round_robin_equal_prio` | Two equal-priority processes that `yield` take turns: A, B, A, B. |

## Semaphore Manager

| File | Test | What it tests |
| :--- | :--- | :--- |
| `test/semaphore/test_semaphore.c` | `sem_create_rejects_bad_args` | `sem_create` rejects a negative count and a `nullptr` id. |
| `test/semaphore/test_semaphore.c` | `sem_ops_reject_bad_or_freed_id` | `sem_wait`, `sem_release`, `sem_free` and `sem_abort` reject -1, `N_SEM` and a freed sid. |
| `test/semaphore/test_semaphore.c` | `sem_counts_without_blocking` | Waits on a count of 2 do not block and bring it to 0; a release brings it to 1. |
| `test/semaphore/test_semaphore.c` | `sem_table_exhaustion` | `sem_create` fills every free slot, then returns `ERR`. |
| `test/semaphore/test_semaphore.c` | `sem_wait_blocks_at_zero` | Waiting on a count of 0 blocks the caller (`PROC_WAIT`, count -1). |
| `test/semaphore/test_semaphore.c` | `sem_release_wakes_waiter` | `sem_release` wakes a blocked waiter, which then finishes. |
| `test/semaphore/test_semaphore.c` | `sem_abort_removes_no_grant` | `sem_abort` removes a waiter without letting it pass and restores the count; aborting it again or aborting a non-waiter fails. |
| `test/semaphore/test_semaphore.c` | `kill_waiting_restores_count` | Killing a waiter restores the count to 0. |
| `test/semaphore/test_semaphore.c` | `sem_free_wakes_waiters` | `sem_free` wakes its waiters, and the freed sid is rejected afterwards. |

## Timed Event Manager

| File | Test | What it tests |
| :--- | :--- | :--- |
| `test/timed/test_timed.c` | `sleep_zero_ok` | `sleep(0)` returns `OK`. |
| `test/timed/test_timed.c` | `sleep_fns_reject_bad_pid` | `sleep_abort` and `unsleep` reject pids outside `0..N_PROCS-1`. |
| `test/timed/test_timed.c` | `sleep_fns_reject_awake` | `sleep_abort` and `unsleep` reject a process that is not sleeping. |
| `test/timed/test_timed.c` | `sleep_blocks_caller` | `sleep` puts the caller in `PROC_SLEEP`. |
| `test/timed/test_timed.c` | `kill_sleeping_leaves_delta` | Killing a sleeper empties its slot and takes it off the delta list. |
| `test/timed/test_timed.c` | `sleep_large_ms_not_truncated` | `sleep(2^31)` still blocks: the delay is not truncated to 32 bits. |
| `test/timed/test_timed.c` | `unsleep_wakes_sleeper` | `unsleep` wakes a sleeper early, which then finishes. |
| `test/timed/test_timed.c` | `sleep_wakes_after_ms` | A 5 ms sleeper has woken and finished after 50 ms. |

## Lobby Queues

| File | Test | What it tests |
| :--- | :--- | :--- |
| `test/common/test_lobby.c` | `lobby_rejects_bad_args` | The lobby calls reject `nullptr` heads and outputs, bad pids, and empty or missing entries. |
| `test/common/test_lobby.c` | `lobby_fifo_equal_delta` | Entries with equal delta come out in insertion order. |
| `test/common/test_lobby.c` | `lobby_delta_relative` | Deltas are stored relative to the entry before; removing an entry passes its delta to the next. |
| `test/common/test_lobby.c` | `lobby_rejects_duplicate` | Enqueuing a pid that is already queued returns `ERR`. |

## Kernel Library

| File | Test | What it tests |
| :--- | :--- | :--- |
| `test/klib/test_klib.c` | `kmemset_rejects_nullptr` | `kmemset(nullptr, ...)` returns `ERR`. |
| `test/klib/test_klib.c` | `kmemset_len_zero_writes_nothing` | `kmemset` with length 0 changes nothing. |
| `test/klib/test_klib.c` | `kmemset_fills_exact_range` | `kmemset` fills exactly the given bytes of a page. |
| `test/klib/test_klib.c` | `kmemcpy_rejects_nullptr` | `kmemcpy` with a `nullptr` source or destination returns `ERR`. |
| `test/klib/test_klib.c` | `kmemcpy_copies_exact_range` | `kmemcpy` copies exactly the given bytes. |

## Console Driver

The format and `kread` tests put the UART in loopback mode and compare
what it sends back; they are skipped when loopback does not work.

| File | Test | What it tests |
| :--- | :--- | :--- |
| `test/console/test_kprint.c` | `kprint_null_and_empty` | `kprint` and `kputs` reject `nullptr`; `kprint("")` returns `OK`. |
| `test/console/test_kprint.c` | `kread_null_err` | `kread(nullptr, ...)` returns `ERR`. |
| `test/console/test_kprint.c` | `uart_sendchar_blocks_when_full` | A priority-100 printer blocks (`PROC_WAIT`) after filling the 512-byte write buffer. |
| `test/console/test_kprint.c` | `uart_sendchar_resumes_after_drain` | The printer finishes its 513th byte once `uart_writer` drains the buffer. |
| `test/console/test_kprint.c` | `kputs_appends_newline` | `kputs` adds `\n`. |
| `test/console/test_kprint.c` | `kprintf_d_int_min` | `%d` prints `INT32_MIN`. |
| `test/console/test_kprint.c` | `kprintf_d_i_signs_and_zero` | `%d` prints a negative number and `%i` prints 0. |
| `test/console/test_kprint.c` | `kprintf_u_max` | `%u` prints `UINT32_MAX`. |
| `test/console/test_kprint.c` | `kprintf_x` | `%x` prints lowercase hex. |
| `test/console/test_kprint.c` | `kprintf_c_s` | `%c` and `%s` print a character and a string. |
| `test/console/test_kprint.c` | `kprintf_p_32bit` | `%p` prints a 32-bit address with `0x`. |
| `test/console/test_kprint.c` | `kprintf_p_64bit` | `%p` prints a 56-bit address in full. |
| `test/console/test_kprint.c` | `kread_enter_cr_lf` | `\r` and `\n` both end a line, become `\0` and are echoed as `\n`; nothing past them is read. |
| `test/console/test_kprint.c` | `kread_len_bounds` | `kread` with length 0 stores nothing, and with length 2 stores 2 characters and leaves the next one unread. |
| `test/console/test_kprint.c` | `kread_backspace_edits_buf` | DEL and `^H` delete the last stored character, and do nothing on an empty line. |
| `test/console/test_kprint.c` | `kread_backspace_echo` | Each delete echoes `\b \b`. |
