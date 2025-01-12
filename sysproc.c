#include "types.h"
#include "x86.h"
#include "defs.h"
#include "date.h"
#include "param.h"
#include "memlayout.h"
#include "mmu.h"
#include "proc.h"

int
sys_fork(void)
{
  return fork();
}

int
sys_exit(void)
{
  exit();
  return 0;  // not reached
}

int
sys_wait(void)
{
  return wait();
}

int
sys_kill(void)
{
  int pid;

  if(argint(0, &pid) < 0)
    return -1;
  return kill(pid);
}

int
sys_getpid(void)
{
  return myproc()->pid;
}

int
sys_sbrk(void)
{
  int addr;
  int n;

  if(argint(0, &n) < 0)
    return -1;
  addr = myproc()->sz;
  if(growproc(n) < 0)
    return -1;
  return addr;
}

int
sys_sleep(void)
{
  int n;
  uint ticks0;

  if(argint(0, &n) < 0)
    return -1;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(myproc()->killed){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}

// return how many clock tick interrupts have occurred
// since start.
int
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

int
sys_create_palindrome(void)
{
  int num = myproc()->tf->ecx;
  int res = 0; 
  cprintf("Kernel: create_palindrome() function is called\n");
  res = create_palindrome(num);
  cprintf("Palindrome value for %d is %d\n", num,res);
  return res;
}

extern struct proc* get_process_by_pid(int pid);
int find_most_frequent_syscall(struct proc *p);
int list_processes(void);

int 
sys_get_most_invoked_syscall(void)
{
  // get input argument
  int pid;
  if(argint(0, &pid) < 0) {
    cprintf("Kernel: Invalid Input detected while getting the most invoked syscalls!\n");
    return -1;
  }
  
  struct proc *p = get_process_by_pid(pid);
  if (!p) {
    cprintf("Process does not exist!\n");
    return -1;
  }

  int max_calls = find_most_frequent_syscall(p);
  return max_calls;
}

int 
sys_sort_syscalls(void) {
  int pid;

  // Retrieve the pid argument from the kernel stack
  if (argint(0, &pid) < 0) {
      return -1;
  }

  // Call the actual implementation in proc.c
  return sort_syscalls(pid);
}

// start of part 4
int
sys_list_all_processes(void) {
  int stat = list_processes();
  return stat;
}
// end of part 4

int
sys_change_scheduling_queue(void)
{
  int queue_number, pid;
  if(argint(0, &pid) < 0 || argint(1, &queue_number) < 0)
    return -1;
  if(queue_number < ROUNDROBIN || queue_number > FCFS)
    return -1;
  return determine_queue(pid, queue_number);
}

void sys_print_table(void) {
  print_table();
}

int
sys_sjf_config(void)
{
  int pid, burst_time, confidence;
  if(argint(0, &pid) < 0 ||
     argint(1, &burst_time) < 0 ||
     argint(2, &confidence) < 0){
    return -1;
  }

  return sjf_config(pid, burst_time, confidence);
}

int sys_get_syscall_counter(void)
{
  return get_syscall_counter();
}

int sys_test_reentrant(void)
{
  int val;
  // get arguments
  if(argint(0, &val) < 0)
    return -1;

  // call the test function
  int stat = test_reentrant_func(val);
  return stat;
}

// part 5
char* sys_open_shared_memory(void) {
  int id;
  if (argint(0, &id) < 0)
    return 0;
  return open_shared_memory(id);
}

// wrapper for closing shared memory
void sys_close_shared_memory(void) {
  int id;
  if (argint(0, &id) < 0)
    return;
  close_shared_memory(id);
}