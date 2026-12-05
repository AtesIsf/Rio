#include <user/riostd.h>
#include <user/shell.h>

static status_code (*cmds[])(const byte *) = {
    nullptr,
    cmd_help,
};

process rio_shell() {
    write("~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\n");
    write("         Welcome to RIO         \n");
    write("~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\n");
    write(" ++ type \"?\" for help         \n");
    write("~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\n");

    bool shell_exit = false;
    byte buf[256];
    buf[255] = '\0';

    while (!shell_exit) {
        write(">>> ");
        read(buf, 255);
        
        status_code (*cmd)(const byte *) = cmds[decode_cmd(buf)];
        if (cmd != nullptr) {
            cmd(buf);
        }
        memset(buf, 0, 256);
    }

    return OK;
}

/* shell commands */

/**
 * Decodes the given command and returns an index to the necessary function
 * pointer for the command. Returns index 0 if not found.
 */

uint32 decode_cmd(const byte *buf) {
    if (buf == nullptr) {
        return 0;
    }

    if (strncmp((const char *) buf, "?", 1) == 0) return 1;
    
    return 0;
}

/**
 * Prints the help command
 */

status_code cmd_help(const byte *) {
    write("\nRIO Shell Commands:\n");
    write("\thelp: Prints this text\n");
    write("\n");
    return OK;
}

