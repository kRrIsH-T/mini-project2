#include "param.h"
#include "types.h"
#include "memlayout.h"
#include "elf.h"
#include "riscv.h"
#include "defs.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "fs.h"
#include "file.h"
#include "proc.h"

/*
 * the kernel's page table.
 */
pagetable_t kernel_pagetable;

extern char etext[];  // kernel.ld sets this to end of kernel code.

extern char trampoline[]; // trampoline.S

// Make a direct-map page table for the kernel.
pagetable_t
kvmmake(void)
{
  pagetable_t kpgtbl;

  kpgtbl = (pagetable_t) kalloc();
  memset(kpgtbl, 0, PGSIZE);

  // uart registers
  kvmmap(kpgtbl, UART0, UART0, PGSIZE, PTE_R | PTE_W);

  // virtio mmio disk interface
  kvmmap(kpgtbl, VIRTIO0, VIRTIO0, PGSIZE, PTE_R | PTE_W);

  // PLIC
  kvmmap(kpgtbl, PLIC, PLIC, 0x4000000, PTE_R | PTE_W);

  // map kernel text executable and read-only.
  kvmmap(kpgtbl, KERNBASE, KERNBASE, (uint64)etext-KERNBASE, PTE_R | PTE_X);

  // map kernel data and the physical RAM we'll make use of.
  kvmmap(kpgtbl, (uint64)etext, (uint64)etext, PHYSTOP-(uint64)etext, PTE_R | PTE_W);

  // map the trampoline for trap entry/exit to
  // the highest virtual address in the kernel.
  kvmmap(kpgtbl, TRAMPOLINE, (uint64)trampoline, PGSIZE, PTE_R | PTE_X);

  // allocate and map a kernel stack for each process.
  proc_mapstacks(kpgtbl);
  
  return kpgtbl;
}

// add a mapping to the kernel page table.
// only used when booting.
// does not flush TLB or enable paging.
void
kvmmap(pagetable_t kpgtbl, uint64 va, uint64 pa, uint64 sz, int perm)
{
  if(mappages(kpgtbl, va, sz, pa, perm) != 0)
    panic("kvmmap");
}

// Initialize the kernel_pagetable, shared by all CPUs.
void
kvminit(void)
{
  kernel_pagetable = kvmmake();
}

// Switch the current CPU's h/w page table register to
// the kernel's page table, and enable paging.
void
kvminithart()
{
  // wait for any previous writes to the page table memory to finish.
  sfence_vma();

  w_satp(MAKE_SATP(kernel_pagetable));

  // flush stale entries from the TLB.
  sfence_vma();
}

// Return the address of the PTE in page table pagetable
// that corresponds to virtual address va.  If alloc!=0,
// create any required page-table pages.
//
// The risc-v Sv39 scheme has three levels of page-table
// pages. A page-table page contains 512 64-bit PTEs.
// A 64-bit virtual address is split into five fields:
//   39..63 -- must be zero.
//   30..38 -- 9 bits of level-2 index.
//   21..29 -- 9 bits of level-1 index.
//   12..20 -- 9 bits of level-0 index.
//    0..11 -- 12 bits of byte offset within the page.
pte_t *
walk(pagetable_t pagetable, uint64 va, int alloc)
{
  if(va >= MAXVA)
    panic("walk");

  for(int level = 2; level > 0; level--) {
    pte_t *pte = &pagetable[PX(level, va)];
    if(*pte & PTE_V) {
      pagetable = (pagetable_t)PTE2PA(*pte);
    } else {
      if(!alloc || (pagetable = (pde_t*)kalloc()) == 0)
        return 0;
      memset(pagetable, 0, PGSIZE);
      *pte = PA2PTE(pagetable) | PTE_V;
    }
  }
  return &pagetable[PX(0, va)];
}

// Look up a virtual address, return the physical address,
// or 0 if not mapped.
// Can only be used to look up user pages.
uint64
walkaddr(pagetable_t pagetable, uint64 va)
{
  pte_t *pte;
  uint64 pa;

  if(va >= MAXVA)
    return 0;

  pte = walk(pagetable, va, 0);
  if(pte == 0)
    return 0;
  if((*pte & PTE_V) == 0)
    return 0;
  if((*pte & PTE_U) == 0)
    return 0;
  pa = PTE2PA(*pte);
  return pa;
}

// Create PTEs for virtual addresses starting at va that refer to
// physical addresses starting at pa.
// va and size MUST be page-aligned.
// Returns 0 on success, -1 if walk() couldn't
// allocate a needed page-table page.
int
mappages(pagetable_t pagetable, uint64 va, uint64 size, uint64 pa, int perm)
{
  uint64 a, last;
  pte_t *pte;

  if((va % PGSIZE) != 0)
    panic("mappages: va not aligned");

  if((size % PGSIZE) != 0)
    panic("mappages: size not aligned");

  if(size == 0)
    panic("mappages: size");
  
  a = va;
  last = va + size - PGSIZE;
  for(;;){
    if((pte = walk(pagetable, a, 1)) == 0)
      return -1;
    if(*pte & PTE_V)
      panic("mappages: remap");
    *pte = PA2PTE(pa) | perm | PTE_V;
    if(a == last)
      break;
    a += PGSIZE;
    pa += PGSIZE;
  }
  return 0;
}

// create an empty user page table.
// returns 0 if out of memory.
pagetable_t
uvmcreate()
{
  pagetable_t pagetable;
  pagetable = (pagetable_t) kalloc();
  if(pagetable == 0)
    return 0;
  memset(pagetable, 0, PGSIZE);
  return pagetable;
}

// Remove npages of mappings starting from va. va must be
// page-aligned. It's OK if the mappings don't exist.
// Optionally free the physical memory.
void
uvmunmap(pagetable_t pagetable, uint64 va, uint64 npages, int do_free)
{
  uint64 a;
  pte_t *pte;

  if((va % PGSIZE) != 0)
    panic("uvmunmap: not aligned");

  for(a = va; a < va + npages*PGSIZE; a += PGSIZE){
    if((pte = walk(pagetable, a, 0)) == 0) // leaf page table entry allocated?
      continue;   
    if((*pte & PTE_V) == 0)  // has physical page been allocated?
      continue;
    if(do_free){
      uint64 pa = PTE2PA(*pte);
      kfree((void*)pa);
    }
    *pte = 0;
  }
}

// Allocate PTEs and physical memory to grow a process from oldsz to
// newsz, which need not be page aligned.  Returns new size or 0 on error.
uint64
uvmalloc(pagetable_t pagetable, uint64 oldsz, uint64 newsz, int xperm)
{
  char *mem;
  uint64 a;

  if(newsz < oldsz)
    return oldsz;

  oldsz = PGROUNDUP(oldsz);
  for(a = oldsz; a < newsz; a += PGSIZE){
    mem = kalloc();
    if(mem == 0){
      uvmdealloc(pagetable, a, oldsz);
      return 0;
    }
    memset(mem, 0, PGSIZE);
    if(mappages(pagetable, a, PGSIZE, (uint64)mem, PTE_R|PTE_U|xperm) != 0){
      kfree(mem);
      uvmdealloc(pagetable, a, oldsz);
      return 0;
    }
  }
  return newsz;
}

// Deallocate user pages to bring the process size from oldsz to
// newsz.  oldsz and newsz need not be page-aligned, nor does newsz
// need to be less than oldsz.  oldsz can be larger than the actual
// process size.  Returns the new process size.
uint64
uvmdealloc(pagetable_t pagetable, uint64 oldsz, uint64 newsz)
{
  if(newsz >= oldsz)
    return oldsz;

  if(PGROUNDUP(newsz) < PGROUNDUP(oldsz)){
    int npages = (PGROUNDUP(oldsz) - PGROUNDUP(newsz)) / PGSIZE;
    uvmunmap(pagetable, PGROUNDUP(newsz), npages, 1);
  }

  return newsz;
}

// Recursively free page-table pages.
// All leaf mappings must already have been removed.
void
freewalk(pagetable_t pagetable)
{
  // there are 2^9 = 512 PTEs in a page table.
  for(int i = 0; i < 512; i++){
    pte_t pte = pagetable[i];
    if((pte & PTE_V) && (pte & (PTE_R|PTE_W|PTE_X)) == 0){
      // this PTE points to a lower-level page table.
      uint64 child = PTE2PA(pte);
      freewalk((pagetable_t)child);
      pagetable[i] = 0;
    } else if(pte & PTE_V){
      panic("freewalk: leaf");
    }
  }
  kfree((void*)pagetable);
}

// Free user memory pages,
// then free page-table pages.
void
uvmfree(pagetable_t pagetable, uint64 sz)
{
  if(sz > 0)
    uvmunmap(pagetable, 0, PGROUNDUP(sz)/PGSIZE, 1);
  freewalk(pagetable);
}

// Given a parent process's page table, copy
// its memory into a child's page table.
// Copies both the page table and the
// physical memory.
// returns 0 on success, -1 on failure.
// frees any allocated pages on failure.
int
uvmcopy(pagetable_t old, pagetable_t new, uint64 sz)
{
  pte_t *pte;
  uint64 pa, i;
  uint flags;
  char *mem;

  for(i = 0; i < sz; i += PGSIZE){
    if((pte = walk(old, i, 0)) == 0)
      continue;   // page table entry hasn't been allocated
    if((*pte & PTE_V) == 0)
      continue;   // physical page hasn't been allocated
    pa = PTE2PA(*pte);
    flags = PTE_FLAGS(*pte);
    if((mem = kalloc()) == 0)
      goto err;
    memmove(mem, (char*)pa, PGSIZE);
    if(mappages(new, i, PGSIZE, (uint64)mem, flags) != 0){
      kfree(mem);
      goto err;
    }
  }
  return 0;

 err:
  uvmunmap(new, 0, i / PGSIZE, 1);
  return -1;
}

// mark a PTE invalid for user access.
// used by exec for the user stack guard page.
void
uvmclear(pagetable_t pagetable, uint64 va)
{
  pte_t *pte;
  
  pte = walk(pagetable, va, 0);
  if(pte == 0)
    panic("uvmclear");
  *pte &= ~PTE_U;
}

// Copy from kernel to user.
// Copy len bytes from src to virtual address dstva in a given page table.
// Return 0 on success, -1 on error.
int
copyout(pagetable_t pagetable, uint64 dstva, char *src, uint64 len)
{
  uint64 n, va0, pa0;
  pte_t *pte;

  while(len > 0){
    va0 = PGROUNDDOWN(dstva);
    if(va0 >= MAXVA)
      return -1;
  
    pa0 = walkaddr(pagetable, va0);
    if(pa0 == 0) {
      if((pa0 = vmfault(pagetable, va0, 0)) == 0) {
        return -1;
      }
    }

    pte = walk(pagetable, va0, 0);
    // forbid copyout over read-only user text pages.
    if((*pte & PTE_W) == 0)
      return -1;
      
    n = PGSIZE - (dstva - va0);
    if(n > len)
      n = len;
    memmove((void *)(pa0 + (dstva - va0)), src, n);

    len -= n;
    src += n;
    dstva = va0 + PGSIZE;
  }
  return 0;
}

// Copy from user to kernel.
// Copy len bytes to dst from virtual address srcva in a given page table.
// Return 0 on success, -1 on error.
int
copyin(pagetable_t pagetable, char *dst, uint64 srcva, uint64 len)
{
  uint64 n, va0, pa0;

  while(len > 0){
    va0 = PGROUNDDOWN(srcva);
    pa0 = walkaddr(pagetable, va0);
    if(pa0 == 0) {
      if((pa0 = vmfault(pagetable, va0, 0)) == 0) {
        return -1;
      }
    }
    n = PGSIZE - (srcva - va0);
    if(n > len)
      n = len;
    memmove(dst, (void *)(pa0 + (srcva - va0)), n);

    len -= n;
    dst += n;
    srcva = va0 + PGSIZE;
  }
  return 0;
}

// Copy a null-terminated string from user to kernel.
// Copy bytes to dst from virtual address srcva in a given page table,
// until a '\0', or max.
// Return 0 on success, -1 on error.
int
copyinstr(pagetable_t pagetable, char *dst, uint64 srcva, uint64 max)
{
  uint64 n, va0, pa0;
  int got_null = 0;

  while(got_null == 0 && max > 0){
    va0 = PGROUNDDOWN(srcva);
    pa0 = walkaddr(pagetable, va0);
    if(pa0 == 0)
      return -1;
    n = PGSIZE - (srcva - va0);
    if(n > max)
      n = max;

    char *p = (char *) (pa0 + (srcva - va0));
    while(n > 0){
      if(*p == '\0'){
        *dst = '\0';
        got_null = 1;
        break;
      } else {
        *dst = *p;
      }
      --n;
      --max;
      p++;
      dst++;
    }

    srcva = va0 + PGSIZE;
  }
  if(got_null){
    return 0;
  } else {
    return -1;
  }
}

// allocate and map user memory if process is referencing a page
// that was lazily allocated in sys_sbrk().
// Forward declarations for swap helpers
static int swapout_page(struct proc *p, uint pgidx, uint64 va);
static int swapin_page(struct proc *p, uint pgidx, uint64 pa);
static int evict_page(struct proc *p);
static int evict_page_lru(struct proc *p);
static int load_segment_page(struct proc *p, uint64 va, uint64 pa);

// Count resident pages for this process
static int
count_resident_pages(struct proc *p)
{
  int count = 0;
  for(uint i = 0; i < PROC_MAX_PAGES; i++){
    if(p->residentpages[i]){
      count++;
    }
  }
  return count;
}

// Update LRU timestamp for a page access (called on page faults)
void
update_lru_on_access(struct proc *p, uint64 va)
{
  uint pgidx = PGROUNDDOWN(va) / PGSIZE;
  if(pgidx < PROC_MAX_PAGES && p->residentpages[pgidx]){
    p->lru_timestamp[pgidx] = p->lru_counter++;
  }
}

// Demand paging fault handler with swap and FIFO/LRU eviction
// returns 0 on failure, physical address on success
uint64
vmfault(pagetable_t pagetable, uint64 va, int write)
{
  struct proc *p = myproc();
  uint64 mem;
  uint pgidx;
  int perm;
  char *access_type;
  char *cause;

  // Validate address is within process address space
  if (va >= p->sz) {
    return 0;
  }
  
  va = PGROUNDDOWN(va);
  pgidx = va / PGSIZE;
  
  if(pgidx >= PROC_MAX_PAGES){
    return 0;
  }

  // Check if already mapped (spurious fault)
  if(ismapped(pagetable, va)) {
    return 0;
  }

  p->page_faults++;
  
  // Determine access type (exec/read/write)
  // We infer exec from text segment access, otherwise use write flag
  if(va < p->text_end){
    access_type = "exec";
  } else if(write){
    access_type = "write";
  } else {
    access_type = "read";
  }
  
  // Determine cause (exec/heap/stack/swap)
  if(p->swappages[pgidx]){
    cause = "swap";
  } else if(va < p->text_end){
    cause = "exec";
  } else {
    // Heap or stack - distinguish by checking if near stack pointer
    // For simplicity, treat all as heap since we don't track stack bottom
    cause = "heap";
  }
  
  // PAGEFAULT audit log
  printf("[pid %d] PAGEFAULT va=0x%lx access=%s cause=%s\n", p->pid, va, access_type, cause);

  // Check if page is swapped out
  if(p->swappages[pgidx]){
    // Page is in swap, bring it back
    // First check if we need to evict based on resident set size limit
    int resident_count = count_resident_pages(p);
    if(resident_count >= MAX_RESIDENT_PAGES){
      // At resident limit, must evict before allocating
      if(p->replacement_algo == 1){
        if(evict_page_lru(p) < 0){
          return 0;
        }
      } else {
        if(evict_page(p) < 0){
          return 0;
        }
      }
    }
    
    mem = (uint64)kalloc();
    if(mem == 0){
      // Out of physical memory, need to evict
      if(p->replacement_algo == 1){
        if(evict_page_lru(p) < 0){
          return 0;
        }
      } else {
        if(evict_page(p) < 0){
          return 0;
        }
      }
      mem = (uint64)kalloc();
      if(mem == 0){
        return 0;
      }
    }
    
    // Read from swap
    if(swapin_page(p, pgidx, mem) < 0){
      kfree((void *)mem);
      return 0;
    }
    
    // Determine permissions based on address region
    if(va < p->text_end){
      // Text/data segment - check ELF flags
      perm = PTE_U | PTE_R;
      for(int i = 0; i < p->seg_count; i++){
        if(va >= p->segs[i].vaddr && va < p->segs[i].vaddr + p->segs[i].memsz){
          perm = PTE_U | PTE_R;
          if(p->segs[i].flags & 0x2) perm |= PTE_W;
          if(p->segs[i].flags & 0x1) perm |= PTE_X;
          break;
        }
      }
    } else {
      // Heap or stack
      perm = PTE_U | PTE_R | PTE_W;
    }
    
    if(mappages(pagetable, va, PGSIZE, mem, perm) != 0){
      kfree((void *)mem);
      return 0;
    }
    
    p->residentpages[pgidx] = p->next_seq++;
    p->lru_timestamp[pgidx] = p->lru_counter++;  // Update LRU timestamp
    p->swappages[pgidx] = 0;
    if(write){
      p->dirtymap[pgidx] = 1;
    }
    
    // RESIDENT audit log after swapped page is mapped
    printf("[pid %d] RESIDENT va=0x%lx seq=%u\n", p->pid, va, p->residentpages[pgidx]);
    
    return mem;
  }
  
  // Page not resident and not swapped - first access
  // First check if we need to evict based on resident set size limit
  int resident_count = count_resident_pages(p);
  if(resident_count >= MAX_RESIDENT_PAGES){
    // At resident limit, must evict before allocating
    if(p->replacement_algo == 1){
      if(evict_page_lru(p) < 0){
        return 0;
      }
    } else {
      if(evict_page(p) < 0){
        return 0;
      }
    }
  }
  
  mem = (uint64)kalloc();
  if(mem == 0){
    // Out of physical memory, evict a page
    if(p->replacement_algo == 1){
      if(evict_page_lru(p) < 0){
        return 0;
      }
    } else {
      if(evict_page(p) < 0){
        return 0;
      }
    }
    mem = (uint64)kalloc();
    if(mem == 0){
      return 0;
    }
  }
  
  memset((void *)mem, 0, PGSIZE);
  
  // Determine page type and load content if needed
  if(va < p->text_end){
    // Text/data segment - load from executable
    if(load_segment_page(p, va, mem) < 0){
      kfree((void *)mem);
      return 0;
    }
    
    // LOADEXEC audit log for executable pages
    printf("[pid %d] LOADEXEC va=0x%lx\n", p->pid, va);
    
    // Determine permissions from ELF segment
    perm = PTE_U | PTE_R;
    for(int i = 0; i < p->seg_count; i++){
      if(va >= p->segs[i].vaddr && va < p->segs[i].vaddr + p->segs[i].memsz){
        perm = PTE_U | PTE_R;
        if(p->segs[i].flags & 0x2) perm |= PTE_W;
        if(p->segs[i].flags & 0x1) perm |= PTE_X;
        break;
      }
    }
  } else {
    // Heap or stack - zero-filled page
    // ALLOC audit log for new heap/stack pages
    printf("[pid %d] ALLOC va=0x%lx\n", p->pid, va);
    perm = PTE_U | PTE_R | PTE_W;
  }
  
  if(mappages(pagetable, va, PGSIZE, mem, perm) != 0){
    kfree((void *)mem);
    return 0;
  }
  
  p->residentpages[pgidx] = p->next_seq++;
  p->lru_timestamp[pgidx] = p->lru_counter++;  // Update LRU timestamp
  if(write){
    p->dirtymap[pgidx] = 1;
  }
  
  // RESIDENT audit log after new page is mapped
  printf("[pid %d] RESIDENT va=0x%lx seq=%u\n", p->pid, va, p->residentpages[pgidx]);
  
  return mem;
}

int
ismapped(pagetable_t pagetable, uint64 va)
{
  pte_t *pte = walk(pagetable, va, 0);
  if (pte == 0) {
    return 0;
  }
  if (*pte & PTE_V){
    return 1;
  }
  return 0;
}

// Load a page from ELF segment
static int
load_segment_page(struct proc *p, uint64 va, uint64 pa)
{
  if(!p->exec){
    return -1;
  }
  
  // Find which segment contains this VA
  for(int i = 0; i < p->seg_count; i++){
    struct elfsegment *seg = &p->segs[i];
    if(va >= seg->vaddr && va < seg->vaddr + seg->memsz){
      uint64 offset = va - seg->vaddr;
      
      // If within file-backed portion, read from file
      if(offset < seg->filesz){
        uint to_read = PGSIZE;
        if(offset + PGSIZE > seg->filesz){
          to_read = seg->filesz - offset;
        }
        
        int need_unlock = 0;
        if(!holdingsleep(&p->exec->lock)){
          ilock(p->exec);
          need_unlock = 1;
        }
        int r = readi(p->exec, 0, pa, seg->fileoff + offset, to_read);
        if(need_unlock){
          iunlock(p->exec);
        }
        
        if(r != to_read){
          return -1;
        }
        
        // Zero remainder if needed
        if(to_read < PGSIZE){
          memset((void *)(pa + to_read), 0, PGSIZE - to_read);
        }
      }
      // else: BSS region, already zeroed
      
      return 0;
    }
  }
  
  // Not in any segment, treat as zero-filled
  return 0;
}

// Evict a page using FIFO policy
static int
evict_page(struct proc *p)
{
  uint oldest_seq = 0xffffffff;
  uint victim_idx = 0;
  int found = 0;
  
  // MEMFULL audit log - called when out of memory
  printf("[pid %d] MEMFULL\n", p->pid);
  
  // Find oldest resident page using FIFO
  // Skip text/code pages - only evict heap/stack pages
  for(uint i = 0; i < PROC_MAX_PAGES; i++){
    if(p->residentpages[i] && p->residentpages[i] < oldest_seq){
      uint64 va = i * PGSIZE;
      // Only consider heap/stack pages (after text segment)
      if(va >= p->text_end){
        oldest_seq = p->residentpages[i];
        victim_idx = i;
        found = 1;
      }
    }
  }
  
  if(!found){
    return -1;
  }
  
  uint64 va = victim_idx * PGSIZE;
  p->page_evictions++;
  
  // VICTIM audit log after selecting victim
  printf("[pid %d] VICTIM va=0x%lx seq=%u algo=FIFO\n", p->pid, va, oldest_seq);
  
  // Get page table entry
  pte_t *pte = walk(p->pagetable, va, 0);
  if(pte == 0 || (*pte & PTE_V) == 0){
    return -1;
  }
  
  // Get physical address BEFORE modifying PTE
  uint64 pa = PTE2PA(*pte);
  
  // Determine if page is dirty:
  // 1. Heap/stack pages are always dirty (need swap backing)
  // 2. Writable pages are assumed dirty
  // 3. Explicitly tracked in dirtymap
  int is_dirty = 0;
  if(va >= p->text_end){
    // Heap or stack - always dirty
    is_dirty = 1;
  } else if(*pte & PTE_W){
    // Writable page - assume dirty
    is_dirty = 1;
  } else if(p->dirtymap[victim_idx]){
    // Explicitly marked dirty
    is_dirty = 1;
  }
  
  if(is_dirty){
    // EVICT audit log for dirty pages
    printf("[pid %d] EVICT va=0x%lx state=dirty\n", p->pid, va);
    if(swapout_page(p, victim_idx, va) < 0){
      // Swap failed (SWAPFULL) - process is killed, don't modify page
      return -1;
    }
  // Mark PTE as swapped; keep PTE_V clear so future walks fault cleanly
  *pte = PTE_S;
    // Free physical page after successful swap
    kfree((void*)pa);
  } else {
    // DISCARD audit log for clean pages (read-only text)
    printf("[pid %d] DISCARD va=0x%lx\n", p->pid, va);
    *pte = 0;  // Clear PTE for discarded pages
    // Free physical page for discarded pages
    kfree((void*)pa);
  }
  
  p->residentpages[victim_idx] = 0;
  p->lru_timestamp[victim_idx] = 0;
  p->dirtymap[victim_idx] = 0;
  
  return 0;
}

// Evict a page using LRU (Least Recently Used) policy
static int
evict_page_lru(struct proc *p)
{
  uint oldest_timestamp = 0xffffffff;
  uint victim_idx = 0;
  int found = 0;
  
  // MEMFULL audit log - called when out of memory
  printf("[pid %d] MEMFULL\n", p->pid);
  
  // Find page with smallest (oldest) LRU timestamp
  // Skip text/code pages - only evict heap/stack pages
  for(uint i = 0; i < PROC_MAX_PAGES; i++){
    if(p->residentpages[i] && p->lru_timestamp[i] < oldest_timestamp){
      uint64 va = i * PGSIZE;
      // Only consider heap/stack pages (after text segment)
      if(va >= p->text_end){
        oldest_timestamp = p->lru_timestamp[i];
        victim_idx = i;
        found = 1;
      }
    }
  }
  
  if(!found){
    return -1;
  }
  
  uint64 va = victim_idx * PGSIZE;
  p->page_evictions++;
  
  // VICTIM audit log after selecting victim with LRU timestamp
  printf("[pid %d] VICTIM va=0x%lx lru_time=%u algo=LRU\n", p->pid, va, oldest_timestamp);
  
  // Get page table entry
  pte_t *pte = walk(p->pagetable, va, 0);
  if(pte == 0 || (*pte & PTE_V) == 0){
    return -1;
  }
  
  // Get physical address BEFORE modifying PTE
  uint64 pa = PTE2PA(*pte);
  
  // Determine if page is dirty:
  // 1. Heap/stack pages are always dirty (need swap backing)
  // 2. Writable pages are assumed dirty
  // 3. Explicitly tracked in dirtymap
  int is_dirty = 0;
  if(va >= p->text_end){
    // Heap or stack - always dirty
    is_dirty = 1;
  } else if(*pte & PTE_W){
    // Writable page - assume dirty
    is_dirty = 1;
  } else if(p->dirtymap[victim_idx]){
    // Explicitly marked dirty
    is_dirty = 1;
  }
  
  if(is_dirty){
    // EVICT audit log for dirty pages
    printf("[pid %d] EVICT va=0x%lx state=dirty\n", p->pid, va);
    if(swapout_page(p, victim_idx, va) < 0){
      // Swap failed (SWAPFULL) - process is killed, don't modify page
      return -1;
    }
  // Mark PTE as swapped; keep PTE_V clear so future walks fault cleanly
  *pte = PTE_S;
    // Free physical page after successful swap
    kfree((void*)pa);
  } else {
    // DISCARD audit log for clean pages (read-only text)
    printf("[pid %d] DISCARD va=0x%lx\n", p->pid, va);
    *pte = 0;  // Clear PTE for discarded pages
    // Free physical page for discarded pages
    kfree((void*)pa);
  }
  
  p->residentpages[victim_idx] = 0;
  p->lru_timestamp[victim_idx] = 0;
  p->dirtymap[victim_idx] = 0;
  
  return 0;
}

// Write page to swap
static int
swapout_page(struct proc *p, uint pgidx, uint64 va)
{
  if(!p->swapfile){
    return -1;
  }
  
  // Find free swap slot
  uint slot = 0;
  int slot_found = 0;
  for(uint i = 0; i < PROC_MAX_PAGES; i++){
    if(!p->swapused[i]){
      slot = i;
      slot_found = 1;
      break;
    }
  }

  if(!slot_found){
    printf("[pid %d] SWAPFULL\n", p->pid);
    p->killed = 1;
    return -1;
  }
  
  uint64 pa = walkaddr(p->pagetable, va);
  if(pa == 0){
    return -1;
  }
  
  // Write page to swap file (must be within filesystem transaction)
  begin_op();
  ilock(p->swapfile);
  int r = writei(p->swapfile, 0, pa, slot * PGSIZE, PGSIZE);
  iunlock(p->swapfile);
  end_op();
  
  if(r != PGSIZE){
    // Write failed - likely hit filesystem file size limit (MAXFILE)
    printf("[pid %d] SWAPFULL (filesystem limit, slot=%d)\n", p->pid, slot);
    p->killed = 1;
    return -1;
  }
  
  p->swapused[slot] = 1;
  p->swapindices[pgidx] = slot;
  p->swappages[pgidx] = 1;
  p->page_swaps_out++;
  
  // SWAPOUT audit log
  printf("[pid %d] SWAPOUT va=0x%lx slot=%d\n", p->pid, va, slot);
  
  return 0;
}

// Read page from swap
static int
swapin_page(struct proc *p, uint pgidx, uint64 pa)
{
  if(!p->swapfile){
    return -1;
  }
  
  uint slot = p->swapindices[pgidx];
  if(slot >= PROC_MAX_PAGES || !p->swapused[slot]){
    return -1;
  }
  
  // Read page from swap file (must be within filesystem transaction)
  begin_op();
  ilock(p->swapfile);
  int r = readi(p->swapfile, 0, pa, slot * PGSIZE, PGSIZE);
  iunlock(p->swapfile);
  end_op();
  
  if(r != PGSIZE){
    return -1;
  }
  
  // Free swap slot
  p->swapused[slot] = 0;
  p->swapindices[pgidx] = 0xffffffff;
  p->page_swaps_in++;
  
  uint64 va = pgidx * PGSIZE;
  // SWAPIN audit log
  printf("[pid %d] SWAPIN va=0x%lx slot=%d\n", p->pid, va, slot);
  
  return 0;
}

