#ifndef RIO_STD_H
#define RIO_STD_H

/* types */
typedef __INT8_TYPE__   int8; 
typedef __INT16_TYPE__  int16; 
typedef __INT32_TYPE__  int32; 
typedef __INT64_TYPE__  int64; 

typedef __UINT8_TYPE__  uint8; 
typedef __UINT16_TYPE__ uint16; 
typedef __UINT32_TYPE__ uint32; 
typedef __UINT64_TYPE__ uint64; 

/* limits */

#ifndef LIMITS
#define LIMITS
#define INT8_MAX  (__INT8_MAX__)
#define INT16_MAX (__INT16_MAX__)
#define INT32_MAX (__INT32_MAX__)
#define INT64_MAX (__INT64_MAX__)

#define INT8_MIN  (-INT8_MAX - 1)
#define INT16_MIN (-INT16_MAX - 1)
#define INT32_MIN (-INT32_MAX - 1)
#define INT64_MIN (-INT64_MAX - 1)

#define UINT8_MAX  (__UINT8_MAX__)
#define UINT16_MAX (__UINT16_MAX__)
#define UINT32_MAX (__UINT32_MAX__)
#define UINT64_MAX (__UINT64_MAX__)
#endif

/* shared types */

#ifndef COMMON_TYPES
#define COMMON_TYPES

typedef uint8 byte;
typedef int8 status_code;
typedef status_code process;
typedef int32 pid;
typedef int32 sid;
static constexpr status_code OK = 0;
static constexpr status_code ERR = -1;

// don't forget to update ktypes to match!
enum SyscallCode : uint64 {
    // process management
    SYS_EXIT,
    SYS_CREATE,
    SYS_RESUME,
    SYS_KILL,
    SYS_GETPID,
    SYS_LISTPROCS,
    SYS_SHUTDOWN,
    SYS_GETPROCSTATE,
    SYS_YIELD,

    // semaphore
    SYS_NEWSEM,
    SYS_SEMWAIT,
    SYS_SEMRELEASE,
    SYS_SEMFREE,

    // timed events
    SYS_SLEEP,

    // IO
    SYS_WRITE,
    SYS_READ, // TODO: console driver

    // memory TODO: I'm thinking of something like sbrk()
    SYS_GETMEM,
    SYS_FREEMEM,
    SYS_MEMUSAGE,
    SYS_MIGRATE,

    SYS_NCODES,
};

static inline bool valid_syscall(enum SyscallCode code) {
    return code < SYS_NCODES;
}

#endif

/* prototypes */

/**
 * The array size must be 7 regardless of the paramter count of the requested
 * syscall. Otherwise, get ready for a scary amount of undefined accesses.
 */

uint64 syscall(enum SyscallCode code, uint64 args[7]);

status_code exit();
pid create(void *fn, int32 priority, uint32 n_stack_pages,
           uint32 n_heap_pages, const char *name, uint32 n_args, ...);
status_code resume(pid id);
status_code kill(pid id);
pid get_pid();
status_code proclist();
status_code shutdown(status_code code);
uint8 procstate(pid proc);
status_code yield();

sid new_semaphore(int32 count);
status_code semaphore_wait(sid sem);
status_code semaphore_release(sid sem);
status_code free_semaphore(sid sem);

status_code sleep(uint64 ms);
uint64 uptime();

status_code write(const char *str);
status_code read(byte *buf, uint64 len);
void printf(const char *format, ...);

byte *get_mem(uint32 bytes);
status_code free_mem(uint32 bytes);
uint64 mem_usage();
status_code memcpy(byte *dest, byte *src, uint64 len);
status_code memset(byte *dest, byte val, uint64 len);
status_code migrate(byte *addr, uint64 n_pages);

int32 strncmp(const char *s1, const char *s2, int32 n);
int32 atoi(const char *str);
uint64 strlen(const char *str);

#endif
