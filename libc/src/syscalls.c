#include <stddef.h>
#include <stdarg.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/ioctl.h>
#include <sys/utsname.h>
#include <sys/procinfo.h>
#include <sys/reboot.h>
#include <sys/syscall.h>
#include <dirent.h>

void _exit(int code) {
    __syscall3(SYS_EXIT, code, 0, 0);
    for (;;) ;
}

int fork(void)                          { return __sysret(__syscall3(SYS_FORK, 0, 0, 0)); }
ssize_t read(int fd, void *b, size_t n) { return __sysret(__syscall3(SYS_READ, fd, (int)b, (int)n)); }
ssize_t write(int fd, const void *b, size_t n)
                                        { return __sysret(__syscall3(SYS_WRITE, fd, (int)b, (int)n)); }
int close(int fd)                       { return __sysret(__syscall3(SYS_CLOSE, fd, 0, 0)); }
int lseek(int fd, int off, int whence)  { return __sysret(__syscall3(SYS_LSEEK, fd, off, whence)); }
int unlink(const char *p)               { return __sysret(__syscall3(SYS_UNLINK, (int)p, 0, 0)); }
int rmdir(const char *p)                { return __sysret(__syscall3(SYS_RMDIR, (int)p, 0, 0)); }
int chdir(const char *p)                { return __sysret(__syscall3(SYS_CHDIR, (int)p, 0, 0)); }
int dup(int fd)                         { return __sysret(__syscall3(SYS_DUP, fd, 0, 0)); }
int dup2(int a, int b)                  { return __sysret(__syscall3(SYS_DUP2, a, b, 0)); }
int pipe(int fds[2])                    { return __sysret(__syscall3(SYS_PIPE, (int)fds, 0, 0)); }
int getpid(void)                        { return __syscall3(SYS_GETPID, 0, 0, 0); }
int getppid(void)                       { return __syscall3(SYS_GETPPID, 0, 0, 0); }
int getuid(void)                        { return __syscall3(SYS_GETUID, 0, 0, 0); }
int getgid(void)                        { return __syscall3(SYS_GETGID, 0, 0, 0); }
int setuid(unsigned u)                  { return __sysret(__syscall3(SYS_SETUID, (int)u, 0, 0)); }
int setgid(unsigned g)                  { return __sysret(__syscall3(SYS_SETGID, (int)g, 0, 0)); }
int chown(const char *p, int u, int g)  { return __sysret(__syscall3(SYS_CHOWN, (int)p, u, g)); }
int chmod(const char *p, unsigned mode) { return __sysret(__syscall3(SYS_CHMOD, (int)p, (int)mode, 0)); }
int mkdir(const char *p, unsigned mode) { (void)mode; return __sysret(__syscall3(SYS_MKDIR, (int)p, 0, 0)); }
int rename(const char *a, const char *b){ return __sysret(__syscall3(SYS_RENAME, (int)a, (int)b, 0)); }
int kill(int pid, int sig)              { return __sysret(__syscall3(SYS_KILL, pid, sig, 0)); }
void sync(void)                         { __syscall3(SYS_SYNC, 0, 0, 0); }
int stat(const char *p, struct stat *st){ return __sysret(__syscall3(SYS_STAT, (int)p, (int)st, 0)); }
int uname(struct utsname *u)            { return __sysret(__syscall3(SYS_UNAME, (int)u, 0, 0)); }
int reboot(int cmd)                     { return __sysret(__syscall3(SYS_REBOOT, cmd, 0, 0)); }
int umount(const char *t)               { return __sysret(__syscall3(SYS_UMOUNT, (int)t, 0, 0)); }
int procinfo(int i, struct procinfo *pi){ return __sysret(__syscall3(SYS_PROCINFO, i, (int)pi, 0)); }

int mount(const char *src, const char *tgt, const char *type) {
    return __sysret(__syscall3(SYS_MOUNT, (int)src, (int)tgt, (int)type));
}

// The kernel ignores the mode argument, so open() just forwards (path, flags)
int open(const char *p, int flags, ...) {
    return __sysret(__syscall3(SYS_OPEN, (int)p, flags, 0));
}

// Every kernel ioctl takes one word-sized argument (value or pointer)
int ioctl(int fd, unsigned req, ...) {
    va_list ap;
    va_start(ap, req);
    unsigned arg = va_arg(ap, unsigned);
    va_end(ap);
    return __sysret(__syscall3(SYS_IOCTL, fd, (int)req, (int)arg));
}

int execv(const char *path, char *const argv[]) {
    return __sysret(__syscall3(SYS_EXECVE, (int)path, (int)argv, 0));
}

// There is no environment in the kernel, so envp is ignored
int execve(const char *path, char *const argv[], char *const envp[]) {
    (void)envp;
    return execv(path, argv);
}

pid_t waitpid(pid_t pid, int *st, int opts) {
    return __sysret(__syscall3(SYS_WAITPID, pid, (int)st, opts));
}

pid_t wait(int *st) {
    return waitpid(-1, st, 0);
}

int nanosleep(const struct timespec *req, struct timespec *rem) {
    (void)rem;
    return __sysret(__syscall3(SYS_NANOSLEEP, (int)req, 0, 0));
}

// The kernel returns the length of the string, not a pointer
char *getcwd(char *buf, size_t size) {
    int r = __sysret(__syscall3(SYS_GETCWD, (int)buf, (int)size, 0));
    return r < 0 ? NULL : buf;
}

unsigned sleep(unsigned sec) {
    struct timespec ts = { (int)sec, 0 };
    return nanosleep(&ts, NULL) == 0 ? 0 : sec;
}

int usleep(unsigned us) {
    struct timespec ts = { (int)(us / 1000000u), (int)(us % 1000000u) * 1000 };
    return nanosleep(&ts, NULL);
}

int isatty(int fd) {
    struct winsize ws;
    return ioctl(fd, TIOCGWINSZ, &ws) == 0;
}

void *sbrk(int incr) {
    unsigned old = (unsigned)__syscall3(SYS_BRK, 0, 0, 0);
    if (incr == 0) return (void *)old;

    unsigned want = old + (unsigned)incr;
    if ((unsigned)__syscall3(SYS_BRK, (int)want, 0, 0) != want) {
        errno = ENOMEM;
        return (void *)-1;
    }
    return (void *)old;
}

int readdir(int fd, struct dirent *dirp) {
    return __sysret(__syscall3(SYS_READDIR, fd, (int)dirp, 0));
}