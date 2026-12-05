# <img src="docs/rio-icon.svg" alt="RIO bird icon" height="64"> RIO

An operating system for the RISC-V architecture, written in C23.

Using the following textbooks as guides: 

* "Operating System Design: The Xinu Approach" by Douglas Comer, my
professor for CS354: Operating Systems at Purdue University.

* "xv6: a simple, Unix-like teaching operating system" by Russ Cox, Frans
Kaashoek, and Robert Morris.

## Table of Contents

- [Installation](#installation)
- [Makefile Guide](#makefile-guide)
- [System Architecture](#system-architecture)
- [Credits](#credits)

## Installation

RIO builds and runs inside a minimal container based on
`debian:stable-slim` with the 64-bit RISC-V cross-compilation toolchain
and QEMU. The `Makefile` auto-detects Podman or Docker.

To build the container image:
```bash
make image
```

## Makefile Guide

Every target runs inside the container:

- **Build kernel binary** (`rio.elf`):
  ```bash
  make build
  ```

- **Run in QEMU**:
  Runs `rio.elf` on the RISC-V virt machine with direct serial console
  output. Press `Ctrl+A` followed by `X` to exit.
  ```bash
  make run
  ```

- **Run test suite** (`rio-test.elf`):
  Builds and runs the bare-metal test suite headlessly in QEMU,
  self-terminating via the SiFive test finisher device upon completion.
  See [Tests.md](docs/Tests.md) for what each test checks.
  ```bash
  make test
  make test-build     # Compile test binary without running
  ```

- **Clean build artifacts**:
  Deletes `rio.elf`, `rio-test.elf` and object files in `bin/`.
  ```bash
  make clean
  ```

## System Architecture

The following flowchart illustrates how RIO's core OS abstractions
interact with each other (see [Subsystems.md](docs/Subsystems.md) for detailed
public API endpoints and subsystem documentation):

```mermaid
flowchart TD
    subgraph Hardware ["Hardware Layer"]
        HW_TIMER["RISC-V Timer (stimecmp)"]
        HW_UART["16550 UART Serial"]
        HW_MMU["Sv39 MMU (satp)"]
        HW_FINISHER["QEMU Finisher"]
    end

    subgraph Core ["Kernel Abstractions"]
        direction TB
        MEM["Memory Manager"]
        VM["Virtual Memory Manager"]
        PROC["Process Manager"]
        INT["Interrupt Manager"]
        SCHED["CPU Scheduler"]
        SEM["Semaphore Manager"]
        TIMED["Timed Event Manager"]
        LOBBY["Lobby Queues"]
        KLIB["Kernel Library"]
        CONSOLE["Console Driver"]
    end

    subgraph KProcs ["Kernel Processes (S-mode)"]
        KENTRY["__kentry (boot, null process)"]
        KMAIN["kmain"]
        HUNTER["hunter (zombie reaper)"]
        UART_PROCS["uart_reader, uart_writer"]
    end

    subgraph User ["User Space (U-mode)"]
        INIT["init"]
        SHELL["rio_shell"]
        TASKS["User Processes"]
        ULIB["User Library (riostd: syscall stub)"]
        TRAP["Trap path (usertrap, userret)"]
    end

    %% Boot
    KENTRY -->|"*_init, create, resume (kmain, restarts)"| PROC
    KENTRY -->|"uart_init"| CONSOLE
    KMAIN -->|"create, resume (hunter, uart_*, init, restarts)"| PROC
    INIT -->|"create, resume, procstate (restarts)"| SHELL
    INIT -.->|"is a"| TASKS
    SHELL -.->|"is a"| TASKS

    %% Preemption & Scheduling
    HW_TIMER -.->|"Timer interrupt"| INT
    INT -->|"yield"| SCHED
    SCHED -->|"cswtch (satp)"| HW_MMU
    SCHED -.->|"Context switch"| TASKS

    %% Concurrency & Critical Sections
    SCHED -->|"interrupt_save, interrupt_restore"| INT
    PROC -->|"interrupt_save, interrupt_restore"| INT
    SEM -->|"interrupt_save, interrupt_restore"| INT
    TIMED -->|"interrupt_save, interrupt_restore"| INT

    %% Process & Memory Interactions
    PROC -->|"kalloc"| MEM
    PROC -->|"user_vm_init"| VM
    PROC -->|"scheduler_add, yield"| SCHED
    VM -->|"kalloc, kfree"| MEM
    VM -->|"kmemcpy, kmemset"| KLIB
    VM -.->|"page tables"| HW_MMU

    %% Process teardown
    PROC -->|"kill: sem_release(hunter_sem)"| SEM
    SEM -->|"wakes"| HUNTER
    HUNTER -->|"kfree"| MEM
    HUNTER -->|"unmap_pages, free_page_table"| VM

    %% Synchronization (Semaphores)
    SEM -->|"lobby_*"| LOBBY
    SEM -->|"resume"| PROC
    SEM -->|"yield"| SCHED
    PROC -->|"sem_abort"| SEM

    %% Timed Events & Sleep
    INT -->|"Clock interrupt (delta_tick)"| TIMED
    TIMED -->|"lobby_*"| LOBBY
    TIMED -->|"resume"| PROC
    TIMED -->|"yield"| SCHED
    PROC -->|"sleep_abort"| TIMED

    %% User traps & syscalls
    TASKS -->|"exit, create, read, write, ..."| ULIB
    ULIB -.->|"ecall (a0 = syscall number)"| TRAP
    TASKS -.->|"page fault, timer"| TRAP
    TRAP -->|"handler_user_trap"| INT
    INT -->|"SYS_EXIT/CREATE/RESUME/KILL/GETPID/GETPROCSTATE"| PROC
    INT -->|"SYS_YIELD"| SCHED
    INT -->|"SYS_SHUTDOWN"| HW_FINISHER
    INT -->|"SYS_NEWSEM/SEMWAIT/SEMRELEASE/SEMFREE"| SEM
    INT -->|"SYS_SLEEP"| TIMED
    INT -->|"user pointers: pte_walk"| VM
    INT -->|"prepare_return"| TRAP

    %% Console I/O (buffered producer/consumer)
    INT -->|"kprintf, SYS_LISTPROCS, SYS_WRITE: kprint, SYS_READ: kread"| CONSOLE
    CONSOLE -->|"uart_sendchar, uart_readchar: sem_wait, sem_release"| SEM
    UART_PROCS -->|"ring buffers"| CONSOLE
    UART_PROCS -->|"sem_wait, sem_release"| SEM
    UART_PROCS -->|"poll LSR, read RBR, write THR"| HW_UART
    CONSOLE -.->|"kputc, kgetc before uart_ready"| HW_UART
```

## Credits

The bird in the `rfetch` shell command and the README icon is by Linda
Ball, from <https://www.asciiart.eu/animals/birds-land>.
