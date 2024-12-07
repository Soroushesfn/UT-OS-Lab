#include "types.h"
#include "user.h"

int main()
{
    for (int i = 0; i < 5; ++i)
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
    // print_processes_info();
    for (int i = 0; i < 5; i++)
        wait();
    exit();
}
