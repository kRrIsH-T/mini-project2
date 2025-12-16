#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define MAX_PAGES_INFO 128
#define UNMAPPED 0
#define RESIDENT 1
#define SWAPPED 2

struct page_stat
{
    uint va;
    int state;
    int is_dirty;
    int seq;
    int swap_slot;
};

struct proc_mem_stat
{
    int pid;
    int num_pages_total;
    int num_resident_pages;
    int num_swapped_pages;
    int next_fifo_seq;
    struct page_stat pages[MAX_PAGES_INFO];
};

int main(int argc, char *argv[])
{
    struct proc_mem_stat info;

    if (memstat(&info) < 0)
    {
        printf("memstat: syscall failed\n");
        exit(1);
    }

    printf("=== Memory Status for PID %d ===\n", info.pid);
    printf("Total pages: %d\n", info.num_pages_total);
    printf("Resident pages: %d\n", info.num_resident_pages);
    printf("Swapped pages: %d\n", info.num_swapped_pages);
    printf("Next FIFO seq: %d\n", info.next_fifo_seq);
    printf("\nPage Details (first %d of %d total):\n",
           info.num_pages_total < MAX_PAGES_INFO ? info.num_pages_total : MAX_PAGES_INFO,
           info.num_pages_total);

    int show = info.num_pages_total < MAX_PAGES_INFO ? info.num_pages_total : MAX_PAGES_INFO;
    for (int i = 0; i < show; i++)
    {
        struct page_stat *p = &info.pages[i];
        char *state_str = (p->state == UNMAPPED) ? "UNMAPPED" : (p->state == RESIDENT) ? "RESIDENT"
                                                            : (p->state == SWAPPED)    ? "SWAPPED"
                                                                                       : "UNKNOWN";

        printf("  [%d] va=0x%lx state=%s", i, (uint64)p->va, state_str);
        if (p->state == RESIDENT)
        {
            printf(" seq=%d dirty=%d", p->seq, p->is_dirty);
        }
        else if (p->state == SWAPPED)
        {
            printf(" slot=%d", p->swap_slot);
        }
        printf("\n");
    }

    exit(0);
}