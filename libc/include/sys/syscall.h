#ifndef _SYS_SYSCALL_H
#define _SYS_SYSCALL_H

#include <errno.h>

#define SYS_EXIT      1
#define SYS_FORK      2
#define SYS_READ      3
#define SYS_WRITE     4
#define SYS_OPEN      5
#define SYS_CLOSE     6
#define SYS_WAITPID   7
#define SYS_UNLINK   10
#define SYS_EXECVE   11
#define SYS_CHDIR    12
#define SYS_CHMOD    15
#define SYS_CHOWN    16
#define SYS_LSEEK    19
#define SYS_GETPID   20
#define SYS_MOUNT    21
#define SYS_UMOUNT   22
#define SYS_SETUID   23
#define SYS_GETUID   24
#define SYS_SYNC     36
#define SYS_KILL     37
#define SYS_RENAME   38
#define SYS_MKDIR    39
#define SYS_RMDIR    40
#define SYS_DUP      41
#define SYS_PIPE     42
#define SYS_BRK      45
#define SYS_SETGID   46
#define SYS_GETGID   47
#define SYS_IOCTL    54
#define SYS_DUP2     63
#define SYS_GETPPID  64
#define SYS_REBOOT   88
#define SYS_READDIR  89
#define SYS_STAT    106
#define SYS_UNAME   122
#define SYS_NANOSLEEP 162
#define SYS_GETCWD  183
#define SYS_PROCINFO 400

// int 0x80: eax = number, ebx/ecx/edx = arguments, result in eax
static inline int __syscall3(int n, int a, int b, int c) {
    int r;
    __asm__ volatile ("int $0x80"
                      : "=a"(r)
                      : "a"(n), "b"(a), "c"(b), "d"(c)
                      : "memory", "cc");
    return r;
}

// Kernel errors are -1 .. -4095; anything else (even an address) is a result
static inline int __sysret(int r) {
    if ((unsigned)r > (unsigned)-4096) {
        errno = -r;
        return -1;
    }
    return r;
}

#endif