#ifndef _UNISTD_H
#define _UNISTD_H

#include <stddef.h>
#include <sys/procinfo.h>

#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif

struct utsname;

typedef int ssize_t;

void _exit(int code) __attribute__((noreturn));

int     fork(void);
ssize_t read(int fd, void *buf, size_t n);
ssize_t write(int fd, const void *buf, size_t n);
int     close(int fd);
int     lseek(int fd, int off, int whence);
int     dup(int fd);
int     dup2(int oldfd, int newfd);
int     pipe(int fds[2]);
int     unlink(const char *path);
int     rmdir(const char *path);
int     chdir(const char *path);
char   *getcwd(char *buf, size_t size);
int     execv(const char *path, char *const argv[]);
int     execve(const char *path, char *const argv[], char *const envp[]);
int     getpid(void);
int     getppid(void);
int     getuid(void);
int     getgid(void);
int     setuid(unsigned uid);
int     setgid(unsigned gid);
int     chown(const char *path, int uid, int gid);
int     isatty(int fd);
unsigned sleep(unsigned seconds);
int     usleep(unsigned usec);
void   *sbrk(int incr);
void    sync(void);
int uname(struct utsname *u);
int procinfo(int index, struct procinfo *pi);

#ifndef _SYS_WAIT_H
struct wait_status;
#endif

int waitpid(int pid, int *status, int options);

// non-POSIX, thin wrappers over the kernel calls
int     mount(const char *src, const char *target, const char *type);
int     umount(const char *target);
int     reboot(int cmd);

#endif