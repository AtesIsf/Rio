#include <user/riostd.h>

/**
 * Does as its told and dies. Serves testing purposes.
 */

process chud() {
    printf("\n10s sleep, demand paging a page, and another 10s sleep...\n");

    sleep(10'000);

    byte *new_start = get_mem(2000); // should give one page
    *(uint64 *) (new_start + 128) = (uint64) 0xdeadbeef;
    printf("\nNew start: 0x%p, wrote some data to 0x%p\n",
            new_start, new_start + 128);

    sleep(10'000);

    return OK;
}
