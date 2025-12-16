#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"
#include "elf.h"
#include "fs.h"
#include "sleeplock.h"
#include "file.h"
#include "fcntl.h"
#include "stat.h"

static int create_swapfile(struct proc *p);

// map ELF permissions to PTE permission bits.
int flags2perm(int flags)
{
    int perm = 0;
    if(flags & 0x1)
      perm = PTE_X;
    if(flags & 0x2)
      perm |= PTE_W;
    return perm;
}

//
// the implementation of the exec() system call
//
int
kexec(char *path, char **argv)
{
  char *s, *last;
  int i, off;
  uint64 argc, sz = 0, sp, ustack[MAXARG], stackbase;
  struct elfhdr elf;
  struct inode *ip;
  struct proghdr ph;
  pagetable_t pagetable = 0, oldpagetable;
  struct proc *p = myproc();

  begin_op();

  // Open the executable file.
  if((ip = namei(path)) == 0){
    end_op();
    return -1;
  }
  ilock(ip);

  // Read the ELF header.
  if(readi(ip, 0, (uint64)&elf, 0, sizeof(elf)) != sizeof(elf))
    goto bad;

  // Is this really an ELF file?
  if(elf.magic != ELF_MAGIC)
    goto bad;

  if((pagetable = proc_pagetable(p)) == 0)
    goto bad;

  // Record ELF segments for demand loading (do NOT load them eagerly).
  p->seg_count = 0;
  for(i=0, off=elf.phoff; i<elf.phnum; i++, off+=sizeof(ph)){
    if(readi(ip, 0, (uint64)&ph, off, sizeof(ph)) != sizeof(ph))
      goto bad;
    if(ph.type != ELF_PROG_LOAD)
      continue;
    if(ph.memsz < ph.filesz)
      goto bad;
    if(ph.vaddr + ph.memsz < ph.vaddr)
      goto bad;
    if(ph.vaddr % PGSIZE != 0)
      goto bad;
    
    // Store segment info for lazy loading
    if(p->seg_count >= PROC_MAX_SEGMENTS)
      goto bad;
    p->segs[p->seg_count].vaddr = ph.vaddr;
    p->segs[p->seg_count].filesz = ph.filesz;
    p->segs[p->seg_count].memsz = ph.memsz;
    p->segs[p->seg_count].fileoff = ph.off;
    p->segs[p->seg_count].flags = ph.flags;
    p->seg_count++;
    
    // Update sz to reflect address space without allocating pages
    uint64 seg_end = ph.vaddr + ph.memsz;
    if(seg_end > sz)
      sz = seg_end;
  }
  
  // Keep executable inode reference for demand loading
  p->exec = idup(ip);
  iunlockput(ip);
  end_op();
  ip = 0;

  p = myproc();
  uint64 oldsz = p->sz;

  // Record text/data end and heap base
  sz = PGROUNDUP(sz);
  p->text_end = sz;
  p->heap_base = sz;

  // Reserve stack region (guard page + USERSTACK pages) without allocation.
  // Stack grows downward from high address.
  sz = sz + (USERSTACK+1)*PGSIZE;
  sp = sz;
  stackbase = sp - USERSTACK*PGSIZE;
  p->stack_top = sz;

  // Prepare argv on stack (will trigger page faults for stack pages on demand)
  // For simplicity, allocate initial stack page eagerly to hold args.
  uint64 stack_page = sp - PGSIZE;
  char *mem = kalloc();
  if(mem == 0)
    goto bad;
  memset(mem, 0, PGSIZE);
  if(mappages(pagetable, stack_page, PGSIZE, (uint64)mem, PTE_W|PTE_R|PTE_U) != 0){
    kfree(mem);
    goto bad;
  }

  // Copy argument strings into new stack, remember their addresses in ustack[].
  for(argc = 0; argv[argc]; argc++) {
    if(argc >= MAXARG)
      goto bad;
    sp -= strlen(argv[argc]) + 1;
    sp -= sp % 16; // riscv sp must be 16-byte aligned
    if(sp < stackbase)
      goto bad;
    if(copyout(pagetable, sp, argv[argc], strlen(argv[argc]) + 1) < 0)
      goto bad;
    ustack[argc] = sp;
  }
  ustack[argc] = 0;

  // push a copy of ustack[], the array of argv[] pointers.
  sp -= (argc+1) * sizeof(uint64);
  sp -= sp % 16;
  if(sp < stackbase)
    goto bad;
  if(copyout(pagetable, sp, (char *)ustack, (argc+1)*sizeof(uint64)) < 0)
    goto bad;

  // a0 and a1 contain arguments to user main(argc, argv)
  // argc is returned via the system call return value, which goes in a0.
  p->trapframe->a1 = sp;

  // Save program name for debugging.
  for(last=s=path; *s; s++)
    if(*s == '/')
      last = s+1;
  safestrcpy(p->name, last, sizeof(p->name));
    
  // Create per-process swap file
  begin_op();
  if(create_swapfile(p) < 0){
    end_op();
    goto bad;
  }
  end_op();

  // Commit to the user image.
  oldpagetable = p->pagetable;
  p->pagetable = pagetable;
  p->sz = sz;
  p->trapframe->epc = elf.entry;  // initial program counter = main
  p->trapframe->sp = sp; // initial stack pointer
  proc_freepagetable(oldpagetable, oldsz);

  // After successful loading
  p->data_start = ph.vaddr; // First segment start
  p->heap_start = sz;       // End of loaded segments
  
  // Log the memory layout
  /* print 64-bit hex values - cast to unsigned long for %lx */
  printf("[pid %d] INIT-LAZYMAP text=[0x%lx,0x%lx) data=[0x%lx,0x%lx) heap_start=0x%lx stack_top=0x%lx\n",
         p->pid,
         (unsigned long)0,                 /* text start */
         (unsigned long)p->text_end,       /* text end */
         (unsigned long)p->data_start,     /* data start */
         (unsigned long)p->heap_start,     /* data end (heap start) */
         (unsigned long)p->heap_start,     /* heap_start */
         (unsigned long)p->stack_top);     /* stack_top */
  
  // NOTE: `p->exec` was set earlier via idup(ip); do not overwrite it here.

  return argc; // this ends up in a0, the first argument to main(argc, argv)

 bad:
  if(pagetable)
    proc_freepagetable(pagetable, sz);
  if(ip){
    iunlockput(ip);
    end_op();
  }
  if(p->exec){
    begin_op();
    iput(p->exec);
    end_op();
    p->exec = 0;
  }
  return -1;
}

// Create per-process swap file
static int
create_swapfile(struct proc *p)
{
  struct inode *dp, *ip;
  char name[16];
  
  // Generate swap file name based on PID
  name[0] = '.';
  name[1] = 's';
  name[2] = 'w';
  name[3] = 'a';
  name[4] = 'p';
  name[5] = '.';
  
  // Convert PID to string
  int pid = p->pid;
  int i = 6;
  if(pid == 0){
    name[i++] = '0';
  } else {
    char temp[10];
    int j = 0;
    while(pid > 0){
      temp[j++] = '0' + (pid % 10);
      pid /= 10;
    }
    while(j > 0){
      name[i++] = temp[--j];
    }
  }
  name[i] = 0;
  
  // Create swap file in root directory
  dp = namei("/");
  if(dp == 0)
    return -1;
  
  ilock(dp);
  if((ip = dirlookup(dp, name, 0)) != 0){
    // File exists, reuse it
    iunlockput(dp);
    ilock(ip);
    itrunc(ip);
  } else {
    // Create new file
    if((ip = ialloc(dp->dev, T_FILE)) == 0){
      iunlockput(dp);
      return -1;
    }
    ilock(ip);
    ip->nlink = 1;
    iupdate(ip);
    if(dirlink(dp, name, ip->inum) < 0){
      iunlockput(ip);
      iunlockput(dp);
      return -1;
    }
    iunlockput(dp);
  }
  
  iunlock(ip);
  p->swapfile = ip;
  return 0;
}
