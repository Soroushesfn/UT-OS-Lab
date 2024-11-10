#include "types.h"
#include "stat.h"
#include "user.h"

int main(int argc, char* argv[]){
    if (argc!=2){
        printf(2, "Arguments not correctly passed.\n");
        exit();
    }
    else{
        int saved_ecx;
        int n = atoi(argv[1]);
        asm volatile(
            "movl %%ecx, %0;" 
            "movl %1, %%ecx;" 
            : "=r" (saved_ecx)
            : "r" (n) 
        );
        create_palindrome();
        asm("movl %0, %%ecx" 
        :
        : "r"(saved_ecx)); 
        exit();
    }
}
