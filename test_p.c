#include "types.h"
#include "user.h"

int main()
{
    for (int i = 0; i < 5; ++i)
    {
        int pid = fork();
        if (pid == 0)
        {
        for (int j = 0; j < 1000; j++)
        {
            for (int z = 0; z < 1000; z++)
            {
                // printf(1, "At test, Pid: %d\n", getpid()); 
                getpid();
            }
        }
            exit();
        }
        // else {
            // printf(1, "## Pid %d created! ##\n", i + 1);
        // }
    }
    for (int i = 0; i < 5; i++)
        wait();
    exit();
}
