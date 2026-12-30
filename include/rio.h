#ifndef RIO_H
#define RIO_H

/* RIO Header Files */

// IWYU pragma: begin_exports
// kernel headers
#include <kernel/clock.h>
#include <kernel/delta.h>
#include <kernel/hardwaredef.h>
#include <kernel/interrupt.h>
#include <kernel/klib.h>
#include <kernel/kprint.h>
#include <kernel/kprocs.h>
#include <kernel/ktypes.h>
#include <kernel/lobby.h>
#include <kernel/memory.h>
#include <kernel/migration.h>
#include <kernel/panic.h>
#include <kernel/process.h>
#include <kernel/kread.h>
#include <kernel/schedqueue.h>
#include <kernel/scheduler.h>
#include <kernel/semaphore.h>
#include <kernel/sleep.h>
#include <kernel/uartdriver.h>
#include <kernel/vm.h>

// user headers: only what the kernel needs to start the first process
#include <user/init.h>
// IWYU pragma: end_exports

/* Other Prototypes */

// the cswtch() wrapper used by create
extern void first_run_wrapper();
extern void first_user_run();
extern void user_proc_exit();

#endif
