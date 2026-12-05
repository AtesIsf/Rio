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
    subgraph U ["User Space (U-mode)"]
        UPROCS["User processes"]
    end

    subgraph K ["Kernel (S-mode)"]
        INT["Trap / Interrupt"]
        VM["Virtual Memory"]
        LOBBY["Lobby Queues"]
        subgraph CRIT ["Critical section"]
            PROC["Process"]
            SCHED["Scheduler"]
            SEM["Semaphore"]
            TIMED["Timed Events"]
            MEM["Memory"]
            HUNTER["hunter"]
            UART["UART driver"]
        end
    end

    subgraph HW ["Hardware"]
        HW_TIMER["Timer"]
        HW_UART["UART"]
        HW_MMU["Sv39 MMU"]
        HW_FIN["QEMU Finisher"]
    end

    UPROCS -.->|"riostd syscalls (ecall)"| INT
    INT -->|"syscalls, preempt"| CRIT
    CRIT -->|"interrupt_save/restore"| INT
    PROC & HUNTER -->|"map/unmap"| VM
    VM & PROC & HUNTER -->|"kalloc/kfree"| MEM
    SEM & TIMED -->|"wait queues"| LOBBY
    SEM -->|"wakes"| HUNTER
    INT -->|"shutdown"| HW_FIN
    VM & SCHED -.-> HW_MMU
    UART --> HW_UART
    HW_TIMER -.->|"timer irq"| INT
```

### Process Safety Net

Every long-running process is restarted by its parent if it dies,
all the way up to the null process (dashed: U-mode):

```mermaid
flowchart TD
    KENTRY["__kentry (null process)"]
    KMAIN["kmain"]
    HUNTER["hunter"]
    UART["uart_reader, uart_writer"]
    INIT["init"]
    SHELL["rio_shell"]

    KENTRY ==>|"restarts"| KMAIN
    KMAIN ==>|"restarts"| HUNTER & UART & INIT
    INIT ==>|"restarts"| SHELL

    classDef user stroke-dasharray: 5 5
    class INIT,SHELL user
```

## Credits

The bird in the `fetch` shell command and the README icon is by Linda
Ball, from <https://www.asciiart.eu/animals/birds-land>.
