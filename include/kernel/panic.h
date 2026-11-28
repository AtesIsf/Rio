#ifndef PANIC_H
#define PANIC_H

#include <kernel/process.h>

[[noreturn]]
void panic(const char *);

#endif
