// kernel/pstrace.c
#include <linux/kernel.h>
#include <linux/syscalls.h>
#include <linux/pstrace.h>
#include <linux/sched.h>

SYSCALL_DEFINE1(pstrace_enable, pid_t, pid)
{
    printk(KERN_INFO "pstrace_enable called: The PID is %d\n", pid);
    return 0;
}

SYSCALL_DEFINE0(pstrace_disable)
{
    printk(KERN_INFO "pstrace_disable called\n");
    return 0;
}