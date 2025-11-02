// part 5

#include "types.h"
#include "defs.h"
#include "param.h"
#include "x86.h"
#include "memlayout.h"
#include "mmu.h"
#include "proc.h"
#include "spinlock.h"

#define NUM_OF_SHARED_PAGES 10

typedef struct shared_page
{
    int page_id;
    int num_of_refrences;
    char* frame;
} shared_page;

struct
{
    shared_page table[NUM_OF_SHARED_PAGES];
    struct spinlock lock;
} shared_memory;

void init_shared_memory() {
    initlock(&shared_memory.lock, "shared_memory_lock");
    acquire(&shared_memory.lock);
    for (int i = 0; i < NUM_OF_SHARED_PAGES; i++)
        shared_memory.table[i].num_of_refrences = 0;
    release(&shared_memory.lock);
}

int find_shared_page_by_id(int id){
    for (int i = 0; i < NUM_OF_SHARED_PAGES; i++){
        if (shared_memory.table[i].page_id == id){
            return i;
        }
    }
    for (int i = 0; i < NUM_OF_SHARED_PAGES; i++){
        if (shared_memory.table[i].num_of_refrences == 0){
            shared_memory.table[i].page_id = id;
            return i;
        }
    }
    return -1;
}

char* open_shared_memory(int id){
    struct proc* proc = myproc();
    pde_t *pgdir = proc->pgdir;
    
    if (proc->shared_mem_addr != 0){
        return 0;
    }

    acquire(&shared_memory.lock);
    int index = find_shared_page_by_id(id);
    if (index == -1){
        release(&shared_memory.lock);
        return 0;
    }

    if (shared_memory.table[index].num_of_refrences == 0){
        shared_memory.table[index].frame = kalloc();
        memset(shared_memory.table[index].frame, 0, PGSIZE);
    }
    char* start_mem = (char*)PGROUNDUP(proc->sz);
    mappages(pgdir, start_mem, PGSIZE, V2P(shared_memory.table[index].frame), PTE_W|PTE_U);
    shared_memory.table[index].num_of_refrences++;
    shared_memory.table[index].page_id = id;
    proc->shared_mem_addr = start_mem;
    proc->shared_memory_id = id;
    release(&shared_memory.lock);
    return start_mem;
}

// function to close the opened shared memory
void close_shared_memory(int id) {
    struct proc* proc = myproc();
    pde_t *pgdir = proc->pgdir;

    if (proc->shared_memory_id != id || proc->shared_mem_addr == 0){
        return;
    }

    acquire(&shared_memory.lock);

    int index = find_shared_page_by_id(id);
    shared_memory.table[index].num_of_refrences--;


    uint a = PGROUNDUP((uint)proc->shared_mem_addr);
    pte_t *pte = walkpgdir(pgdir, (char*)a, 0);
    if(!pte)
        a = PGADDR(PDX(a) + 1, 0, 0) - PGSIZE;
    else if((*pte & PTE_P) != 0){
        *pte = 0;
    }

    proc->shared_mem_addr = 0;
    proc->shared_memory_id = 0;

    if (shared_memory.table[index].num_of_refrences == 0)
        kfree(shared_memory.table[index].frame);

    release(&shared_memory.lock);
}