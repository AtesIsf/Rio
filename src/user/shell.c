#include <user/riostd.h>
#include <user/shell.h>
#include <user/chud.h>
#include <user/swarm.h>

// bold bright theme cyan (ANSI 96), and back to the default color
static constexpr char CYAN[] = "\033[0;1;96m";
static constexpr char RESET[] = "\033[0m";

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
    cmd_fetch,
    cmd_kill,
    cmd_spawn,
    cmd_chud,
    cmd_swarm,
};

process rio_shell() {
    printf("\n");
    printf("%s", CYAN);
    printf("~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\n");
    printf("         Welcome to RIO         \n");
    printf("~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\n");
    printf("%s", RESET);
    printf(" ++ type \"?\" for help         \n\n");

    bool shell_exit = false;
    byte buf[256];
    buf[255] = '\0';

    while (!shell_exit) {
        printf(">>> ");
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

    // I gotta implement better parsing at some point
    if (strncmp((const char *) buf, "?", 1) == 0) return 1;
    if (strncmp((const char *) buf, "exit", 4) == 0) return 2;
    if (strncmp((const char *) buf, "proclist", 8) == 0) return 3;
    if (strncmp((const char *) buf, "getpid", 6) == 0) return 4;
    if (strncmp((const char *) buf, "sleep", 5) == 0) return 5;
    if (strncmp((const char *) buf, "clear", 5) == 0) return 6;
    if (strncmp((const char *) buf, "echo", 4) == 0) return 7;
    if (strncmp((const char *) buf, "shutdown", 8) == 0) return 8;
    if (strncmp((const char *) buf, "fetch", 5) == 0) return 9;
    if (strncmp((const char *) buf, "kill", 4) == 0) return 10;
    if (strncmp((const char *) buf, "spawn", 5) == 0) return 11;
    if (strncmp((const char *) buf, "chud", 4) == 0) return 12;
    if (strncmp((const char *) buf, "swarm", 5) == 0) return 13;
    
    return 0;
}

/**
 * Prints the help command
 */

status_code cmd_help(const byte *) {
    printf("\nRIO Shell Commands:\n");
    printf("\t?:            Prints this text\n");
    printf("\texit:         Exits the shell\n");
    printf("\tshutdown:     Shuts RIO down\n");
    printf("\tproclist:     Lists active processes\n");
    printf("\tgetpid:       Prints the curr process id\n");
    printf("\tkill <pid>:   Kills the given <pid>\n");
    printf("\tspawn <n>:    Spawn a useless process with priority <n>\n");
    printf("\tchud:         Run the chud process\n");
    printf("\tswarm:        Run the swarm (memory stress test) process\n");
    printf("\tsleep <ms>:   Sleeps for <ms> milliseconds\n");
    printf("\tclear:        Clears the screen\n");
    printf("\techo <msg>:   Echoes the given text <msg>\n");
    printf("\tfetch:        Prints a fetch for RIO\n");
    printf("\n");
    return OK;
}

/**
 * Exits the shell.
 */

status_code cmd_exit(const byte *) {
    printf("Exiting shell...\n");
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
    printf("%d\n", get_pid());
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
    printf("\033[2J\033[H");
    return OK;
}

/**
 * Echoes the line you give
 */

status_code cmd_echo(const byte *buf) {
    const char *str = (const char *) &buf[5];
    printf("%s\n", str);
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
 * I had to do this. Layout and colors follow ~/Scripts/isfetch.
 */

status_code cmd_fetch(const byte *) {
    // bird by Linda Ball, https://www.asciiart.eu/animals/birds-land
    const char *const art[] = {
        "                  ",
        "      \\\\          ",
        "      (o>         ",
        "      //\\         ",
        "   ___V_/_____    ",
        "      ||          ",
        "      ||          ",
    };

    // RAM_END - KERNEL_BASE is RAM_SIZE -> all defined in kernel space
    const uint64 ram_kib = 128 * 1024;

    // TICK_MS * 1000 -> defined in kernel space
    const uint64 ticks_per_sec = 10000 * 1000;

    uint64 used_kib = mem_usage();

    // no floats: percentage in tenths
    uint32 pct = used_kib * 1000 / ram_kib;

    uint32 secs = uptime() / ticks_per_sec;

    printf("\n");
    printf("%s%sshell@rio%s\n", CYAN, art[0], RESET);
    printf("%s%sOS:        %sRIO\n", CYAN, art[1], RESET);
    printf("%s%sKERNEL:    %srio-riscv64-sv39\n", CYAN, art[2], RESET);
    printf("%s%sUPTIME:    %s%uh %um %us\n", CYAN, art[3], RESET,
                           secs / 3600, secs / 60 % 60, secs % 60);
    printf("%s%sPACKAGES:  %s%u (shell builtins)\n", CYAN, art[4],
                   RESET, (uint32) (sizeof(cmds) / sizeof(cmds[0]) - 1));
    printf("%s%sMEMORY:    %s%u KiB / %u KiB (%u.%u%c)\n",
               CYAN, art[5], RESET, (uint32) used_kib, (uint32) ram_kib,
           pct / 10, pct % 10, '%');
    printf("%s%sDISK:      %s0 KiB / 0 KiB (0%c)\n",
                           CYAN, art[6], RESET, '%');
    printf("\n");
    return OK;
}

/**
 * Kills procs -- also displays the rio security net's strength.
 */

status_code cmd_kill(const byte *buf) {
    const char *str = (const char *) &buf[5];
    pid id = atoi(str);
    return kill(id);
}

// useless process for cmd_spawn
[[noreturn]]
static process foo() {
    while (true) {
        sleep(10'000);
    }
}

/**
 * Spawns a useless proc with the given priority.
 */

status_code cmd_spawn(const byte *buf) {
    const char *str = (const char *) &buf[6];
    int32 priority = atoi(str);
    return resume(create(foo, priority, 1, 1, "foo", 0));
}

status_code cmd_chud(const byte *) {
    return resume(create(chud, 64, 1, 1, "chud", 0));
}

status_code cmd_swarm(const byte *) {
    return resume(create(swarm, 64, 1, 1, "swarm", 0));
}

