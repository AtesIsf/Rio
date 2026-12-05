#ifndef SHELL_H
#define SHELL_H

#include <user/riostd.h>

process rio_shell();

uint32 decode_cmd(const byte *buf);

status_code cmd_help(const byte *);

#endif
