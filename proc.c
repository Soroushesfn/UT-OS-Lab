#include "types.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "mmu.h"
#include "x86.h"
#include "proc.h"
#include "spinlock.h"
#include "stddef.h"


struct {
  struct spinlock lock;
  struct proc proc[NPROC];
} ptable;

static struct proc *initproc;

int nextpid = 1;
extern void forkret(void);
extern void trapret(void);

extern char *syscall_names[];


static void wakeup1(void *chan);

void
pinit(void)
{
  // part 5
  init_shared_memory();
  initlock(&ptable.lock, "ptable");
}

// Must be called with interrupts disabled
int
cpuid() {
  return mycpu()-cpus;
}

  static char *states[] = {
      [UNUSED] "UNUSED",
      [EMBRYO] "EMBRYO",
      [SLEEPING] "SLEEPING",
      [RUNNABLE] "RUNNABLE",
      [RUNNING] "RUNNING",
      [ZOMBIE] "ZOMBIE"};

  static int columns[] = {16, 6, 11, 8, 12, 13, 15, 17, 9};

// Must be called with interrupts disabled to avoid the caller being
// rescheduled between reading lapicid and running through the loop.
struct cpu*
mycpu(void)
{
  int apicid, i;
  
  if(readeflags()&FL_IF)
    panic("mycpu called with interrupts enabled\n");
  
  apicid = lapicid();
  // APIC IDs are not guaranteed to be contiguous. Maybe we should have
  // a reverse map, or reserve a register to store &cpus[i].
  for (i = 0; i < ncpu; ++i) {
    if (cpus[i].apicid == apicid)
      return &cpus[i];
  }
  panic("unknown apicid\n");
}

// Disable interrupts so that we are not rescheduled
// while reading proc from the cpu structure
struct proc*
myproc(void) {
  struct cpu *c;
  struct proc *p;
  pushcli();
  c = mycpu();
  p = c->proc;
  popcli();
  return p;
}

//PAGEBREAK: 32
// Look in the process table for an UNUSED proc.
// If found, change state to EMBRYO and initialize
// state required to run in the kernel.
// Otherwise return 0.
static struct proc*
allocproc(void)
{
  struct proc *p;
  char *sp;

  acquire(&ptable.lock);

  for(p = ptable.proc; p < &ptable.proc[NPROC]; p++)
    if(p->state == UNUSED)
      goto found;

  release(&ptable.lock);
  return 0;

found:
  p->state = EMBRYO;
  p->pid = nextpid++;

  release(&ptable.lock);

  // Allocate kernel stack.
  if((p->kstack = kalloc()) == 0){
    p->state = UNUSED;
    return 0;
  }
  sp = p->kstack + KSTACKSIZE;

  // Leave room for trap frame.
  sp -= sizeof *p->tf;
  p->tf = (struct trapframe*)sp;

  // Set up new context to start executing at forkret,
  // which returns to trapret.
  sp -= 4;
  *(uint*)sp = (uint)trapret;

  sp -= sizeof *p->context;
  p->context = (struct context*)sp;
  memset(p->context, 0, sizeof *p->context);
  p->context->eip = (uint)forkret;

  for (int i = 0; i < MAX_NUM_OF_SYSCALLS; i++) {
    p->syscalls_data[i].syscall_num = MAX_NUM_OF_SYSCALLS + 1;
    p->syscalls_data[i].count = 0;
  }
  p->syscall_cnt = 0;
  p->timer_count = 0;
  // intialize yield flag
  p->just_yielded = PREV_YIELDED;

  // initialize aging proc
  p->aging_slice = 0;
  p->schedule_data.sjf.confidence = 50;
  p->schedule_data.sjf.burst_time = 2;
  p->consecutive_time= 0;
  p->schedule_data.sjf.arrival_time = ticks;
  p->schedule_data.cur_cpu_time = ticks;
  p->schedule_data.queue = IDLE;

  return p;
}

//PAGEBREAK: 32
// Set up first user process.
void
userinit(void)
{
  struct proc *p;
  extern char _binary_initcode_start[], _binary_initcode_size[];

  p = allocproc();
  
  initproc = p;
  if((p->pgdir = setupkvm()) == 0)
    panic("userinit: out of memory?");
  inituvm(p->pgdir, _binary_initcode_start, (int)_binary_initcode_size);
  p->sz = PGSIZE;
  memset(p->tf, 0, sizeof(*p->tf));
  p->tf->cs = (SEG_UCODE << 3) | DPL_USER;
  p->tf->ds = (SEG_UDATA << 3) | DPL_USER;
  p->tf->es = p->tf->ds;
  p->tf->ss = p->tf->ds;
  p->tf->eflags = FL_IF;
  p->tf->esp = PGSIZE;
  p->tf->eip = 0;  // beginning of initcode.S

  safestrcpy(p->name, "initcode", sizeof(p->name));
  p->cwd = namei("/");

  // this assignment to p->state lets other cores
  // run this process. the acquire forces the above
  // writes to be visible, and the lock is also needed
  // because the assignment might not be atomic.
  acquire(&ptable.lock);

  p->state = RUNNABLE;

  release(&ptable.lock);
  determine_queue(p->pid, IDLE);
}

// Grow current process's memory by n bytes.
// Return 0 on success, -1 on failure.
int
growproc(int n)
{
  uint sz;
  struct proc *curproc = myproc();

  sz = curproc->sz;
  if(n > 0){
    if((sz = allocuvm(curproc->pgdir, sz, sz + n)) == 0)
      return -1;
  } else if(n < 0){
    if((sz = deallocuvm(curproc->pgdir, sz, sz + n)) == 0)
      return -1;
  }
  curproc->sz = sz;
  switchuvm(curproc);
  return 0;
}

// Create a new process copying p as the parent.
// Sets up stack to return as if from system call.
// Caller must set state of returned proc to RUNNABLE.
int
fork(void)
{
  int i, pid;
  struct proc *np;
  struct proc *curproc = myproc();

  // Allocate process.
  if((np = allocproc()) == 0){
    return -1;
  }

  // Copy process state from proc.
  if((np->pgdir = copyuvm(curproc->pgdir, curproc->sz)) == 0){
    kfree(np->kstack);
    np->kstack = 0;
    np->state = UNUSED;
    return -1;
  }
  np->sz = curproc->sz;
  np->parent = curproc;
  *np->tf = *curproc->tf;

  // Clear %eax so that fork returns 0 in the child.
  np->tf->eax = 0;

  for(i = 0; i < NOFILE; i++)
    if(curproc->ofile[i])
      np->ofile[i] = filedup(curproc->ofile[i]);
  np->cwd = idup(curproc->cwd);

  safestrcpy(np->name, curproc->name, sizeof(curproc->name));

  pid = np->pid;

  acquire(&ptable.lock);

  np->state = RUNNABLE;

  acquire(&tickslock);
  np->schedule_data.end_running = ticks;
  np->schedule_data.age_slice = 0;
  np->schedule_data.sjf.arrival_time = ticks;
  release(&tickslock);

  release(&ptable.lock);
  determine_queue(np->pid, IDLE);

  return pid;
}

// Exit the current process.  Does not return.
// An exited process remains in the zombie state
// until its parent calls wait() to find out it exited.
void
exit(void)
{
  struct proc *curproc = myproc();
  struct proc *p;
  int fd;

  if(curproc == initproc)
    panic("init exiting");

  // Close all open files.
  for(fd = 0; fd < NOFILE; fd++){
    if(curproc->ofile[fd]){
      fileclose(curproc->ofile[fd]);
      curproc->ofile[fd] = 0;
    }
  }

  begin_op();
  iput(curproc->cwd);
  end_op();
  curproc->cwd = 0;

  acquire(&ptable.lock);

  // Parent might be sleeping in wait().
  wakeup1(curproc->parent);

  // Pass abandoned children to init.
  for(p = ptable.proc; p < &ptable.proc[NPROC]; p++){
    if(p->parent == curproc){
      p->parent = initproc;
      if(p->state == ZOMBIE)
        wakeup1(initproc);
    }
  }

  // Jump into the scheduler, never to return.
  curproc->state = ZOMBIE;
  sched();
  panic("zombie exit");
}

// Wait for a child process to exit and return its pid.
// Return -1 if this process has no children.
int
wait(void)
{
  struct proc *p;
  int havekids, pid;
  struct proc *curproc = myproc();
  
  acquire(&ptable.lock);
  for(;;){
    // Scan through table looking for exited children.
    havekids = 0;
    for(p = ptable.proc; p < &ptable.proc[NPROC]; p++){
      if(p->parent != curproc)
        continue;
      havekids = 1;
      if(p->state == ZOMBIE){
        // Found one.
        pid = p->pid;
        kfree(p->kstack);
        p->kstack = 0;
        freevm(p->pgdir);
        p->pid = 0;
        p->parent = 0;

        // part 5
        p->shared_mem_addr = 0;
        p->shared_memory_id = 0;

        p->name[0] = 0;
        p->killed = 0;
        p->state = UNUSED;
        release(&ptable.lock);
        return pid;
      }
    }

    // No point waiting if we don't have any children.
    if(!havekids || curproc->killed){
      release(&ptable.lock);
      return -1;
    }

    // Wait for children to exit.  (See wakeup1 call in proc_exit.)
    sleep(curproc, &ptable.lock);  //DOC: wait-sleep
  }
}

struct proc * fcfs(void) {
  struct proc *result = 0;
  struct proc *p;

  for (p = ptable.proc; p < &ptable.proc[NPROC]; p++)
  {
    if (p->state != RUNNABLE || p->schedule_data.queue != FCFS)
      continue;
    if (result != 0)
    {
      if (result->schedule_data.queue_arrival > p->schedule_data.queue_arrival)
        result = p;
    }
    else
      result = p;
  }
  // release(&ptable.lock);
  return result;
}

struct proc* RR(struct proc *lastRR)
{
  struct proc *p = lastRR;

  for (;;)
  {
    p++;
    if (p >= &ptable.proc[NPROC])
      p = ptable.proc;
    if (p->state == RUNNABLE && p->schedule_data.queue == ROUNDROBIN) {
      return p;
    }
    if (p == lastRR) {
      return 0;
    }
  }
}

int rand_confidence() {
    int temp = ticks;
    int seed = temp * 12345; 
    seed ^= (seed << 13);
    seed ^= (seed >> 17);
    seed ^= (seed << 5);
    return seed & 0x7fffffff; 
}

struct proc * sjf_queue(void)
{
  struct proc *p;
  struct proc *sorted_sjf[NPROC];
  int number = 0;

  for (p = ptable.proc; p < &ptable.proc[NPROC]; p++)
  {
    if (p->state == RUNNABLE && p->schedule_data.queue == SJF)
    {
      sorted_sjf[number++] = p;
    }
  }

  if (number == 0) {
    return 0;
  }

  for (int i = 0; i < number - 1; i++)
  {
    for (int j = i + 1; j < number; j++)
    {
      if (sorted_sjf[i]->schedule_data.sjf.burst_time > sorted_sjf[j]->schedule_data.sjf.burst_time)
      {
        struct proc *temp = sorted_sjf[i];
        sorted_sjf[i] = sorted_sjf[j];
        sorted_sjf[j] = temp;
      }
    }
  }

  for (int i = 0; i < number; i++)
  {
    int rand_num = rand_confidence() % 100;
    if (rand_num < sorted_sjf[i]->schedule_data.sjf.confidence)
    {
      return sorted_sjf[i];
    }
  }
  return sorted_sjf[number - 1];
}

// struct proc* get_next_process(struct proc **last_scheduled_RR_ptr, struct cpu* c) 
// {
//   struct proc *p = 0;
//   if (c->current_queue == ROUNDROBIN) {
//     // cprintf("In RR!\n");
//     p = RR(*last_scheduled_RR_ptr);
//     if (p) {
//       *last_scheduled_RR_ptr = p;
//       cprintf("++++ Pid: %d\n", (*last_scheduled_RR_ptr)->pid);
//     }
//     else {
//       c->time_slices[ROUNDROBIN - 1] = 0;
//       c->current_queue = SJF;
//       cprintf("IN SCHEDULER: Queue changed from RR to SJF!\n");
//     }
//   }

//   if (c->current_queue == SJF) {
//     // cprintf("In SJF!\n");
//     p = sjf_queue();
//     if (!p) {
//       c->time_slices[SJF - 1] = 0;
//       c->current_queue = FCFS;
//       cprintf("IN SCHEDULER: Queue changed from SJF to FCFS!\n");
//     }
//   }
  
//   if (c->current_queue == FCFS) {
//     // cprintf("In SJF!\n");
//     p = fcfs();
//     if (!p) {
//       c->time_slices[FCFS - 1] = 0;
//       c->current_queue = ROUNDROBIN;
//       cprintf("IN SCHEDULER: Queue changed from FCFS to RR!\n");
//     }
//   }
//   return p;
// }

//PAGEBREAK: 42
// Per-CPU process scheduler.
// Each CPU calls scheduler() after setting itself up.
// Scheduler never returns.  It loops, doing:
//  - choose a process to run
//  - swtch to start running that process
//  - eventually that process transfers control
//      via swtch back to the scheduler.

void scheduler(void)
{
  struct proc *p;
  struct proc *lastRR = &ptable.proc[NPROC - 1];
  struct cpu *c = mycpu();
  c->proc = 0;

  for (;;)
  {
    // Enable interrupts on this processor.
    sti();

    // Loop over process table looking for process to run.
    acquire(&ptable.lock);
    p = RR(lastRR);

    int duration = (c->cycles_cpu % MAX_TICKS) + 1;
    if (duration <= MAX_RR_TICKS) {
      p = RR(lastRR);
      if(p) {
        lastRR = p;
      }
      else {
        duration = MAX_RR_TICKS + 1; 
      }
    }

    if (duration >= (MAX_RR_TICKS + 1) && duration <= (MAX_RR_TICKS + MAX_SJF_TICKS)) {
      p = sjf_queue();
      if (!p) {
        duration = MAX_RR_TICKS + MAX_SJF_TICKS + 1;
      }
    }

    if (duration >= (MAX_RR_TICKS + MAX_SJF_TICKS + 1)) {
      p = fcfs();
      if (!p) {
        c->cycles_cpu = 0;
        release(&ptable.lock);
        continue;
      }
    }
    c->cycles_cpu = duration - 1;

    // Switch to chosen process.  It is the process's job
    // to release ptable.lock and then reacquire it
    // before jumping back to us.
    if (c->proc)
      c->proc->schedule_data.end_running = ticks;
    c->proc = p;
    switchuvm(p);
    p->state = RUNNING;
    p->schedule_data.cur_cpu_time = ticks;
    p->consecutive_time= 0;
    swtch(&(c->scheduler), p->context);
    switchkvm();

    // Process is done running for now.
    // It should have changed its p->state before coming back.
    c->proc = 0;
    release(&ptable.lock);
  }
}
// void
// scheduler(void)
// {
//   struct proc *p = 0;
//   struct proc *lastRR = &ptable.proc[NPROC - 1];
//   struct cpu *c = mycpu();
//   c->proc = 0;
  
//    for(;;){
//     // Enable interrupts on this processor.
//     sti();    
    
//     acquire(&ptable.lock);
//     // get the next process
//     p = get_next_process(&last_scheduled_RR, c);

//     if (!p) {
//       release(&ptable.lock);
//       continue;
//     }

//     cprintf("in scheduler, pid %d state: %d\n", p->pid, p->state);

//     // Switch to chosen process.  It is the process's job
//     // to release ptable.lock and then reacquire it
//     // before jumping back to us.
//     // store the last run
//     // acquire(&tickslock);
//     // c->proc->schedule_data.end_running = ticks;
//     // release(&tickslock);
//     c->proc = p;
//     switchuvm(p);
//     p->state = RUNNING;

//     p->schedule_data.end_running = ticks;
//     p->schedule_data.age_slice = 0;

//     swtch(&(c->scheduler), p->context);
//     switchkvm();

//     // Process is done running for now.
//     // It should have changed its p->state before coming back.
//     c->proc = 0;
//     release(&ptable.lock); 
// }
// }

int str__cmp(char *first, char *second) {
    if (first == NULL || second == NULL) {
        return 0; 
    }

    int i = 0;
    while (first[i] != '\0' && second[i] != '\0') {
        if (first[i] != second[i]) {
            return 0; 
        }
        i++;
    }

    return first[i] == '\0' && second[i] == '\0';
}

// Enter scheduler.  Must hold only ptable.lock
// and have changed proc->state. Saves and restores
// intena because intena is a property of this
// kernel thread, not this CPU. It should
// be proc->intena and proc->ncli, but that would
// break in the few places where a lock is held but
// there's no process.
void
sched(void)
{
  int intena;
  struct proc *p = myproc();

  if(!holding(&ptable.lock))
    panic("sched ptable.lock");
  if(mycpu()->ncli != 1)
    panic("sched locks");
  if(p->state == RUNNING)
    panic("sched running");
  if(readeflags()&FL_IF)
    panic("sched interruptible");
  intena = mycpu()->intena;
  swtch(&p->context, mycpu()->scheduler);
  mycpu()->intena = intena;
}

// Give up the CPU for one scheduling round.
void
yield(void)
{
  acquire(&ptable.lock);  //DOC: yieldlock
  myproc()->state = RUNNABLE;
  sched();
  release(&ptable.lock);
}

// A fork child's very first scheduling by scheduler()
// will swtch here.  "Return" to user space.
void
forkret(void)
{
  static int first = 1;
  // Still holding ptable.lock from scheduler.
  release(&ptable.lock);

  if (first) {
    // Some initialization functions must be run in the context
    // of a regular process (e.g., they call sleep), and thus cannot
    // be run from main().
    first = 0;
    iinit(ROOTDEV);
    initlog(ROOTDEV);
  }

  // Return to "caller", actually trapret (see allocproc).
}

// Atomically release lock and sleep on chan.
// Reacquires lock when awakened.
void
sleep(void *chan, struct spinlock *lk)
{
  struct proc *p = myproc();
  
  if(p == 0)
    panic("sleep");

  if(lk == 0)
    panic("sleep without lk");

  // Must acquire ptable.lock in order to
  // change p->state and then call sched.
  // Once we hold ptable.lock, we can be
  // guaranteed that we won't miss any wakeup
  // (wakeup runs with ptable.lock locked),
  // so it's okay to release lk.
  if(lk != &ptable.lock){  //DOC: sleeplock0
    acquire(&ptable.lock);  //DOC: sleeplock1
    release(lk);
  }
  // Go to sleep.
  p->chan = chan;
  p->state = SLEEPING;

  sched();

  // Tidy up.
  p->chan = 0;

  // Reacquire original lock.
  if(lk != &ptable.lock){  //DOC: sleeplock2
    release(&ptable.lock);
    acquire(lk);
  }
}

//PAGEBREAK!
// Wake up all processes sleeping on chan.
// The ptable lock must be held.
static void
wakeup1(void *chan)
{
  struct proc *p;

  for(p = ptable.proc; p < &ptable.proc[NPROC]; p++)
    if(p->state == SLEEPING && p->chan == chan)
      p->state = RUNNABLE;
}

// Wake up all processes sleeping on chan.
void
wakeup(void *chan)
{
  acquire(&ptable.lock);
  wakeup1(chan);
  release(&ptable.lock);
}

// Kill the process with the given pid.
// Process won't exit until it returns
// to user space (see trap in trap.c).
int
kill(int pid)
{
  struct proc *p;

  acquire(&ptable.lock);
  for(p = ptable.proc; p < &ptable.proc[NPROC]; p++){
    if(p->pid == pid){
      p->killed = 1;
      // Wake process from sleep if necessary.
      if(p->state == SLEEPING)
        p->state = RUNNABLE;
      release(&ptable.lock);
      return 0;
    }
  }
  release(&ptable.lock);
  return -1;
}

//PAGEBREAK: 36
// Print a process listing to console.  For debugging.
// Runs when user types ^P on console.
// No lock to avoid wedging a stuck machine further.
void
procdump(void)
{
  static char *states[] = {
  [UNUSED]    "unused",
  [EMBRYO]    "embryo",
  [SLEEPING]  "sleep ",
  [RUNNABLE]  "runble",
  [RUNNING]   "run   ",
  [ZOMBIE]    "zombie"
  };
  int i;
  struct proc *p;
  char *state;
  uint pc[10];

  for(p = ptable.proc; p < &ptable.proc[NPROC]; p++){
    if(p->state == UNUSED)
      continue;
    if(p->state >= 0 && p->state < NELEM(states) && states[p->state])
      state = states[p->state];
    else
      state = "???";
    cprintf("%d %s %s", p->pid, state, p->name);
    if(p->state == SLEEPING){
      getcallerpcs((uint*)p->context->ebp+2, pc);
      for(i=0; i<10 && pc[i] != 0; i++)
        cprintf(" %p", pc[i]);
    }
    cprintf("\n");
  }
}

int
create_palindrome(int inp)
{
  int temp = inp;
  int digit = 0;
  while (temp >= 1){
    digit++;
    temp/=10;
  }
  int temp_2 = inp;
  for (int i = 0;i<digit;i++){
    inp*=10;
  }
  while (digit>0){
    int rem = temp_2%10;
    int a = digit-1;
    while(a>0){
      rem*=10;
      a--;
    }
    inp+=rem;
    digit--;
    temp_2/=10;
  }
  return inp;
}

int sort_syscalls(int pid) {
  struct proc *p;

  // Locate the process with the specified PID
  for (p = ptable.proc; p < &ptable.proc[NPROC]; p++) {
    if (p->pid == pid) {
      // Sort the system calls by syscall number
      for (int i = 0; i < p->syscall_cnt - 1; i++) {
        for (int j = 0; j < p->syscall_cnt - i - 1; j++) {
          if (p->syscalls_data[j].syscall_num > p->syscalls_data[j + 1].syscall_num) {
            struct syscall_info temp = p->syscalls_data[j];
            p->syscalls_data[j] = p->syscalls_data[j + 1];
            p->syscalls_data[j + 1] = temp;
          }
        }
      }

      // check if any system calls exists
      if (!p->syscall_cnt) {
        cprintf("No system call exists in this process!\n");
        return 0;
      }

      // Print sorted system calls with names
      cprintf("Sorted system calls for process %d:\n", pid);
      for (int i = 0; i < p->syscall_cnt; i++) {
        int syscall_num = p->syscalls_data[i].syscall_num;
        char *syscall_name = syscall_names[syscall_num];
        if (syscall_name) {
          cprintf("System call number: %d, name: %s, count: %d\n", syscall_num, syscall_name, p->syscalls_data[i].count);
        } 
        else {
          cprintf("System call number: %d, name: unknown\n", syscall_num);
        }
      }
      return 0;
    }
  }
  return -1;  // PID not found
}

struct proc* get_process_by_pid(int pid) {
    struct proc *p;
    // lock the process table
    acquire(&ptable.lock);
    for (p = ptable.proc; p < &ptable.proc[NPROC]; p++) {
        if (p->pid == pid) {
            release(&ptable.lock);
            return p;  // Return the process if found
        }
    }

    release(&ptable.lock);
    // Return null if no process with the given PID exists
    return 0;
}

int find_most_frequent_syscall(struct proc *p) {
  // check if any system call has been clled
  int syscall_exists = 0;
  for (int i = 0; i <= MAX_NUM_OF_SYSCALLS; i++) {
    if (p->syscalls_data[i].count != 0)
      syscall_exists = 1;
  }
  if (!syscall_exists) {
    cprintf("No system call has been called in this process!\n");
    return -1;
  }

  // find the maximum number of calls
  int max = p->syscalls_data[0].count;
  for (int i = 1; i <= MAX_NUM_OF_SYSCALLS; i++) {
    if (p->syscalls_data[i].count > max) {
      max = p->syscalls_data[i].count;
    }
  }

  // print the system calls with maximum number of calls
  cprintf("Maximum number of system calls of process %d is: %d\n", p->pid, max);
  cprintf("System calls with the maximum number of calls:\n");
  int max_syscall = 0;
  for (int i = 0; i <= MAX_NUM_OF_SYSCALLS; i++) {
    if (p->syscalls_data[i].count == max) {
      cprintf("- %s\n", syscall_names[p->syscalls_data[i].syscall_num]);
      max_syscall = p->syscalls_data[i].syscall_num;
    }
  }
  return max_syscall;
}

// start of part 4
int list_processes() {
  struct proc *p;
  int proc_exists = 0;
  acquire(&ptable.lock);
    for (p = ptable.proc; p < &ptable.proc[NPROC]; p++) {
      if (p->state != UNUSED) {
        cprintf("-> Process name: %s, id: %d, Number of System calls called: %d\n", p->name, p->pid, p->syscall_cnt);
        proc_exists = 1;
      }
    }
  release(&ptable.lock);

    // check if any processes exists
    if (proc_exists)
      return 0;
    else {
      cprintf("No Processes exist!\n");
      return -1;
    }
}
// end of part 4

int determine_queue(int pid, int cur_queue)
{
  struct proc *p;
  int prev = -1;

  if (cur_queue == IDLE)
  {
    if (pid == 1 || pid == 2)
      cur_queue = ROUNDROBIN;

    else if (pid > 2)
      cur_queue = FCFS;

    else
      return -1;
  }

  acquire(&ptable.lock);
  for (p = ptable.proc; p < &ptable.proc[NPROC]; p++)
  {
    if (p->pid == pid)
    {
      prev = p->schedule_data.queue;

      if (str__cmp(p->name, SHELL) || str__cmp(p->name, INIT))
        p->schedule_data.queue = ROUNDROBIN;

      else
        p->schedule_data.queue = cur_queue;

      p->schedule_data.queue_arrival = ticks;
    }
  }
  release(&ptable.lock);

  return prev;
}

void do_aging(int cur_time)
{
  struct proc *p;
  acquire(&ptable.lock);
  for (p = ptable.proc; p < &ptable.proc[NPROC]; p++)
  {
    if (p->state == RUNNABLE && p->schedule_data.queue != ROUNDROBIN)
    {
      if (cur_time - p->schedule_data.end_running > AGING_COUNT)
      {
        if (p->schedule_data.queue == FCFS) {
            release(&ptable.lock);
            determine_queue(p->pid, SJF);
            cprintf("Aging : Pid %d Changed from FCFS to SJF\n", p->pid);
            p->schedule_data.end_running = ticks;
            acquire(&ptable.lock);
        }
        else {
          release(&ptable.lock);
          determine_queue(p->pid, ROUNDROBIN);
          cprintf("Aging : Pid %d Changed from SJF to RR\n", p->pid);
          p->schedule_data.end_running = ticks;
          acquire(&ptable.lock);

        }
      }
    }
  }
  release(&ptable.lock);
}

int sjf_config(int pid, int burst_time, int confidence)
{
  struct proc *p;

  acquire(&ptable.lock);
  for (p = ptable.proc; p < &ptable.proc[NPROC]; p++)
  {
    if (p->pid == pid)
    {
      p->schedule_data.sjf.burst_time = burst_time;
      p->schedule_data.sjf.confidence = confidence;
      release(&ptable.lock);
      return 0;
    }
  }
  release(&ptable.lock);
  return -1;
}

void print_table()
{
    cprintf("name            pid   state      queue   wait time   confidence   burst time     consecutive run  arrival\n"
          "------------------------------------------------------------------------------------------------------\n");
  struct proc *p;
  for (p = ptable.proc; p < &ptable.proc[NPROC]; p++)
  {
    if (p->state == UNUSED)
      continue;

    const char *state;
    if (p->state >= 0 && p->state < NELEM(states) && states[p->state])
      state = states[p->state];
    else
      state = "";

    cprintf("%s", p->name);
    print_spaces(columns[0] - strlen(p->name));

    cprintf("%d", p->pid);
    print_spaces(columns[1] - count_digits(p->pid));

    cprintf("%s", state);
    print_spaces(columns[2] - strlen(state));

    cprintf("%d", p->schedule_data.queue);
    print_spaces(columns[3] - count_digits(p->schedule_data.queue));

    int wait_time = 0;
    if (p->state == RUNNABLE) {
      wait_time = ticks - p->schedule_data.end_running;
    }
    cprintf("%d", (int)(wait_time));
    print_spaces(columns[4] - count_digits((int)(wait_time)));

    cprintf("%d", (int)p->schedule_data.sjf.confidence);
    print_spaces(columns[5] - count_digits((int)p->schedule_data.sjf.confidence));
    
    cprintf("%d", (int)p->schedule_data.sjf.burst_time);
    print_spaces(columns[6] - count_digits((int)p->schedule_data.sjf.burst_time));

    cprintf("%d", (int)p->consecutive_time);
    print_spaces(columns[7] - count_digits((int)p->consecutive_time));

    cprintf("%d", p->schedule_data.sjf.arrival_time);
    print_spaces(columns[8] - count_digits(p->schedule_data.sjf.arrival_time));

    cprintf("\n");
  }
}