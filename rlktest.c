#include "types.h"
#include "stat.h"
#include "user.h"

int main() {
    int val = 10;

    // create a child process
    // int pid = fork();
    
    // call rlk syscall
    test_reentrant(val);
};