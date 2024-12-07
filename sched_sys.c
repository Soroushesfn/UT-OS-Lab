#include "types.h"
#include "user.h"


void print_info()
{
    print_processes_info();
}

void set_queue(int pid, int new_queue)
{
    if (pid < 1)
    {
        printf(1, "Invalid pid!\n");
        return;
    }
    if (new_queue < 1 || new_queue > 3)
    {
        printf(1, "Invalid queue!\n");
        return;
    }
    int res = change_scheduling_queue(pid, new_queue);
    if (res < 0)
        printf(1, "Error changing queue!\n");
    else
        printf(1, "Queue changed successfully!\n");
}


void config_sjf(int pid, int burst_time, int confidence)
{
    if (burst_time < 0)
    {
        printf(1, "Invalid burst time!\n");
        return;
    }

    if (confidence < 0)
    {
        printf(1, "Invalid confidence!\n");
        return;
    }

    int res;
    if (pid < 1)
    {
        printf(1, "Invalid pid!\n");
        return;
    }

    else
        res = set_sjf_params(pid, burst_time, confidence);
    
    if (res < 0)
        printf(1, "Error setting SJF params!\n");
    else
        printf(1, "SJF params has been set successfully!\n");
}

int main(int argc, char *argv[])
{
    if (argc < 2)
        exit();

    if(!strcmp(argv[1], "info"))
        print_info();

    else if (!strcmp(argv[1], "set_queue"))
    {
        if (argc < 4)
            exit();
        // <pid> <new_queue_num>
        set_queue(atoi(argv[2]), atoi(argv[3]));
    }

    else if (!strcmp(argv[1], "set_sjf_param"))
    {
        if (argc < 5)
            exit();
        // <pid> <burst_time> <confidence>
        config_sjf(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]));
    }
    exit();
}
