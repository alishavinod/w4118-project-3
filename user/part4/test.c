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

	FILE *output = fopen("pstrace_output.txt", "w");

	if (!output) {
		perror("fopen");
		return 1;
	}

	syscall(__NR_SYSCALL_PSTRACE_DISABLE);
	syscall(__NR_SYSCALL_PSTRACE_CLEAR);

	pid = fork();
	if (!pid) {
		execl("./seven_states", "seven_states", NULL);
		_exit(1);
	} else if (pid < 0) {
		fprintf(stderr, "fork failed: %s\n", strerror(errno));
		fclose(output);
		ret = -1;
		goto out;
	}

	fprintf(stderr, "Tracing child pid=%d\n", pid);

	ret = syscall(__NR_SYSCALL_PSTRACE_ENABLE, pid);
	if (ret) {
		fprintf(stderr, "err: %s\n", strerror(errno));
		goto out;
	}

    sleep(2);
    kill(pid, SIGCONT);
    waitpid(pid, NULL, 0);
    while(1)
    {
        if (waitpid(pid, NULL, WNOHANG) > 0)
        {
            perror("waipid");
            break;
        }

        nr_entries = syscall(__NR_SYSCALL_PSTRACE_GET, buf, &counter);
        if (nr_entries <= 0) {
            perror("pstrace_get");
            break;
        }
        else if (nr_entries > 0) {
            for (j = 0; j < nr_entries; j++) {
                fprintf(output, "cpu=%d pid=%d tid=%d comm=%s state=%ld\n", 
                    buf[j].cpu, buf[j].pid, buf[j].tid, buf[j].comm, buf[j].state);
            }
            fflush(output);
        }
    }

out:
	syscall(__NR_SYSCALL_PSTRACE_DISABLE);
	syscall(__NR_SYSCALL_PSTRACE_CLEAR);
	fclose(output);

	fprintf(stderr,
			"Trace complete — output written to pstrace_output.txt\n");
	return ret;
}
