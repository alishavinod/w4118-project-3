#include <stdio.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <stdlib.h>

int main(void)
{
    printf("[seven_states] PID = %d\n", getpid());

    printf("[seven_states] Running\n");
    sleep(1);                
    printf("[seven_states] Sleeping\n");

    int fd = open("../sample_programs/sample_output.txt", O_RDONLY);
    if (!fd) {
        perror("open");
        return 1;
    }

    char buf[4096];
    ssize_t n = read(fd, buf, sizeof(buf));
    if (n < 0)
        perror("read");
    close(fd);

    printf("[seven_states] Disk I/O read.\n");
    printf("[seven_states] Sending SIGSTOP to kill child process\n");
    kill(getpid(), SIGSTOP);

    printf("[seven_states] Exiting\n");
    return 0;
}