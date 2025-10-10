#include <linux/kernel.h>
#include <linux/syscalls.h>
#include <linux/sched/signal.h>
#include <linux/slab.h>
#include <linux/pstrace.h>

struct pstrace_state pstrace_global = {
    .enabled = false,
    .trace_all = false,
    .traced_tgid = -1,
    .lock = __SPIN_LOCK_UNLOCKED(pstrace_global.lock)
};

struct pstrace_kernel pstrace_buffer = {
    .counter = 0,
    .head = 0,
    .tail = 0,
    .lock = __SPIN_LOCK_UNLOCKED(pstrace_buffer.lock),
};

SYSCALL_DEFINE1(pstrace_enable, pid_t, pid)
{
    struct task_struct *task;

    spin_lock(&pstrace_global.lock);

    if (pid == -1) {
        pstrace_global.trace_all = true;
        pstrace_global.enabled = true;
        pstrace_global.traced_tgid = -1;
        spin_unlock(&pstrace_global.lock);
        printk(KERN_INFO "pstrace: enabled for all processes\n");
        return 0;
    }

    task = pid_task(find_vpid(pid), PIDTYPE_PID);
    if (!task || task->tgid != pid) {
        spin_unlock(&pstrace_global.lock);
        printk(KERN_WARNING "pstrace: pid %d is not a thread group leader\n", pid);
        return -ESRCH;
    }

    pstrace_global.trace_all = false;
    pstrace_global.traced_tgid = pid;
    pstrace_global.enabled = true;

    spin_unlock(&pstrace_global.lock);

    printk(KERN_INFO "pstrace: enabled for tgid=%d\n", pid);
    return 0;
}
SYSCALL_DEFINE0(pstrace_disable)
{
    spin_lock(&pstrace_global.lock);

    if (!pstrace_global.enabled) {
        spin_unlock(&pstrace_global.lock);
        printk(KERN_INFO "pstrace: disable called before enable (noop)\n");
        return 0;
    }

    pstrace_global.enabled = false;
    pstrace_global.trace_all = false;
    pstrace_global.traced_tgid = -1;

    spin_unlock(&pstrace_global.lock);

    printk(KERN_INFO "pstrace: tracing disabled\n");
    return 0;
}