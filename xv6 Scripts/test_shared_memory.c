#include "types.h"
#include "user.h"
#include "x86.h"

#define CHILD_NUM 12

void acquire_lock(volatile uint *lock) {
    while (xchg(lock, 1) != 0)
        ;
}

void release_lock(volatile uint *lock) {
    xchg(lock, 0);
}

int main() {
    char* shared_mem = open_shared_memory(1);
    if (shared_mem == 0) {
        printf(1, "Error: open_shared_memory failed\n");
        exit();
    }

    volatile uint* lock = (volatile uint*)shared_mem;

    int* value = (int*)(shared_mem + sizeof(uint));
    *value = 1;
    *lock = 0;

    for (int i = 1; i <= CHILD_NUM; i++) {
        int pid = fork();
        if (pid < 0) {
            printf(1, "Error: fork failed\n");
            exit();
        } 
        else if (pid == 0) {
            char* shared_mem = open_shared_memory(1);
            if (shared_mem == 0) {
                printf(1, "Error: open_shared_memory failed\n");
                exit();
            }
            int* value = (int*)(shared_mem + sizeof(uint));
            // acquire_lock(lock);
            *value *= i;
            printf(1, "Child %d: Factorial = %d\n", i, *value);
            // release_lock(lock);

            close_shared_memory(1);
            exit();
        }
    }

    for (int i = 0; i < CHILD_NUM; i++) {
        wait();
    }

    printf(1, "Parent: Factorial of %d = %d\n", CHILD_NUM, *value);

    close_shared_memory(1);

    exit();
    return 0;
}
