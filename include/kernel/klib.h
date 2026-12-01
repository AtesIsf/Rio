#ifndef KLIB_H
#define KLIB_H

#include <kernel/ktypes.h>

status_code kmemcpy(byte *dest, byte *src, uint64 len);
status_code kmemset(byte *dest, byte val, uint64 len);

#endif
