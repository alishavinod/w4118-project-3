#ifndef _LINUX_PSTRACE_H
#define _LINUX_PSTRACE_H

#include <linux/types.h>
#include <linux/spinlock.h>
#include <linux/list.h>

struct pstrace_entry {
    pid_t pid;
    struct list_head list;
};

struct pstrace_state {
    bool enabled;
    bool trace_all;
    struct list_head traced_pids;
    spinlock_t lock;
};

extern struct pstrace_state pstrace_global;

long sys_pstrace_enable(pid_t pid);
long sys_pstrace_disable(void);

#endif