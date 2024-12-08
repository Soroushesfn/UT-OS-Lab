#include "types.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "mmu.h"
#include "proc.h"
#include "x86.h"
#include "traps.h"
#include "spinlock.h"

// declare ptable
extern struct {
    struct spinlock lock;
    struct proc proc[NPROC];
} ptable;

// Interrupt descriptor table (shared by all CPUs).
struct gatedesc idt[256];
extern uint vectors[];  // in vectors.S: array of 256 entry pointers
struct spinlock tickslock;
uint ticks;

void
tvinit(void)
{
  int i;

  for(i = 0; i < 256; i++)
    SETGATE(idt[i], 0, SEG_KCODE<<3, vectors[i], 0);
  SETGATE(idt[T_SYSCALL], 1, SEG_KCODE<<3, vectors[T_SYSCALL], DPL_USER);

  initlock(&tickslock, "time");
}

void
idtinit(void)
{
  lidt(idt, sizeof(idt));
}

// new function
// int report_running_pid() {
//   acquire(&ptable.lock);
//   struct proc *p;
//   for (p = ptable.proc; p < &ptable.proc[NPROC]; p++) {
//     if (p->state == RUNNING) {
//       cprintf("Running: Pid %d, Name: %s in Queue: %d\n", p->pid, p->name, p->schedule_data.queue);
//       release(&ptable.lock);
//       return p->pid;
//     }
//   }
//   release(&ptable.lock);
//   return -1;
// }
// end of new function

// new function
void add_procs_cycle_count() {
  acquire(&ptable.lock);
  struct proc *p;
  for (p = ptable.proc; p < &ptable.proc[NPROC]; p++) {
    if (p->state == RUNNABLE && p->schedule_data.queue != ROUNDROBIN) {
      p->schedule_data.age_slice++;
      // cprintf("Pid %d with cycle count: %d in Queue: %d\n", p->pid, p->schedule_data.age_slice, p->schedule_data.queue);
    }
  }
  release(&ptable.lock);
}
// end of function

// function to determine queue
// void handle_queue() {
//   struct cpu *c = mycpu();  
//   // round robin queue
//   if (c->current_queue == ROUNDROBIN) {
//     c->time_slices[ROUNDROBIN - 1]++;
//     // check if slicing is needed
//     if (c->time_slices[ROUNDROBIN - 1] >= MAX_RR_TICKS) {
//       c->time_slices[ROUNDROBIN - 1] = 0;
//       c->current_queue = SJF;
//       if (myproc() && myproc()->state == RUNNING) {
//         // yield the current process
//         yield();
//         cprintf("----|> Yielded Pid %d!\n", myproc()->pid);
//       }
//       cprintf("####### Time Slicing: Changed queue from RR to SJF! ###############\n");
//     }
//   }
//   // SJF
//   if (c->current_queue == SJF) {
//     c->time_slices[SJF - 1]++;
//     // check if slicing is needed
//     if (c->time_slices[SJF - 1] >= MAX_SJF_TICKS) {
//       c->time_slices[SJF - 1] = 0;
//       c->current_queue = FCFS;
//       if (myproc() && myproc()->state == RUNNING) {
//         // yield the current process
//         yield();
//         cprintf("----|> Yielded Pid %d!\n", myproc()->pid);
//       }
//       cprintf("####### Time Slicing: Changed queue from SJF to FCFS! ###############\n");
//     }
//   }

//   // FCFS
//   if (c->current_queue == FCFS) {
//     c->time_slices[FCFS - 1]++;
//     // check if slicing is needed
//     if (c->time_slices[FCFS - 1] >= MAX_FCFS_TICKS) {
//       c->time_slices[FCFS - 1] = 0;
//       c->current_queue = ROUNDROBIN;
//       if (myproc() && myproc()->state == RUNNING) {
//         // yield the current process
//         yield();
//         cprintf("----|> Yielded Pid %d!\n", myproc()->pid);
//       }
//       cprintf("####### Time Slicing: Changed queue from FCFS to RR! ###############\n");
//     }
//   }
// }

//PAGEBREAK: 41
void
trap(struct trapframe *tf)
{
  if(tf->trapno == T_SYSCALL){
    if(myproc()->killed)
      exit();
    myproc()->tf = tf;
    syscall();
    if(myproc()->killed)
      exit();
    return;
  }

  int start_timer;
  switch(tf->trapno){
  case T_IRQ0 + IRQ_TIMER:
    if(cpuid() == 0){
      acquire(&tickslock);
      ticks++;
      // cprintf("*&*&*&*&*&*&* TICK JUST TOGGLED! Tick Val: %d\n", ticks);
      start_timer = ticks;
      wakeup(&ticks);
      release(&tickslock);
      
      // add an aging slice to the processes
      // add_procs_cycle_count();
      
      // apply aging
      do_aging(start_timer);

      // apply time-slicing
      // handle_queue();

      // report running pid
      // report_running_pid();
    }

    lapiceoi();
    break;
  case T_IRQ0 + IRQ_IDE:
    ideintr();
    lapiceoi();
    break;
  case T_IRQ0 + IRQ_IDE+1:
    // Bochs generates spurious IDE1 interrupts.
    break;
  case T_IRQ0 + IRQ_KBD:
    kbdintr();
    lapiceoi();
    break;
  case T_IRQ0 + IRQ_COM1:
    uartintr();
    lapiceoi();
    break;
  case T_IRQ0 + 7:
  case T_IRQ0 + IRQ_SPURIOUS:
    cprintf("cpu%d: spurious interrupt at %x:%x\n",
            cpuid(), tf->cs, tf->eip);
    lapiceoi();
    break;

  //PAGEBREAK: 13
  default:
    if(myproc() == 0 || (tf->cs&3) == 0){
      // In kernel, it must be our mistake.
      cprintf("unexpected trap %d from cpu %d eip %x (cr2=0x%x)\n",
              tf->trapno, cpuid(), tf->eip, rcr2());
      panic("trap");
    }
    // In user space, assume process misbehaved.
    cprintf("pid %d %s: trap %d err %d on cpu %d "
            "eip 0x%x addr 0x%x--kill proc\n",
            myproc()->pid, myproc()->name, tf->trapno,
            tf->err, cpuid(), tf->eip, rcr2());
    myproc()->killed = 1;
  }

  // Force process exit if it has been killed and is in user space.
  // (If it is still executing in the kernel, let it keep running
  // until it gets to the regular system call return.)
  if(myproc() && myproc()->killed && (tf->cs&3) == DPL_USER)
    exit();

  // Force process to give up CPU on clock tick.
  // If interrupts were on while locks held, would need to check nlock.
  if(myproc() && myproc()->state == RUNNING &&
     tf->trapno == T_IRQ0+IRQ_TIMER) {
    
    // // for test and debug
    // cprintf("Pid: %d, Timer count: %d, Queue: %d\n", myproc()->pid, myproc()->timer_count, myproc()->schedule_data.queue);

    // if(myproc()->timer_count == 4){
    //   myproc()->timer_count = 0;
    //   cprintf("------->>> Yielded Pid %d! Pid state: %d\n", myproc()->pid, myproc()->state);
    //   yield();
    //   cprintf("------->>> Pid %d! Next state: %d\n", myproc()->pid, myproc()->state);
    // }
    // else{
    //   myproc()->timer_count += 1;
    // }
    myproc()->consecutive_time += 1;
    myproc()->schedule_data.end_running = ticks;
    
    struct cpu *c = mycpu();

    int duration = (c->cycles_cpu % MAX_TICKS) + 1;

    c->cycles_cpu += 1;
    if((myproc()->consecutive_time >= 5 && myproc()->schedule_data.queue == ROUNDROBIN) || (duration == MAX_RR_TICKS || duration == (MAX_RR_TICKS + MAX_SJF_TICKS) || duration == MAX_TICKS)) {
      yield();
    }

  }
  // Check if the process has been killed since we yielded
  if(myproc() && myproc()->killed && (tf->cs&3) == DPL_USER)
    exit();
}
