#include "types.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "mmu.h"
#include "proc.h"
#include "x86.h"
#include "syscall.h"
#include "spinlock.h"

// User code makes a system call with INT T_SYSCALL.
// System call number in %eax.
// Arguments on the stack, from the user call to the C
// library system call function. The saved user %esp points
// to a saved program counter, and then the first argument.

// Fetch the int at addr from the current process.
int
fetchint(uint addr, int *ip)
{
  struct proc *curproc = myproc();

  if(addr >= curproc->sz || addr+4 > curproc->sz)
    return -1;
  *ip = *(int*)(addr);
  return 0;
}

// Fetch the nul-terminated string at addr from the current process.
// Doesn't actually copy the string - just sets *pp to point at it.
// Returns length of string, not including nul.
int
fetchstr(uint addr, char **pp)
{
  char *s, *ep;
  struct proc *curproc = myproc();

  if(addr >= curproc->sz)
    return -1;
  *pp = (char*)addr;
  ep = (char*)curproc->sz;
  for(s = *pp; s < ep; s++){
    if(*s == 0)
      return s - *pp;
  }
  return -1;
}

// Fetch the nth 32-bit system call argument.
int
argint(int n, int *ip)
{
  return fetchint((myproc()->tf->esp) + 4 + 4*n, ip);
}

// Fetch the nth word-sized system call argument as a pointer
// to a block of memory of size bytes.  Check that the pointer
// lies within the process address space.
int
argptr(int n, char **pp, int size)
{
  int i;
  struct proc *curproc = myproc();
 
  if(argint(n, &i) < 0)
    return -1;
  if(size < 0 || (uint)i >= curproc->sz || (uint)i+size > curproc->sz)
    return -1;
  *pp = (char*)i;
  return 0;
}

// Fetch the nth word-sized system call argument as a string pointer.
// Check that the pointer is valid and the string is nul-terminated.
// (There is no shared writable memory, so the string can't change
// between this check and being used by the kernel.)
int
argstr(int n, char **pp)
{
  int addr;
  if(argint(n, &addr) < 0)
    return -1;
  return fetchstr(addr, pp);
}

extern int sys_chdir(void);
extern int sys_close(void);
extern int sys_dup(void);
extern int sys_exec(void);
extern int sys_exit(void);
extern int sys_fork(void);
extern int sys_fstat(void);
extern int sys_getpid(void);
extern int sys_kill(void);
extern int sys_link(void);
extern int sys_mkdir(void);
extern int sys_mknod(void);
extern int sys_open(void);
extern int sys_pipe(void);
extern int sys_read(void);
extern int sys_sbrk(void);
extern int sys_sleep(void);
extern int sys_unlink(void);
extern int sys_wait(void);
extern int sys_write(void);
extern int sys_uptime(void);
extern int sys_create_palindrome(void);
extern int sys_move_file(void);
extern int sys_get_most_invoked_syscall(void);
extern int sys_sort_syscalls(void);
extern int sys_list_all_processes(void);
extern int sys_change_scheduling_queue(void);
extern int sys_print_table(void);
extern int sys_sjf_config(void);
extern int sys_get_syscall_counter(void);
extern int sys_test_reentrant(void);

// part 5
extern int sys_open_shared_memory(void);
// syscall to close shared memory
extern int sys_close_shared_memory(void);

// start of part 3 code
// Add system call names
char *syscall_names[] = {
    [SYS_fork]     "fork",
    [SYS_exit]     "exit",
    [SYS_wait]     "wait",
    [SYS_pipe]     "pipe",
    [SYS_read]     "read",
    [SYS_kill]     "kill",
    [SYS_exec]     "exec",
    [SYS_fstat]    "fstat",
    [SYS_chdir]    "chdir",
    [SYS_dup]      "dup",
    [SYS_getpid]   "getpid",
    [SYS_sbrk]     "sbrk",
    [SYS_sleep]    "sleep",
    [SYS_uptime]   "uptime",
    [SYS_open]     "open",
    [SYS_write]    "write",
    [SYS_mknod]    "mknod",
    [SYS_unlink]   "unlink",
    [SYS_link]     "link",
    [SYS_mkdir]    "mkdir",
    [SYS_close]    "close",
    [SYS_create_palindrome] "palindrome",
    [SYS_move_file] "move_file",
    [SYS_sort_syscalls] "sort_syscalls",
    [SYS_get_most_invoked_syscall] "get_most_invoked_syscall",
    [SYS_list_all_processes] "list_all_processes",
};
// end of part 3 code

static int (*syscalls[])(void) = {
[SYS_fork]    sys_fork,
[SYS_exit]    sys_exit,
[SYS_wait]    sys_wait,
[SYS_pipe]    sys_pipe,
[SYS_read]    sys_read,
[SYS_kill]    sys_kill,
[SYS_exec]    sys_exec,
[SYS_fstat]   sys_fstat,
[SYS_chdir]   sys_chdir,
[SYS_dup]     sys_dup,
[SYS_getpid]  sys_getpid,
[SYS_sbrk]    sys_sbrk,
[SYS_sleep]   sys_sleep,
[SYS_uptime]  sys_uptime,
[SYS_open]    sys_open,
[SYS_write]   sys_write,
[SYS_mknod]   sys_mknod,
[SYS_unlink]  sys_unlink,
[SYS_link]    sys_link,
[SYS_mkdir]   sys_mkdir,
[SYS_close]   sys_close,
[SYS_create_palindrome] sys_create_palindrome,
[SYS_move_file] sys_move_file,
[SYS_sort_syscalls] sys_sort_syscalls,
[SYS_get_most_invoked_syscall] sys_get_most_invoked_syscall,
[SYS_list_all_processes] sys_list_all_processes,
[SYS_change_scheduling_queue]   sys_change_scheduling_queue,
[SYS_print_table] sys_print_table,
[SYS_sjf_config] sys_sjf_config,
[SYS_get_syscall_counter] sys_get_syscall_counter,
[SYS_test_reentrant] sys_test_reentrant,
// part 5
[SYS_open_shared_memory] sys_open_shared_memory,
// syscall to close shared memory
[SYS_close_shared_memory] sys_close_shared_memory,
};

struct {
  struct spinlock lock;
  int counter;
} shared_syscall_counter;

void shared_syscall_counter_init(void)
{
  initlock(&shared_syscall_counter.lock, "shared_syscall");
  shared_syscall_counter.counter = 0;
}

int get_syscall_counter(void)
{
  int total_count = 0;
  for (int i = 0; i < ncpu; i++) 
  {
    total_count += cpus[i].syscall_counter;
  }
  cprintf("Total system call count: %d\n", total_count);
  cprintf("Shared system call count: %d\n", shared_syscall_counter.counter);
  return total_count;
}

int increase_syscall_counter(int num, int counter) {
  if (num == SYS_open)
  {
    counter += 3;
  }
  else if (num == SYS_write)
  {
    counter += 2;
  }
  else
  {
    counter++;
  }
  return counter;
}

void
syscall(void)
{
  int num;
  struct proc *curproc = myproc();
  num = curproc->tf->eax;
  int found_flag = 0;
  pushcli();
  __sync_synchronize();
  mycpu()->syscall_counter = increase_syscall_counter(num, mycpu()->syscall_counter);
  popcli();

  acquire(&shared_syscall_counter.lock);
  shared_syscall_counter.counter = increase_syscall_counter(num, shared_syscall_counter.counter);
  release(&shared_syscall_counter.lock);

  if(num > 0 && num < NELEM(syscalls) && syscalls[num]) {
    if (curproc->syscall_cnt < MAX_NUM_OF_SYSCALLS) {
      for (int i = 0; i <  MAX_NUM_OF_SYSCALLS; i++) {
        if (curproc->syscalls_data[i].syscall_num == num) {
          curproc->syscalls_data[i].count++;
          found_flag = 1;
          break;
        }
      }
      if (found_flag == 0) {
        for (int i = 0; i < MAX_NUM_OF_SYSCALLS; i++) {
          if (curproc->syscalls_data[i].syscall_num == MAX_NUM_OF_SYSCALLS + 1) {
            curproc->syscalls_data[i].syscall_num = num;
            curproc->syscalls_data[i].count = 1;
            curproc->syscall_cnt++;
            break;
          }
        }
      }
    }

    curproc->tf->eax = syscalls[num]();
  } else {
    cprintf("%d %s: unknown sys call %d\n",
            curproc->pid, curproc->name, num);
    curproc->tf->eax = -1;
  }
}

// reentrant lock structure
struct reentrantlock {
  struct spinlock lock;
  struct proc *owner;
  int recursion;
} rlk;

// Reentrant lock functions
void initreentrantlock(char *name) {
  initlock(&(rlk.lock), name);
  rlk.owner = 0;
  rlk.recursion = 0;
}

void acquirereentrant() {
  struct proc* proc = myproc();

  // check if the owner has called
  if (proc == rlk.owner) {
    rlk.recursion++;
    return;
  }
  acquire(&(rlk.lock));
  rlk.owner = proc;
  rlk.recursion = 1;
}

void releasereentrantlock() {
  struct proc* proc = myproc();

  // check if the owner has called
  if (proc == rlk.owner) {
    rlk.recursion--;
    if (rlk.recursion > 0)
      return;
    release(&(rlk.lock));
  }
  else
    panic("Try to release Reentrant lock by NOT the owner!\n");
}

// function to test reentrant lock
int test_reentrant_func(int n) {
    // end condition
    if (!n)
        return 0;

    // aquire lock
    acquirereentrant();  
    
    // recursive call and print value
    test_reentrant_func(--n);
    
    // print value with pid
    cprintf("Pid: %d, Value: %d\n", myproc()->pid, n);

    // release lock
    releasereentrantlock();

    return 0;
}