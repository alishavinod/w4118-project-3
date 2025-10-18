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

static bool waitqueue_initialized;

static bool was_cleared;

static void initialize_pstrace_buffer_once(void)
{
	if (!waitqueue_initialized) {
		init_waitqueue_head(&pstrace_buffer.wait_queue);
		waitqueue_initialized = true;
	}
}

SYSCALL_DEFINE1(pstrace_enable, pid_t, pid)
{
	initialize_pstrace_buffer_once();
	spin_lock(&pstrace_global.lock);

	if (pid == -1) {
		pstrace_global.trace_all = true;
		pstrace_global.enabled = true;
		pstrace_global.traced_tgid = -1;
		spin_unlock(&pstrace_global.lock);
		return 0;
	}

	if (pid == 0) {
		pstrace_global.trace_all = false;
		pstrace_global.enabled = true;
		pstrace_global.traced_tgid = 0;
		spin_unlock(&pstrace_global.lock);
		return 0;
	}
	struct task_struct *task;

	rcu_read_lock();
	task = find_task_by_vpid(pid);
	if (!task) {
		rcu_read_unlock();
		spin_unlock(&pstrace_global.lock);
		return -ESRCH;
	}

	if (task->pid != task->tgid) {
		rcu_read_unlock();
		spin_unlock(&pstrace_global.lock);
		return -EINVAL;
	}

	rcu_read_unlock();

	pstrace_global.trace_all = false;
	pstrace_global.traced_tgid = pid;
	pstrace_global.enabled = true;
	spin_unlock(&pstrace_global.lock);
	return 0;
}

SYSCALL_DEFINE0(pstrace_disable)
{
	spin_lock(&pstrace_global.lock);

	if (!pstrace_global.enabled) {
		spin_unlock(&pstrace_global.lock);
		return 0;
	}

	pstrace_global.enabled = false;
	pstrace_global.trace_all = false;
	pstrace_global.traced_tgid = -1;

	spin_unlock(&pstrace_global.lock);
	return 0;
}

SYSCALL_DEFINE2(pstrace_get, struct pstrace __user *, buf, long __user *, counter)
{
	if (buf) {
		long kcounter;

		if (get_user(kcounter, counter))
			return -EFAULT;

		if (kcounter < 0)
			return -EINVAL;

		if (kcounter == 0) {

			struct pstrace *copy_buf =
					kmalloc(PSTRACE_BUF_SIZE * sizeof(*copy_buf), GFP_KERNEL);

			if (!copy_buf)
				return -ENOMEM;

			int valid_entries;
			long final_counter;

			spin_lock(&pstrace_buffer.lock);

			valid_entries = (pstrace_buffer.tail - pstrace_buffer.head
							+ PSTRACE_BUF_SIZE) % PSTRACE_BUF_SIZE;
			if (valid_entries == 0 && pstrace_buffer.counter > 0)
				valid_entries = PSTRACE_BUF_SIZE;

			for (int i = 0; i < valid_entries; i++) {
				int index = (pstrace_buffer.head + i) % PSTRACE_BUF_SIZE;

				copy_buf[i] = pstrace_buffer.entry[index];
			}

			final_counter = pstrace_buffer.counter;

			spin_unlock(&pstrace_buffer.lock);

			if (copy_to_user(buf, copy_buf, valid_entries * sizeof(*copy_buf))) {
				kfree(copy_buf);
				return -EFAULT;
			}

			if (put_user(final_counter, counter)) {
				kfree(copy_buf);
				return -EFAULT;
			}

			kfree(copy_buf);
			return valid_entries;
		} else if (kcounter > 0) {
			long target = kcounter + PSTRACE_BUF_SIZE - 1;
			DEFINE_WAIT(wait);
			bool cleared = false;

			for (;;) {
				prepare_to_wait(&pstrace_buffer.wait_queue,
								&wait, TASK_INTERRUPTIBLE);

				spin_lock(&pstrace_buffer.lock);
				if (pstrace_buffer.counter >= target || was_cleared) {
					cleared = was_cleared;
					spin_unlock(&pstrace_buffer.lock);
					break;
				}
				spin_unlock(&pstrace_buffer.lock);

				if (signal_pending(current)) {
					finish_wait(&pstrace_buffer.wait_queue, &wait);
					return -ERESTARTSYS;
				}

				schedule();
			}

			finish_wait(&pstrace_buffer.wait_queue, &wait);

			struct pstrace *copy_buf =
					kmalloc(PSTRACE_BUF_SIZE * sizeof(*copy_buf), GFP_KERNEL);

			if (!copy_buf)
				return -ENOMEM;

			spin_lock(&pstrace_buffer.lock);

			int valid_entries = (pstrace_buffer.tail - pstrace_buffer.head
						+ PSTRACE_BUF_SIZE) % PSTRACE_BUF_SIZE;

			if (valid_entries == 0 && pstrace_buffer.counter > 0)
				valid_entries = PSTRACE_BUF_SIZE;

			long current_counter = pstrace_buffer.counter;
			long head_counter = current_counter - valid_entries;

			if (target < head_counter) {
				spin_unlock(&pstrace_buffer.lock);
				if (put_user(current_counter, counter)) {
					kfree(copy_buf);
					return -EFAULT;
				}
				kfree(copy_buf);
				return 0;
			}

			long start = max(kcounter, head_counter);
			long end = min(target, current_counter - 1);
			int num_to_copy = 0;

			for (long c = start; c <= end; c++) {
				int offset = c - head_counter;
				int index = (pstrace_buffer.head + offset) % PSTRACE_BUF_SIZE;

				copy_buf[num_to_copy++] = pstrace_buffer.entry[index];
			}

			long final_counter = cleared ? current_counter : target;

			spin_unlock(&pstrace_buffer.lock);

			if (copy_to_user(buf, copy_buf, num_to_copy * sizeof(*copy_buf))) {
				kfree(copy_buf);
				return -EFAULT;
			}

			if (put_user(final_counter, counter)) {
				kfree(copy_buf);
				return -EFAULT;
			}

			kfree(copy_buf);
			return num_to_copy;
		}

		return kcounter;
	}
	return -EINVAL;
}


SYSCALL_DEFINE0(pstrace_clear)
{
	spin_lock(&pstrace_buffer.lock);
	pstrace_buffer.head = 0;
	pstrace_buffer.tail = 0;
	was_cleared = true;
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

	if (!pstrace_global.trace_all && (p->tgid != pstrace_global.traced_tgid)) {
		spin_unlock(&pstrace_global.lock);
		return;
	}
	spin_unlock(&pstrace_global.lock);

	trace_entry.cpu = task_cpu(p);
	trace_entry.state = stateoption;
	trace_entry.pid = p->pid;
	trace_entry.tid = p->tgid;
	strscpy(trace_entry.comm, p->comm, sizeof(trace_entry.comm));
	spin_lock(&pstrace_buffer.lock);

	pstrace_buffer.entry[pstrace_buffer.tail] = trace_entry;

	pstrace_buffer.tail = (pstrace_buffer.tail + 1) % PSTRACE_BUF_SIZE;

	if (pstrace_buffer.tail == pstrace_buffer.head)
		pstrace_buffer.head = (pstrace_buffer.head + 1) % PSTRACE_BUF_SIZE;

	pstrace_buffer.counter++;
	wake_up_all(&pstrace_buffer.wait_queue);
	spin_unlock(&pstrace_buffer.lock);
}
