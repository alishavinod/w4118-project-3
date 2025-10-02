#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <wait.h>
#include <linux/pstrace.h>

#define BUF_SIZE 500

#define __NR_SYSCALL_PSTRACE_ENABLE 467
#define __NR_SYSCALL_PSTRACE_DISABLE 468
#define __NR_SYSCALL_PSTRACE_GET 469
#define __NR_SYSCALL_PSTRACE_CLEAR 470

int main(int argc, char **argv)
{
	struct pstrace buf[BUF_SIZE];
	int ret = 0, j = 0, nr_entries = 0;
	long counter = 0;
	pid_t pid;
    
    syscall(__NR_SYSCALL_PSTRACE_DISABLE);
	syscall(__NR_SYSCALL_PSTRACE_CLEAR);

	pid = fork();

	if (!pid) {
		execl("./traced_process", "./traced_process", NULL);
	} else if (pid < 0) {
		fprintf(stderr, "fork failed\n");
		ret = -1;
		goto out;
	}

    fprintf(stderr, "pstrace_enable: %d\n", pid);
	ret = syscall(__NR_SYSCALL_PSTRACE_ENABLE, pid);
	if (ret) {
		fprintf(stderr, "err: %s\n", strerror(errno));
		goto out;
	}
    
    kill(pid, SIGSTOP);
	fprintf(stderr, "stopped: %d\n", pid);
	sleep(2);
	kill(pid, SIGCONT);

    waitpid(pid, NULL, 0);
    nr_entries = syscall(__NR_SYSCALL_PSTRACE_GET, buf, &counter);
	if (nr_entries < 0) {
		fprintf(stderr, "err: %s\n", strerror(errno));
		ret = -1;
		goto out;
	}

    for (j = 0; j < nr_entries; j++) {
        fprintf(stderr, "cpu=%d pid=%d tid=%d comm=%s state=%ld\n", 
			buf[j].cpu, buf[j].pid, buf[j].tid, buf[j].comm, buf[j].state);
    }

out:
	syscall(__NR_SYSCALL_PSTRACE_DISABLE);
	syscall(__NR_SYSCALL_PSTRACE_CLEAR);

	return 0;
}

