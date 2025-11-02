#include "types.h"
#include "stat.h"
#include "user.h"

int
main(int argc, char *argv[])
{
    if(argc != 3){
        printf(2, "Arguments not correctly passed.\n");
        exit();
    }
    if(move_file(argv[1], argv[2]) < 0){
        printf(2, "Failed to move file\n");
    } else {
        printf(1, "Successfully moved file %s from current directory to %s\n",argv[1], argv[2]);
    }
    exit();
}
