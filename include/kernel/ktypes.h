#ifndef KTYPES_H
#define KTYPES_H

/**
 * ktypes.h
 *
 * Defines the types to be used in the RIO kernel
 */

// kernel data types
typedef __INT8_TYPE__   int8; 
typedef __INT16_TYPE__  int16; 
typedef __INT32_TYPE__  int32; 
typedef __INT64_TYPE__  int64; 

typedef __UINT8_TYPE__  uint8; 
typedef __UINT16_TYPE__ uint16; 
typedef __UINT32_TYPE__ uint32; 
typedef __UINT64_TYPE__ uint64; 

#ifndef COMMON_TYPES
#define COMMON_TYPES

typedef uint8 byte;
typedef int8 status_code;
static constexpr status_code OK = 0;
static constexpr status_code ERR = -1;
typedef status_code process;
typedef int32 pid;
typedef int32 sid;

// don't forget to update riostd to match!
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

typedef uint64 intmask;
typedef uint64 pte_t;
typedef int32 syscall;

// type limits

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

#endif
