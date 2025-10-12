#ifndef _LINUX_PSTRACE_H
#define _LINUX_PSTRACE_H
#define PSTRACE_BUF_SIZE 500
//#define TASK_RUNNABLE 0x0003 /*on run queue but not necesarily running*/ 

#include <linux/types.h>
#include <linux/spinlock.h>

struct pstrace {
    int cpu;
    char comm[16];
    long state;
    pid_t pid;
    pid_t tid;
};

struct pstrace_kernel {
    struct pstrace entry[PSTRACE_BUF_SIZE];
    long counter;
    int head;
    int tail;
    spinlock_t lock;
};

struct pstrace_state {
    bool enabled;
    bool trace_all;
    pid_t traced_tgid;
    spinlock_t lock;
};

extern struct pstrace_state pstrace_global;

void pstrace_add(struct task_struct *p, long stateoption);

long sys_pstrace_enable(pid_t pid);
long sys_pstrace_disable(void);
long sys_pstrace_get(struct pstrace *buf, long counter);
long sys_pstrace_clear(void);

#endif