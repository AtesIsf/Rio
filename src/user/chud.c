#include <user/riostd.h>

/**
 * Does as its told and dies. Serves testing purposes.
 */

process chud() {
    printf("\n[CHUD] 10s sleep, demand paging, and another 10s sleep...\n>>> ");

    sleep(10'000);

    byte *new_start = get_mem(2000); // should give one page
    *(uint64 *) (new_start + 128) = (uint64) 0xdeadbeef;
    printf("\n[CHUD] New start: 0x%p, wrote some data to 0x%p...\n>>> ",
            new_start, new_start + 128);

    sleep(10'000);

    printf("\n[CHUD] Exiting...\n>>> ");

    return OK;
}
