#include <user/riostd.h>
#include <user/shell.h>

static status_code (*cmds[])(const byte *) = {
    nullptr,
    cmd_help,
    cmd_exit,
    cmd_proclist,
    cmd_getpid,
    cmd_sleep,
    cmd_clear,
    cmd_echo,
    cmd_shutdown,
    cmd_isfetch,
};

process rio_shell() {
    write("\n");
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
    if (strncmp((const char *) buf, "exit", 4) == 0) return 2;
    if (strncmp((const char *) buf, "proclist", 8) == 0) return 3;
    if (strncmp((const char *) buf, "getpid", 6) == 0) return 4;
    if (strncmp((const char *) buf, "sleep", 5) == 0) return 5;
    if (strncmp((const char *) buf, "clear", 5) == 0) return 6;
    if (strncmp((const char *) buf, "echo", 4) == 0) return 7;
    if (strncmp((const char *) buf, "shutdown", 8) == 0) return 8;
    if (strncmp((const char *) buf, "isfetch", 7) == 0) return 9;
    
    return 0;
}

/**
 * Prints the help command
 */

status_code cmd_help(const byte *) {
    write("\nRIO Shell Commands:\n");
    write("\t?:             Prints this text\n");
    write("\texit:          Exits the shell\n");
    write("\tshutdown:      Shuts RIO down\n");
    write("\tproclist:      Lists active processes\n");
    write("\tgetpid:        Prints the curr process id\n");
    write("\tsleep <ms>:    Sleeps for <ms> milliseconds\n");
    write("\tclear:         Clears the screen\n");
    write("\techo <msg?:    Echoes the given text <msg>\n");
    write("\tisfetch:       Prints a fetch for RIO\n");
    write("\n");
    return OK;
}

/**
 * Exits the shell.
 */

status_code cmd_exit(const byte *) {
    write("Exiting shell...\n");
    exit();
    return OK;
}

/**
 * Lists all processes
 */

status_code cmd_proclist(const byte *) {
    proclist();
    return OK;
}

/**
 * Prints the current process id
 */

status_code cmd_getpid(const byte *) {
    write("getpid: unimplemented\n");
    return OK;
}

/**
 * Sleeps the shell for the given amount in ms
 */

status_code cmd_sleep(const byte *buf) {
    const char *str = (const char *) &buf[6];
    int32 ms = atoi(str);
    if (ms < 0) {
        return ERR;
    }
    sleep((uint64) ms);
    return OK;
}

/**
 * Clears the screen
 */

status_code cmd_clear(const byte *) {
    write("\033[2J");
    return OK;
}

/**
 * Echoes the line you give
 */

status_code cmd_echo(const byte *buf) {
    const char *str = (const char *) &buf[5];
    write(str);
    write("\n");
    return OK;
}

/**
 * Shuts the system down
 */

status_code cmd_shutdown(const byte *) {
    shutdown(OK);
    return OK;
}

/**
 * I had to do this
 */

status_code cmd_isfetch(const byte *) {
    return OK;
}

