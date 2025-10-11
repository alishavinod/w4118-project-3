#ifndef _UAPI_LINUX_PSTRACE_H
#define _UAPI_LINUX_PSTRACE_H
#define PSTRACE_BUF_SIZE 500

#include <linux/types.h>

#define PSTRACE_ENABLE_SYSCALL 467
#define PSTRACE_DISABLE_SYSCALL 468

struct pstrace {
    int cpu;
    char comm[16];
    long state;
    pid_t pid;
    pid_t tid;
};

#endif