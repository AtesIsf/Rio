#ifndef SEMAPHORE_H
#define SEMAPHORE_H

#include <kernel/lobby.h>
#include <kernel/ktypes.h>
#include <kernel/process.h>

/* constants */

#ifndef N_SEM
#define N_SEM (64)
#endif

/* struct and definitions */

static constexpr pid SEMQUEUE_NULL = -1;

enum sem_state : uint8 {
    SEM_FREE,
    SEM_USED,
};

struct SemEntry {
    struct LobbyEntry head;
    int32 count;
    enum sem_state state;
};

extern struct SemEntry g_semaphores[N_SEM];

/* prototypes */

void semaphore_init();

syscall sem_wait(sid id);

syscall sem_release(sid id);

[[nodiscard]]
syscall sem_create(int32 count, sid *id);

syscall sem_free(sid id);

syscall sem_abort(sid id, pid proc_id);

#define validsem(x) (x < N_SEM && x >= 0)

#endif
