#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <errno.h>
#include <string.h>
#include <signal.h>

#define __NR_pstrace_enable 467 
#define __NR_pstrace_get    469  
#define PSTRACE_BUF_SIZE    500  

struct pstrace {
    int pid;
    int tid;
    long state;
    int cpu;
    char comm[16];
};

const char *state_str(long state) {
    switch (state) {
        case 0x00000000: return "TASK_RUNNING";
        case 0x0003: return "TASK_RUNNABLE";
        case 0x00000001: return "TASK_INTERRUPTIBLE";
        default: return "OTHER";
    }
}

int main() {
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork failed");
        return 1;
    }

    if (pid == 0) {
        // Child process: CPU-bound task
        FILE *f = fopen("/dev/null", "w");
		if (!f) {
			perror("fopen /dev/null failed");
			exit(1);
		}
		dup2(fileno(f), STDOUT_FILENO);  // redirect stdout to /dev/null
		fclose(f);

		execlp("yes", "yes", NULL);
		perror("execlp failed");
		exit(1);
    }

    // Parent process: pid contains child PID
    printf("Child PID: %d\n", pid);

    // Enable pstrace for this specific PID
    if (syscall(__NR_pstrace_enable, pid) < 0) {
        perror("pstrace_enable failed");
        kill(pid, 9);
        return 1;
    }

    // Let the child run for a few seconds to generate TASK_RUNNING states
    sleep(3);

    // Allocate buffer for pstrace_get
    struct pstrace *entries = malloc(sizeof(struct pstrace) * PSTRACE_BUF_SIZE);
    if (!entries) {
        perror("malloc failed");
        kill(pid, 9);
        return 1;
    }

    long counter = 0;
    int ret = syscall(__NR_pstrace_get, entries, &counter);
    if (ret < 0) {
        perror("pstrace_get failed");
        free(entries);
        kill(pid, 9);
        return 1;
    }

    printf("Retrieved %ld entries:\n", counter);
    for (long i = 0; i < counter; i++) {
        printf("[%3ld] PID=%d TID=%d CPU=%d STATE=%s COMM=%s\n",
               i,
               entries[i].pid,
               entries[i].tid,
               entries[i].cpu,
               state_str(entries[i].state),
               entries[i].comm);
    }

    free(entries);
    kill(pid, 9);  // Clean up the child
    return 0;
}
