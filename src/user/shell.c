#include <user/riostd.h>
#include <user/shell.h>

process rio_shell() {
    write(RIO_GREETING);

    bool shell_exit = false;

    while (!shell_exit) {
        write(SHELL_LINE);
        // need to write input driver first
        exit();
    }

    return OK;
}

