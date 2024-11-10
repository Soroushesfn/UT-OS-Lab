#include "types.h"
#include "stat.h"
#include "user.h"

int main(int argc, char *argv[]) 
{
    if (argc != 1) {
        printf(1, "Arguments not correctly passed!\n");
        exit();
    }

    int stat = list_all_processes();

    if (stat == -1) {
        printf(1, "Error: Could not list all the processes!\n");
    }

    exit();
}