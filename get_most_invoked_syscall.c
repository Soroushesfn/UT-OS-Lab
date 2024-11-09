#include "types.h"
#include "stat.h"
#include "user.h"

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf(1, "Arguments not correctly passed!\n");
        exit();
    }

    int pid = atoi(argv[1]);
    
    // Call the new system call and store the result
    int most_called_syscall = get_most_invoked_syscall(pid);
    
    if (most_called_syscall == -1)
        printf(1, "Error: Could not retrieve the most used system call for process %d\n", pid);

    exit();
}
