// testsort.c

#include "types.h"
#include "stat.h"
#include "user.h"

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf(1, "Usage: testsort <pid>\n");
        exit();
    }

    int pid = atoi(argv[1]);
    if (sort_syscalls(pid) < 0) {
        printf(1, "Process with PID %d not found.\n", pid);
    } else {
        printf(1, "System calls for PID %d sorted successfully.\n", pid);
    }
    exit();
}