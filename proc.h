#define AGING_COUNT 800
#define MAX_NUM_OF_SYSCALLS 100
#define NUM_OF_QUEUES 3
// time slice limits
#define MAX_TICKS 60
#define MAX_RR_TICKS 30
#define MAX_SJF_TICKS 20
#define MAX_FCFS_TICKS 10
#define PREV_YIELDED 0
#define JUST_YIELDED 1
#define SHELL "sh"
#define INIT "init"

// Per-CPU state
struct cpu {
  uchar apicid;                // Local APIC ID
  struct context *scheduler;   // swtch() here to enter scheduler
  struct taskstate ts;         // Used by x86 to find stack for interrupt
  struct segdesc gdt[NSEGS];   // x86 global descriptor table
  volatile uint started;       // Has the CPU started?
  int ncli;                    // Depth of pushcli nesting.
  int intena;                  // Were interrupts enabled before pushcli?
  struct proc *proc;           // The process running on this cpu or null

  // // new variable to store time slice
  // short time_slices[NUM_OF_QUEUES];
  // // current queue
  // short current_queue;

  int cycles_cpu; // Number of CPU cycles

  int syscall_counter;
};

extern struct cpu cpus[NCPU];
extern int ncpu;

//PAGEBREAK: 17
// Saved registers for kernel context switches.
// Don't need to save all the segment registers (%cs, etc),
// because they are constant across kernel contexts.
// Don't need to save %eax, %ecx, %edx, because the
// x86 convention is that the caller has saved them.
// Contexts are stored at the bottom of the stack they
// describe; the stack pointer is the address of the context.
// The layout of the context matches the layout of the stack in swtch.S
// at the "Switch stacks" comment. Switch doesn't save eip explicitly,
// but it is on the stack and allocproc() manipulates it.
struct context {
  uint edi;
  uint esi;
  uint ebx;
  uint ebp;
  uint eip;
};

enum queue_schedule {IDLE, ROUNDROBIN, SJF, FCFS};

struct Sjf_table {
  float burst_time;
  float confidence;
  int arrival_time;
};


struct scheduling_table {
  enum queue_schedule queue;
  int age_slice; // slice for aging
  int queue_arrival; // The time that the process goes into it's queue (for handling FCFS)
  int cur_cpu_time; // current time that the cpu is running
  int end_running; // The last time that the process was in running state
  struct Sjf_table sjf;
};

enum procstate { UNUSED, EMBRYO, SLEEPING, RUNNABLE, RUNNING, ZOMBIE };

struct syscall_info {
  int syscall_num;
  int count;
};

// Per-process state
struct proc {
  uint sz;                     // Size of process memory (bytes)
  pde_t* pgdir;                // Page table
  char *kstack;                // Bottom of kernel stack for this process
  enum procstate state;        // Process state
  int pid;                     // Process ID
  struct proc *parent;         // Parent process
  struct trapframe *tf;        // Trap frame for current syscall
  struct context *context;     // swtch() here to run process
  void *chan;                  // If non-zero, sleeping on chan
  int killed;                  // If non-zero, have been killed
  struct file *ofile[NOFILE];  // Open files
  struct inode *cwd;           // Current directory
  // changed the size of the char name array from 16 to 21
  char name[25];               // Process name (debugging)
  // start of part 3 code
  // end of part 3 code
  struct syscall_info syscalls_data[MAX_NUM_OF_SYSCALLS + 1];
  int syscall_cnt;
  int timer_count;
  // flag for noticing yielded proc
  int just_yielded;
  struct scheduling_table schedule_data;
  // new aging slice code
  int aging_slice;
  int consecutive_time; // consecutive run time for the process (the duration that the process is running consecutively)
  // part 5
  char* shared_mem_addr; // address of virtual memory which is shared 
  int shared_memory_id; // id of shared mem
};

// Process memory is laid out contiguously, low addresses first:
//   text
//   original data and bss
//   fixed-size stack
//   expandable heap
