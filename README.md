# RIO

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

The following flowchart illustrates how RIO's core OS abstractions interact with each other (see [Subsystems.md](Subsystems.md) for detailed public API endpoints and subsystem documentation):

```mermaid
flowchart TD
    subgraph Hardware ["Hardware Layer"]
        HW_TIMER["RISC-V Timer (stimecmp)"]
        HW_UART["16550 UART Serial"]
    end

    subgraph Core ["Kernel Abstractions"]
        direction TB
        MEM["Memory Manager"]
        PROC["Process Manager"]
        INT["Interrupt Manager"]
        SCHED["CPU Scheduler"]
        SEM["Semaphore Manager"]
        TIMED["Timed Event Manager"]
        CONSOLE["Console Driver"]
    end

    subgraph Exec ["Execution"]
        TASKS["Active Processes (init, Tasks)"]
    end

    %% Preemption & Scheduling
    HW_TIMER -.->|"Timer interrupt"| INT
    INT -->|"yield"| SCHED
    SCHED -.->|"Context switch"| TASKS

    %% Concurrency & Critical Sections
    SCHED -->|"interrupt_save, interrupt_restore"| INT
    PROC -->|"interrupt_save, interrupt_restore"| INT
    SEM -->|"interrupt_save, interrupt_restore"| INT
    TIMED -->|"interrupt_save, interrupt_restore"| INT

    %% Process & Memory Interactions
    PROC -->|"kalloc, kfree"| MEM
    PROC -->|"scheduler_add, yield"| SCHED

    %% Synchronization (Semaphores)
    TASKS -->|"sem_wait, sem_release"| SEM
    SEM -->|"resume"| PROC
    SEM -->|"yield"| SCHED
    PROC -->|"sem_abort"| SEM

    %% Timed Events & Sleep
    TASKS -->|"sleep, unsleep"| TIMED
    INT -->|"Clock interrupt (delta_tick)"| TIMED
    TIMED -->|"resume"| PROC
    TIMED -->|"yield"| SCHED
    PROC -->|"sleep_abort"| TIMED

    %% Task Execution & I/O
    TASKS -->|"create, resume, kill"| PROC
    TASKS -->|"kprintf, kputs, kprint"| CONSOLE
    CONSOLE -->|"kputc"| HW_UART
```
