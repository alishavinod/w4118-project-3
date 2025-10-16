#ifndef _UAPI_LINUX_PSTRACE_H
#define _UAPI_LINUX_PSTRACE_H
#define PSTRACE_BUF_SIZE 500
#define TASK_RUNNABLE 0x00000003

#include <linux/types.h>

struct pstrace {
    int cpu;
    char comm[16];
    long state;
    pid_t pid;
    pid_t tid;
    //long entry_counter;
};

#endif