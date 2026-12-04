#include <user/riostd.h>
#include <user/shell.h>

process rio_shell() {
    write(RIO_GREETING);

    bool shell_exit = false;
    byte buf[256];
    buf[255] = '\0';

    while (!shell_exit) {
        write(SHELL_LINE);
        read(buf, 255);
        write((const char *) buf);
    }

    return OK;
}

