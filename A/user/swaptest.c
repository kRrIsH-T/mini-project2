#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

// Test parameters designed to exercise swap functionality
#define NPAGES 1536        // Allocate 1536 pages (6MB) - exceeds 4MB swap limit
#define PAGE_SIZE 4096
#define REPORT_INTERVAL 100

int main(int argc, char *argv[])
{
  printf("swaptest: starting swap test\n");
  printf("swaptest: this test allocates many pages to trigger:\n");
  printf("  - SWAPOUT (dirty page eviction to swap)\n");
  printf("  - SWAPIN (page reload from swap)\n");
  printf("  - SWAPFULL (swap exhaustion, process termination)\n");
  printf("  - SWAPCLEANUP (on exit)\n\n");

  // Phase 1: Allocate and touch pages to fill physical memory and swap
  printf("swaptest: Phase 1 - Allocating %d pages (%d MB)\n", NPAGES, (NPAGES * PAGE_SIZE) / (1024 * 1024));
  
  char *base = sbrk(NPAGES * PAGE_SIZE);
  if (base == (char*)-1) {
    printf("swaptest: sbrk failed - kernel may have limits\n");
    exit(1);
  }

  printf("swaptest: Base address: %p\n", base);
  printf("swaptest: Touching all pages (writing unique values)...\n");
  
  // Touch all pages sequentially, writing a unique value to each
  // This will trigger page faults, allocations, and eventually SWAPOUT
  for (int i = 0; i < NPAGES; i++) {
    volatile char *page = base + (i * PAGE_SIZE);
    
    // Write a unique pattern: page number modulo 256
    *page = (char)(i & 0xFF);
    
    // Also write to the middle and end of the page to ensure it's dirty
    page[PAGE_SIZE / 2] = (char)((i >> 8) & 0xFF);
    page[PAGE_SIZE - 1] = (char)(i & 0xFF);
    
    if ((i + 1) % REPORT_INTERVAL == 0) {
      printf("swaptest: touched page %d/%d at %p\n", i + 1, NPAGES, page);
    }
  }

  printf("\nswaptest: Phase 2 - Re-accessing early pages (expect SWAPIN)\n");
  
  // Phase 2: Re-access early pages that were likely swapped out
  // This should trigger SWAPIN events
  int verify_count = 256; // Check first 256 pages
  int errors = 0;
  
  for (int i = 0; i < verify_count && i < NPAGES; i++) {
    volatile char *page = base + (i * PAGE_SIZE);
    
    // Read back the values we wrote
    char val_start = *page;
    char val_mid = page[PAGE_SIZE / 2];
    char val_end = page[PAGE_SIZE - 1];
    
    // Verify data integrity
    if (val_start != (char)(i & 0xFF) ||
        val_mid != (char)((i >> 8) & 0xFF) ||
        val_end != (char)(i & 0xFF)) {
      printf("swaptest: ERROR - Data corruption on page %d!\n", i);
      printf("  Expected: start=%d mid=%d end=%d\n", 
             (i & 0xFF), ((i >> 8) & 0xFF), (i & 0xFF));
      printf("  Got: start=%d mid=%d end=%d\n", 
             val_start, val_mid, val_end);
      errors++;
    }
    
    if ((i + 1) % 50 == 0) {
      printf("swaptest: verified page %d/%d (errors so far: %d)\n", 
             i + 1, verify_count, errors);
    }
  }
  
  if (errors == 0) {
    printf("swaptest: SUCCESS - All %d pages verified correctly!\n", verify_count);
  } else {
    printf("swaptest: FAILED - %d pages had data corruption\n", errors);
  }

  printf("\nswaptest: Phase 3 - Continuing allocation to exhaust swap\n");
  printf("swaptest: Expect SWAPFULL and process termination...\n");
  
  // Phase 3: Try to allocate even more pages to exhaust swap space
  // According to spec: max swap capacity is 1024 pages (4 MB)
  // We've already allocated 2048 pages, so swap should be exhausted
  // Try to allocate more and trigger dirty evictions
  
  int extra_pages = 512;
  char *extra = sbrk(extra_pages * PAGE_SIZE);
  if (extra == (char*)-1) {
    printf("swaptest: sbrk failed for extra pages\n");
    printf("swaptest: Test complete (kernel prevented over-allocation)\n");
    exit(0);
  }
  
  printf("swaptest: Allocated %d extra pages, now dirtying them...\n", extra_pages);
  
  // Touch these pages to force dirty evictions
  // If swap is full, kernel should log SWAPFULL and kill the process
  for (int i = 0; i < extra_pages; i++) {
    volatile char *page = extra + (i * PAGE_SIZE);
    *page = 0xAA;
    page[PAGE_SIZE - 1] = 0xBB;
    
    if ((i + 1) % 50 == 0) {
      printf("swaptest: dirtied extra page %d/%d\n", i + 1, extra_pages);
    }
  }
  
  // If we reach here, swap wasn't exhausted
  printf("swaptest: WARNING - Process survived! Swap may not be exhausted.\n");
  printf("swaptest: Test complete\n");
  
  exit(0);
}