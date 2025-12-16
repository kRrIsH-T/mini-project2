#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

// Touch a few pages on the heap (via sbrk) and a stack page.
// Prints from userland; kernel prints will show PAGEFAULT/ALLOC/LOADEXEC/RESIDENT.

int
main(int argc, char **argv)
{
  printf("lazytest: pid=%d starting\n", getpid());

  // Show current break
  char *p = sbrk(0);
  printf("lazytest: initial brk=%p\n", p);

  // ask for 3 pages (but don't force allocation yet)
  int pages = 3;
  int n = pages * 4096;
  if (sbrk(n) == (char*)-1) {
    printf("lazytest: sbrk failed\n");
    exit(1);
  }
  printf("lazytest: requested %d pages, touching them now\n", pages);

  // Touch each page once to force page-fault + ALLOC (or LOADEXEC for text-data)
  for (int i = 0; i < pages; i++) {
    volatile char *addr = p + i * 4096;
    addr[0] = 1;        // write -> should cause allocation on first access
    printf("lazytest: touched page %d at %p\n", i, addr);
  }

  // Cause a stack expansion: write one page below current SP
  // Use a local array that forces the stack to use a new page
  char big[4096 - 64];
  big[0] = 42;
  printf("lazytest: touched stack page, big[0]=%d\n", big[0]);

  printf("lazytest: exiting\n");
  exit(0);
}