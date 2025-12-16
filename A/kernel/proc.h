// Saved registers for kernel context switches.
struct context {
  uint64 ra;
  uint64 sp;

  // callee-saved
  uint64 s0;
  uint64 s1;
  uint64 s2;
  uint64 s3;
  uint64 s4;
  uint64 s5;
  uint64 s6;
  uint64 s7;
  uint64 s8;
  uint64 s9;
  uint64 s10;
  uint64 s11;
};

// Per-CPU state.
struct cpu {
  struct proc *proc;          // The process running on this cpu, or null.
  struct context context;     // swtch() here to enter scheduler().
  int noff;                   // Depth of push_off() nesting.
  int intena;                 // Were interrupts enabled before push_off()?
};

extern struct cpu cpus[NCPU];

// per-process data for the trap handling code in trampoline.S.
// sits in a page by itself just under the trampoline page in the
// user page table. not specially mapped in the kernel page table.
// uservec in trampoline.S saves user registers in the trapframe,
// then initializes registers from the trapframe's
// kernel_sp, kernel_hartid, kernel_satp, and jumps to kernel_trap.
// usertrapret() and userret in trampoline.S set up
// the trapframe's kernel_*, restore user registers from the
// trapframe, switch to the user page table, and enter user space.
// the trapframe includes callee-saved user registers like s0-s11 because the
// return-to-user path via usertrapret() doesn't return through
// the entire kernel call stack.
struct trapframe {
  /*   0 */ uint64 kernel_satp;   // kernel page table
  /*   8 */ uint64 kernel_sp;     // top of process's kernel stack
  /*  16 */ uint64 kernel_trap;   // usertrap()
  /*  24 */ uint64 epc;           // saved user program counter
  /*  32 */ uint64 kernel_hartid; // saved kernel tp
  /*  40 */ uint64 ra;
  /*  48 */ uint64 sp;
  /*  56 */ uint64 gp;
  /*  64 */ uint64 tp;
  /*  72 */ uint64 t0;
  /*  80 */ uint64 t1;
  /*  88 */ uint64 t2;
  /*  96 */ uint64 s0;
  /* 104 */ uint64 s1;
  /* 112 */ uint64 a0;
  /* 120 */ uint64 a1;
  /* 128 */ uint64 a2;
  /* 136 */ uint64 a3;
  /* 144 */ uint64 a4;
  /* 152 */ uint64 a5;
  /* 160 */ uint64 a6;
  /* 168 */ uint64 a7;
  /* 176 */ uint64 s2;
  /* 184 */ uint64 s3;
  /* 192 */ uint64 s4;
  /* 200 */ uint64 s5;
  /* 208 */ uint64 s6;
  /* 216 */ uint64 s7;
  /* 224 */ uint64 s8;
  /* 232 */ uint64 s9;
  /* 240 */ uint64 s10;
  /* 248 */ uint64 s11;
  /* 256 */ uint64 t3;
  /* 264 */ uint64 t4;
  /* 272 */ uint64 t5;
  /* 280 */ uint64 t6;
};

enum procstate { UNUSED, USED, SLEEPING, RUNNABLE, RUNNING, ZOMBIE };

#define PROC_MAX_SEGMENTS   16
#define PROC_MAX_PAGES      1024
#define MAX_RESIDENT_PAGES  32    // Max pages resident in RAM per process (128KB)

struct elfsegment {
  uint64 vaddr;
  uint64 filesz;
  uint64 memsz;
  uint64 fileoff;
  int flags;
};

// Per-process state
struct proc {
  struct spinlock lock;

  // p->lock must be held when using these:
  enum procstate state;        // Process state
  void *chan;                  // If non-zero, sleeping on chan
  int killed;                  // If non-zero, have been killed
  int xstate;                  // Exit status to be returned to parent's wait
  int pid;                     // Process ID

  // wait_lock must be held when using this:
  struct proc *parent;         // Parent process

  // these are private to the process, so p->lock need not be held.
  uint64 kstack;               // Virtual address of kernel stack
  uint64 sz;                   // Size of process memory (bytes)
  pagetable_t pagetable;       // User page table
  struct trapframe *trapframe; // data page for trampoline.S
  struct context context;      // swtch() here to run process
  struct file *ofile[NOFILE];  // Open files
  struct inode *cwd;           // Current directory
  char name[16];               // Process name (debugging)

  struct inode *exec;                // Executable file inode
  struct inode *swapfile;            // Per-process swap file inode (created in exec)

  uint next_seq;                     // Next FIFO sequence number
  uint lru_counter;                  // Global LRU counter for timestamp-based LRU

  // Resident pages: indexed by page index (va/PGSIZE), store FIFO seq (0 if not resident)
  uint residentpages[PROC_MAX_PAGES];
  
  // LRU timestamps: indexed by page index, stores access timestamp (0 if not resident)
  uint lru_timestamp[PROC_MAX_PAGES];

  // Swapped pages: 1 if that virtual page (by pgidx) is stored in swap
  uint swappages[PROC_MAX_PAGES];
  
  // Page replacement algorithm selector: 0=FIFO, 1=LRU
  int replacement_algo;

  // For each virtual page index, swap slot index when swapped (or 0xffffffff if none)
  uint swapindices[PROC_MAX_PAGES];

  // Swap slot usage: indexed by slot number, 1 if slot occupied
  uint swapused[PROC_MAX_PAGES];

  // Software dirty flags per virtual page index (1 if dirty)
  char dirtymap[PROC_MAX_PAGES];

  // Counters / stats
  uint page_faults;
  uint page_evictions;
  uint page_swaps_out;
  uint page_swaps_in;

  // ELF segments recorded by exec for lazy-loading
  struct elfsegment segs[PROC_MAX_SEGMENTS];
  int seg_count;
  uint64 text_end;             // end of text/data region (aligned)
  uint64 data_start;           // start of data segment (first prog header vaddr)
  uint64 heap_base;            // start of heap (after text/data)
  uint64 stack_top;            // top of user stack (for validation)
  uint64 heap_start;
};
