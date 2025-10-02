#include <unistd.h>
#include <stdio.h>

int main() {
    printf("Running\n");

    for (int i = 0; i < 10; i++) {
        printf("sleeping\n");
        sleep(1);
        printf("awake!\n");
    }

    printf("stopping\n");

    printf("Done\n");

    return 0;
}
