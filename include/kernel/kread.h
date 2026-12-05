#ifndef KREAD_H
#define KREAD_H

#include <kernel/ktypes.h>

char kgetc();

status_code kread(byte *buf, uint64 len);

#endif
