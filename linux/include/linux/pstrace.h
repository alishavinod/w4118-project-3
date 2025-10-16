#ifndef _LINUX_PSTRACE_H
#define _LINUX_PSTRACE_H
#define PSTRACE_BUF_SIZE 500

#include <linux/types.h>
#include <linux/spinlock.h>
#include <uapi/linux/pstrace.h>
#include <linux/wait.h>

struct pstrace_kernel {
    struct pstrace entry[PSTRACE_BUF_SIZE];
    long counter;
    int head;
    int tail;
    spinlock_t lock;
    wait_queue_head_t wait_queue;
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