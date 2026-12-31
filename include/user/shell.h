#ifndef SHELL_H
#define SHELL_H

#include <user/riostd.h>

process rio_shell();

uint32 decode_cmd(const byte *buf);

status_code cmd_help(const byte *);

status_code cmd_exit(const byte *);

status_code cmd_proclist(const byte *);

status_code cmd_getpid(const byte *);

status_code cmd_sleep(const byte *);

status_code cmd_clear(const byte *);

status_code cmd_echo(const byte *);

status_code cmd_shutdown(const byte *);

status_code cmd_fetch(const byte *);

status_code cmd_kill(const byte *);

status_code cmd_spawn(const byte *);

status_code cmd_chud(const byte *);

status_code cmd_swarm(const byte *);

#endif
