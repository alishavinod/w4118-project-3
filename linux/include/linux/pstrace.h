#ifndef _LINUX_PSTRACE_H
#define _LINUX_PSTRACE_H
#define PSTRACE_BUF_SIZE 500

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
	//added fields 
	int head; //oldest entry 
	int tail; //most recently added 
	spinlock_t lock; 
};

extern struct pstrace_state pstrace_global;

long sys_pstrace_enable(pid_t pid);
long sys_pstrace_disable(void);

#endif