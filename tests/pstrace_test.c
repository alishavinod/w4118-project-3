#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <stdlib.h>
#include <wait.h>
#include <linux/pstrace.h>

#define BUF_SIZE 500
#define __NR_SYSCALL_PSTRACE_ENABLE 467
#define __NR_SYSCALL_PSTRACE_DISABLE 468
#define __NR_SYSCALL_PSTRACE_GET 469
#define __NR_SYSCALL_PSTRACE_CLEAR 470

#define NUM_CHILDREN 520  // enough to generate >500 entries

int main(void)
{
    struct pstrace buf[BUF_SIZE];
    int ret = 0, j = 0, nr_entries = 0;
    long counter = 0;

    FILE *output = fopen("pstrace_output3.txt", "w");
    if (!output) {
        perror("fopen");
        return 1;
    }

    syscall(__NR_SYSCALL_PSTRACE_DISABLE);
    syscall(__NR_SYSCALL_PSTRACE_CLEAR);

    // Enable tracing for all processes
    syscall(__NR_SYSCALL_PSTRACE_ENABLE, -1);

    // First GET: get current buffer state and initial counter
    nr_entries = syscall(__NR_SYSCALL_PSTRACE_GET, buf, &counter);
    if (nr_entries < 0) {
        perror("first pstrace_get");
        goto out;
    }

    // counter now holds the *next* expected entry index (one past newest)
    long start_counter = (counter > 0) ? (counter - 1) : 0;

    fprintf(stderr, "[test3] First GET returned %d entries (counter = %ld)\n",
            nr_entries, counter);
    fprintf(stderr, "[test3] Using start_counter = %ld for next GET\n", start_counter);

    // Flood the trace buffer to generate at least 500 new records
    fprintf(stderr, "[test3] Spawning %d child processes...\n", NUM_CHILDREN);
    for (int i = 0; i < NUM_CHILDREN; i++) {
        pid_t pid = fork();
        if (pid == 0) {
            _exit(0);
        } else if (pid > 0) {
            waitpid(pid, NULL, 0);
        } else {
            perror("fork");
            goto out;
        }
    }

    fprintf(stderr,
            "[test3] Second GET with counter=%ld — should block until 500 new records exist...\n",
            start_counter);

    // Second GET: waits for 500 new entries from start_counter
    nr_entries = syscall(__NR_SYSCALL_PSTRACE_GET, buf, &start_counter);
    if (nr_entries < 0) {
        perror("second pstrace_get");
        goto out;
    }

    fprintf(stderr, "[test3] Second GET returned %d new entries (counter now = %ld)\n",
            nr_entries, start_counter);

    // Write results to output file
    for (j = 0; j < nr_entries; j++) {
        fprintf(output, "cpu=%d pid=%d tid=%d comm=%s state=%ld\n",
                buf[j].cpu, buf[j].pid, buf[j].tid, buf[j].comm, buf[j].state);
    }

out:
    syscall(__NR_SYSCALL_PSTRACE_DISABLE);
    fclose(output);

    fprintf(stderr,
            "[test3] Trace complete — output written to pstrace_output3.txt\n");

    return ret;
}