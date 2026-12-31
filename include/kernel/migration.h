#ifndef MIGRATION_H
#define MIGRATION_H

#include <kernel/ktypes.h>

status_code migrate_pages(byte *va, uint32 n_pages);

#endif
