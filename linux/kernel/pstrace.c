#include <linux/kernel.h>
#include <linux/syscalls.h>
#include <linux/sched/signal.h>
#include <linux/slab.h>
#include <linux/pstrace.h>
#include <linux/sched.h>
#include <linux/sched/task.h>
#include <linux/uaccess.h>
#include <linux/spinlock.h>
#include <linux/string.h>
#include <linux/pid.h>
#include <linux/rcupdate.h>
#include <linux/types.h>
#include <linux/errno.h>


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
    spin_lock(&pstrace_global.lock);

    if (pid == -1) {
        pstrace_global.trace_all = true;
        pstrace_global.enabled = true;
        pstrace_global.traced_tgid = -1;
        spin_unlock(&pstrace_global.lock);
        printk(KERN_INFO "pstrace: enabled for all processes\n");
        return 0;
    }

    if (pid == 0) {
        // special case: trace the idle task (or all idle tasks)
        pstrace_global.trace_all = false;
        pstrace_global.enabled = true;
        pstrace_global.traced_tgid = 0; // use 0 to mark idle-task tracing
        spin_unlock(&pstrace_global.lock);
        printk(KERN_INFO "pstrace: enabled for idle task(s)\n");
        return 0;
    }
    
    struct task_struct *task;

    rcu_read_lock();
    task = find_task_by_vpid(pid);
    
    if (!task) {
        rcu_read_unlock();
        spin_unlock(&pstrace_global.lock);
        printk(KERN_INFO "pstrace: enable failed, no such pid=%d\n", pid);
        return -ESRCH;
    }

    if (task->pid != task->tgid) {
        rcu_read_unlock();
        spin_unlock(&pstrace_global.lock);
        printk(KERN_INFO "pstrace: enable failed, pid=%d not a thread group leader\n", pid);
        return -EINVAL; // Not a thread group leader
    }

    rcu_read_unlock();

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

SYSCALL_DEFINE2(pstrace_get, struct pstrace __user *, buf, long __user *, counter)
{
    if (buf)
    {
        long kcounter;
        if (copy_from_user(&kcounter, counter, sizeof(long)))
            return -EFAULT;

        if (kcounter < 0)
            return -EINVAL;

        if (kcounter == 0) {
            struct pstrace *copy_buf = kmalloc(PSTRACE_BUF_SIZE * sizeof(*copy_buf), GFP_KERNEL);

            if (!copy_buf) {
                return -ENOMEM;
            }

            spin_lock(&pstrace_buffer.lock);
            kcounter = (pstrace_buffer.tail - pstrace_buffer.head + PSTRACE_BUF_SIZE) % PSTRACE_BUF_SIZE;
            int index = pstrace_buffer.head;
            
            for(int i=0; i < kcounter; i++)
            {
                copy_buf[i] = pstrace_buffer.entry[index];
                index = (index+1) % PSTRACE_BUF_SIZE;
            }
            spin_unlock(&pstrace_buffer.lock);

            if (copy_to_user(buf, copy_buf, kcounter * sizeof(*copy_buf)))
            {
                kfree(copy_buf);
                return -EFAULT;
            }
            if (copy_to_user(counter, &kcounter, sizeof(long)))
            {
                kfree(copy_buf);
                return -EFAULT;
            }
            kfree(copy_buf);
        }

        return 0;
    }
    return -EINVAL;
}


SYSCALL_DEFINE0(pstrace_clear)
{
    spin_lock(&pstrace_buffer.lock);
    pstrace_buffer.head = 0;
    pstrace_buffer.tail = 0;
    spin_unlock(&pstrace_buffer.lock);
    return 0;
}

void pstrace_add(struct task_struct *p, long stateoption)
{
    struct pstrace trace_entry;

    spin_lock(&pstrace_global.lock);

    if (!pstrace_global.enabled) {
        spin_unlock(&pstrace_global.lock);
        return;
    }

    if (!pstrace_global.trace_all && p->tgid != pstrace_global.traced_tgid) {
        spin_unlock(&pstrace_global.lock);
        return;
    }
	/*Only log meaningful change in states*/
	if(!(stateoption == TASK_RUNNING || stateoption == TASK_RUNNABLE || stateoption == TASK_INTERRUPTIBLE || stateoption == TASK_UNINTERRUPTIBLE || stateoption == __TASK_STOPPED || stateoption == EXIT_ZOMBIE || stateoption == EXIT_DEAD)){
		spin_unlock(&pstrace_global.lock);
		return;
	}
    spin_unlock(&pstrace_global.lock);

    trace_entry.cpu = task_cpu(p);
    trace_entry.state = stateoption;
    trace_entry.pid = p->tgid;
    trace_entry.tid = p->pid;
    strscpy(trace_entry.comm, p->comm, sizeof(trace_entry.comm));
    unsigned long flags;
    
    spin_lock_irqsave(&pstrace_buffer.lock, flags);

    pstrace_buffer.entry[pstrace_buffer.tail] = trace_entry;

    pstrace_buffer.tail = (pstrace_buffer.tail + 1) % PSTRACE_BUF_SIZE;

    if (pstrace_buffer.tail == pstrace_buffer.head) {
        pstrace_buffer.head = (pstrace_buffer.head + 1) % PSTRACE_BUF_SIZE;
    }

    pstrace_buffer.counter++;

    spin_unlock_irqrestore(&pstrace_buffer.lock, flags);
}