#ifndef LOBBY_H
#define LOBBY_H

/**
 * The Lobby is a singly linked list of processes that are in some sort
 * of waiting state, whether that be for a semaphore or sleeping.
 *
 * Both the semaphore and deltalist subsystem can use this data structure
 * for their back end since a process cannot be both sleeping and waiting.
 */

#include <kernel/ktypes.h>

// the index will be the pid
struct LobbyEntry {
    pid next;
    uint64 delta; // irrelevant for semaphores, so can modify this freely
};

static constexpr pid LOBBY_NULL = -1;

void lobby_init();

[[nodiscard]]
status_code lobby_dequeue(struct LobbyEntry *head, pid *id);

status_code lobby_enqueue(struct LobbyEntry *head, pid id, uint64 delta);

[[nodiscard]]
status_code lobby_peek(struct LobbyEntry *head, pid *id, uint64 *delta);

status_code lobby_remove(struct LobbyEntry *head, pid id);

status_code decrement_delta(struct LobbyEntry *head, pid id);

#endif
