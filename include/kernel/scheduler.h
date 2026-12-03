#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <kernel/hardwaredef.h>
#include <kernel/ktypes.h>
#include <kernel/process.h>

extern pid curr_pid;
extern bool defer_yield;

// implemented in cswtch.s
extern void cswtch(struct Context *prev, struct Context *next, uint64 satp);

syscall yield();

syscall scheduler_add(pid id);

syscall scheduler_remove(pid id);

#endif
