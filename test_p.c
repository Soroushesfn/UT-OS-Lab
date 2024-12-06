#include "types.h"
#include "user.h"

#define NUM_FORKS 5

int main()
{
    for (int i = 0; i < NUM_FORKS; ++i)
    {
        int pid = fork();
        if (pid == 0)
        {
        for (int j = 0; j < 1000; ++j)
        {
            for (long k = 0; k < 1000; ++k)
            {
                getpid(); 
            }
        }
            exit();
        }
    }
    for (int i = 0; i < 5; i++)
        wait();
    exit();
}