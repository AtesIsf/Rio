#ifndef KREAD_H
#define KREAD_H

#include <kernel/ktypes.h>

byte kgetc();

status_code kread(byte *buf, uint64 len);

#endif
