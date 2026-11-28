#ifndef CLOCK_H
#define CLOCK_H

#include <kernel/ktypes.h>

// QEMU clock is 10 MHz, so a 20ms quantum is 200000 ticks
static constexpr uint64 TICK_MS = 10000;
static constexpr int32 QUANTUM = 20; // in ms

void clock_init();

#endif
