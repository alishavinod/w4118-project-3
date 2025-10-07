#include <linux/kernel.h>
#include <linux/syscalls.h>
#include <linux/sched/signal.h>
#include <linux/slab.h>
#include <linux/pstrace.h>

struct pstrace_state pstrace_global = {
    .enabled = false,
    .trace_all = false,
    .traced_pids = LIST_HEAD_INIT(pstrace_global.traced_pids),
    .lock = __SPIN_LOCK_UNLOCKED(pstrace_global.lock)
};
//declaring a global instance 
struct pstrace_kernel pstrace_buffer = {
	.counter = 0,
	.head = 0,
	.tail = 0,
	.lock = __SPIN_LOCK_UNLOCKED(pstrace_buffer.lock),
};

SYSCALL_DEFINE1(pstrace_enable, pid_t, pid)
{
    struct task_struct *task;
    struct task_struct *t;
    struct pstrace_entry *entry, *tmp;

    spin_lock(&pstrace_global.lock);

    if (pstrace_global.enabled) {
        list_for_each_entry_safe(entry, tmp, &pstrace_global.traced_pids, list) {
            list_del(&entry->list);
            kfree(entry);
        }
    }

    if (pid == -1) {
        pstrace_global.trace_all = true;
        pstrace_global.enabled = true;
        spin_unlock(&pstrace_global.lock);
        printk(KERN_INFO "pstrace: enabled for all processes\n");
        return 0;
    }

    rcu_read_lock();
    task = find_task_by_vpid(pid);
    if (!task) {
        rcu_read_unlock();
        spin_unlock(&pstrace_global.lock);
        return -ESRCH;
    }

    for_each_thread(task, t) {
        entry = kmalloc(sizeof(*entry), GFP_ATOMIC);
        if (!entry) {
            rcu_read_unlock();
            spin_unlock(&pstrace_global.lock);
            return -ENOMEM;
        }
        entry->pid = t->pid;
        list_add_tail(&entry->list, &pstrace_global.traced_pids);
        printk(KERN_INFO "pstrace: tracing pid=%d\n", t->pid);
    }

    rcu_read_unlock();

    pstrace_global.trace_all = false;
    pstrace_global.enabled = true;

    spin_unlock(&pstrace_global.lock);
    return 0;
}

SYSCALL_DEFINE0(pstrace_disable)
{
    struct pstrace_entry *entry, *tmp;

    spin_lock(&pstrace_global.lock);

    if (!pstrace_global.enabled) {
        spin_unlock(&pstrace_global.lock);
        printk(KERN_INFO "pstrace: disable called before enable (noop)\n");
        return 0;
    }

    list_for_each_entry_safe(entry, tmp, &pstrace_global.traced_pids, list) {
        list_del(&entry->list);
        kfree(entry);
    }

    pstrace_global.enabled = false;
    pstrace_global.trace_all = false;

    spin_unlock(&pstrace_global.lock);

    printk(KERN_INFO "pstrace: tracing disabled\n");
    return 0;
}
