#include "syscall.h"
#include "traps.h"

#define SYSCALL(name) \
  .globl name; \
  name: \
    movl $SYS_ ## name, %eax; \
    int $T_SYSCALL; \
    ret

SYSCALL(fork)
SYSCALL(exit)
SYSCALL(wait)
SYSCALL(pipe)
SYSCALL(read)
SYSCALL(write)
SYSCALL(close)
SYSCALL(kill)
SYSCALL(exec)
SYSCALL(open)
SYSCALL(mknod)
SYSCALL(unlink)
SYSCALL(fstat)
SYSCALL(link)
SYSCALL(mkdir)
SYSCALL(chdir)
SYSCALL(dup)
SYSCALL(getpid)
SYSCALL(sbrk)
SYSCALL(sleep)
SYSCALL(uptime)
SYSCALL(create_palindrome)
SYSCALL(move_file)
SYSCALL(get_most_invoked_syscall)
SYSCALL(sort_syscalls)
SYSCALL(list_all_processes)
SYSCALL(change_scheduling_queue)
SYSCALL(sjf_config)
SYSCALL(print_table)
SYSCALL(get_syscall_counter)
SYSCALL(test_reentrant)
// part 5
SYSCALL(open_shared_memory)
// for closing shared memory
SYSCALL(close_shared_memory)