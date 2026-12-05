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
        MEM["Memory Manager"]
        VM["Virtual Memory Manager"]
        INT["Interrupt Manager"]
        LOBBY["Lobby Queues"]
        KLIB["Kernel Library"]
        CONSOLE["Console Driver"]
        subgraph CRIT ["Critical-section users"]
            PROC["Process Manager"]
            SCHED["CPU Scheduler"]
            subgraph BLOCK ["Blocking primitives"]
                SEM["Semaphore Manager"]
                TIMED["Timed Event Manager"]
            end
        end
    end

    subgraph KProcs ["Kernel Processes (S-mode)"]
        KENTRY["__kentry (boot, null process)"]
        KMAIN["kmain"]
        HUNTER["hunter (zombie reaper)"]
        UART_PROCS["uart_reader, uart_writer"]
    end

    subgraph User ["User Space (U-mode)"]
        subgraph TASKS ["User Processes"]
            INIT["init"]
            SHELL["rio_shell"]
        end
        ULIB["User Library (riostd: syscall stub)"]
        TRAP["Trap path (usertrap, userret)"]
    end

    %% Safety net: each layer restarts the one below it if it dies
    KENTRY ==>|"keeps alive"| KMAIN
    KMAIN ==>|"keeps alive"| HUNTER & UART_PROCS & INIT
    INIT ==>|"keeps alive"| SHELL
    KENTRY & KMAIN -->|"create, resume"| PROC
    KENTRY -->|"uart_init"| CONSOLE

    %% Preemption & scheduling
    HW_TIMER -.->|"timer interrupt"| INT
    INT -->|"yield, SYS_YIELD"| SCHED
    SCHED -->|"cswtch (satp)"| HW_MMU
    SCHED -.->|"context switch"| TASKS
    CRIT -->|"interrupt_save/restore"| INT

    %% Processes & memory
    PROC -->|"user_vm_init"| VM
    PROC -->|"scheduler_add, yield"| SCHED
    PROC & VM & HUNTER -->|"kalloc/kfree"| MEM
    VM -->|"kmemcpy, kmemset"| KLIB
    VM -.->|"page tables"| HW_MMU

    %% Teardown
    PROC -->|"sem_abort, kill: sem_release(hunter_sem)"| SEM
    PROC -->|"sleep_abort"| TIMED
    SEM -->|"wakes"| HUNTER
    HUNTER -->|"unmap_pages, free_page_table"| VM

    %% Blocking (shared by SEM and TIMED)
    BLOCK -->|"lobby_*"| LOBBY
    BLOCK -->|"resume"| PROC
    BLOCK -->|"yield"| SCHED
    INT -->|"delta_tick, SYS_SLEEP"| TIMED

    %% User traps & syscalls
    TASKS -->|"exit, create, procstate, read, write, ..."| ULIB
    ULIB -.->|"ecall (a0 = syscall no.)"| TRAP
    TASKS -.->|"page fault, timer"| TRAP
    TRAP <-->|"handler_user_trap / prepare_return"| INT
    INT -->|"SYS_EXIT/CREATE/RESUME/KILL/GETPID/GETPROCSTATE"| PROC
    INT -->|"SYS_*SEM*"| SEM
    INT -->|"user pointers: pte_walk"| VM
    INT -->|"SYS_SHUTDOWN"| HW_FINISHER

    %% Console I/O
    INT -->|"kprintf, SYS_WRITE/READ/LISTPROCS"| CONSOLE
    CONSOLE & UART_PROCS -->|"sem_wait, sem_release"| SEM
    UART_PROCS -->|"ring buffers"| CONSOLE
    UART_PROCS -->|"poll LSR, read RBR, write THR"| HW_UART
    CONSOLE -.->|"kputc, kgetc before uart_ready"| HW_UART
```

## Credits

The bird in the `rfetch` shell command and the README icon is by Linda
Ball, from <https://www.asciiart.eu/animals/birds-land>.
