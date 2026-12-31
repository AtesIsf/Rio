#include <user/riostd.h>

/**
 * Does as its told and dies. Serves testing purposes.
 */

process chud() {
    uint64 *heap = (uint64 *) get_mem(4096 * 10);
    heap[1763] = 0xdeadbeef;

    status_code result = migrate((byte *) &heap[1763], 1);

    if (result == OK) {
        printf("\n\n[CHUD] migration successful\n>>> ");
    } else {
        printf("\n\n[CHUD] migration failed\n>>> ");
    }

    return result;
}
