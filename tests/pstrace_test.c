#include <sys/syscall.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>

#define __NR_pstrace_enable 467
#define __NR_pstrace_disable 468

int main(void)
{
    long ret;

    printf("== Testing pstrace_enable(-1) ==\n");
    ret = syscall(__NR_pstrace_enable, -1);
    if (ret < 0)
        perror("pstrace_enable(-1)");
    else
        printf("Enabled tracing for all\n");

    printf("== Testing pstrace_disable() ==\n");
    ret = syscall(__NR_pstrace_disable);
    if (ret < 0)
        perror("pstrace_disable");
    else
        printf("Disabled tracing\n");

    printf("== Testing pstrace_enable(getpid()) ==\n");
    pid_t pid = getpid();
    ret = syscall(__NR_pstrace_enable, pid);
    if (ret < 0)
        perror("pstrace_enable(pid)");
    else
        printf("Enabled tracing for pid=%d\n", pid);

    printf("== Testing invalid pid ==\n");
    ret = syscall(__NR_pstrace_enable, 999999);  // hopefully nonexistent
    if (ret < 0)
        perror("pstrace_enable(invalid)");

    printf("== Testing disable before enable ==\n");
    syscall(__NR_pstrace_disable);
    syscall(__NR_pstrace_disable);  // second disable should be no-op

    return 0;
}
