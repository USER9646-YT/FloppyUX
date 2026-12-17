#ifndef _SYS_WAIT_H
#define _SYS_WAIT_H

#ifndef _PID_T_DEFINED
#define _PID_T_DEFINED
typedef int pid_t;
#endif

#define WNOHANG 1

// the kernel stores (exit_code & 0xFF) << 8; signal deaths exit with 128 + sig
#define WIFEXITED(s)   (((s) & 0x7F) == 0)
#define WEXITSTATUS(s) (((s) >> 8) & 0xFF)
#define WIFSIGNALED(s) (0)
#define WTERMSIG(s)    (0)

pid_t waitpid(pid_t pid, int *status, int options);
pid_t wait(int *status);

#endif