#include "types.h"
#include "stat.h"
#include "user.h"
#define CHILD_NUM 3

int main() {
    int val = 10;

    // create a child process
    for (int i = 0; i < CHILD_NUM; i++) {    
        int pid = fork();
        
        // child
        if (!pid) {
            // call rlk syscall
            test_reentrant(val);
            exit();
        }
    }

    for (int i = 0; i < CHILD_NUM; i++)
        wait();
    
    exit();
};