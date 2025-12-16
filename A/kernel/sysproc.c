#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "vm.h"
#include "memstat.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  kexit(n);
  return 0;  // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return kfork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return kwait(p);
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int t;
  int n;

  argint(0, &n);
  argint(1, &t);
  addr = myproc()->sz;

  if(t == SBRK_EAGER || n < 0) {
    if(growproc(n) < 0) {
      return -1;
    }
  } else {
    // Lazily allocate memory for this process: increase its memory
    // size but don't allocate memory. If the processes uses the
    // memory, vmfault() will allocate it.
    if(addr + n < addr)
      return -1;
    myproc()->sz += n;
  }
  return addr;
}

uint64
sys_pause(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if(n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(killed(myproc())){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kkill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

uint64
sys_memstat(void)
{
  uint64 addr;
  struct proc *p = myproc();
  struct proc_mem_stat kstat;
  int total_pages = 0;
  int resident_count = 0;
  int swapped_count = 0;

  // fetch user pointer (argaddr returns void in this tree); just call it
  argaddr(0, &addr);

  // Fill in basic info
  kstat.pid = p->pid;
  kstat.next_fifo_seq = p->next_seq;

  // num_pages_total = pages from 0..proc->sz
  total_pages = PGROUNDUP(p->sz) / PGSIZE;
  kstat.num_pages_total = total_pages;

  // Count resident and swapped pages
  for (int i = 0; i < total_pages && i < PROC_MAX_PAGES; i++) {
    if (p->residentpages[i] != 0)
      resident_count++;
    if (p->swappages[i])
      swapped_count++;
  }
  kstat.num_resident_pages = resident_count;
  kstat.num_swapped_pages = swapped_count;

  // Fill page entries (only lowest pages up to MAX_PAGES_INFO)
  int page_idx = 0;
  int max_report = MAX_PAGES_INFO;
  int pages_to_report = total_pages < max_report ? total_pages : max_report;
  for (int i = 0; i < pages_to_report; i++) {
    uint64 va = (uint64)i * PGSIZE;
    kstat.pages[page_idx].va = (uint)va;

    if (p->residentpages[i] != 0) {
      kstat.pages[page_idx].state = RESIDENT;
      kstat.pages[page_idx].is_dirty = (p->dirtymap[i] != 0);
      kstat.pages[page_idx].seq = (int)p->residentpages[i];
      kstat.pages[page_idx].swap_slot = -1;
    } else if (p->swappages[i]) {
      kstat.pages[page_idx].state = SWAPPED;
      kstat.pages[page_idx].is_dirty = (p->dirtymap[i] != 0);
      kstat.pages[page_idx].seq = -1;
      kstat.pages[page_idx].swap_slot = (int)p->swapindices[i];
    } else {
      kstat.pages[page_idx].state = UNMAPPED;
      kstat.pages[page_idx].is_dirty = 0;
      kstat.pages[page_idx].seq = -1;
      kstat.pages[page_idx].swap_slot = -1;
    }

    page_idx++;
  }

  // Zero out remaining entries if any
  for (; page_idx < MAX_PAGES_INFO; page_idx++) {
    kstat.pages[page_idx].va = 0;
    kstat.pages[page_idx].state = UNMAPPED;
    kstat.pages[page_idx].is_dirty = 0;
    kstat.pages[page_idx].seq = -1;
    kstat.pages[page_idx].swap_slot = -1;
  }

  // copy back to user space
  if (copyout(p->pagetable, addr, (char *)&kstat, sizeof(kstat)) < 0)
    return -1;
  return 0;
}
