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
            "movl %%ecx, %0;" // store ecx into saved_ecx
            "movl %1, %%ecx;" // store n into ecx
            : "=r" (saved_ecx) // output : %0 refers to saved_ecx
            : "r" (n) // input : %1 refers to n
        );
        int res = create_palindrome(n);
        printf(1, "User : create_palindrome() function is called\n");
        printf(1, "Palindrome value for %d is %d\n", n,res);
        asm("movl %0, %%ecx" // move the last stored information back to ecx
        :
        : "r"(saved_ecx)); 
        exit();
    }
}