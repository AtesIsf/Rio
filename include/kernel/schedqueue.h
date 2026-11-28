#ifndef SCHED_QUEUE_H
#define SCHED_QUEUE_H

#include <kernel/ktypes.h>
#include <kernel/process.h>

// Ready process queue
struct SchedQueueEntry {
    int32 priority;
    pid next;
    pid prev;
};

#ifndef N_PROCS
#define N_PROCS (64)
#endif

extern struct SchedQueueEntry g_sched_queue[N_PROCS + 2];

static constexpr pid SCHED_QUEUE_HEAD = N_PROCS + 1;
static constexpr pid SCHED_QUEUE_TAIL = N_PROCS;
static constexpr pid SCHED_QUEUE_NULL = -1;

// function prototypes

void sched_queue_init();

[[nodiscard]]
bool sched_queue_includes(pid id);

[[nodiscard]]
status_code sched_queue_dequeue(pid *id);

status_code sched_queue_enqueue(pid id, int32 priority);

status_code sched_queue_remove(pid id);

// macros

#define sched_queue_empty() ( \
    g_sched_queue[SCHED_QUEUE_HEAD].next == SCHED_QUEUE_TAIL && \
    g_sched_queue[SCHED_QUEUE_TAIL].prev == SCHED_QUEUE_HEAD )

#endif
