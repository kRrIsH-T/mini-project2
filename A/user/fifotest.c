#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int main() {
  printf("fifotest: allocating pages in order\n");
  char *p1 = sbrk(4096);
  char *p2 = sbrk(4096);
  char *p3 = sbrk(4096);
  printf("fifotest: touching pages 1, 2, 3\n");
  p1[0] = 1;
  printf("touched p1\n");
  p2[0] = 2;
  printf("touched p2\n");
  p3[0] = 3;
  printf("touched p3\n");
  printf("fifotest: allocating 50 more pages\n");
  for (int i = 0; i < 50; i++) {
    char *p = sbrk(4096);
    p[0] = (char)i;
  }
  printf("fifotest: accessing p1, p2, p3 (oldest should be evicted first)\n");
  printf("p1[0] = %d\n", p1[0]);
  printf("p2[0] = %d\n", p2[0]);
  printf("p3[0] = %d\n", p3[0]);
  exit(0);
}
