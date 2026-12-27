#define _DEFAULT_SOURCE
// Include stdlib.h first so that another header cannot enable its declarations.
#include <stdlib.h>

#include "test.h"

static int compare(const void *a, const void *b, void *context) {
  return *(int *)context * (*(const int *)a - *(const int *)b);
}

int main(void) {
  int *items = reallocarray(NULL, 3, sizeof *items);
  if (!items)
    return 1;
  items[0] = 2;
  items[1] = 3;
  items[2] = 1;
  int direction = -1;
  qsort_r(items, 3, sizeof *items, compare, &direction);
  if (items[0] != 3 || items[1] != 2 || items[2] != 1)
    t_error("qsort_r failed to use the comparison argument\n");
  free(items);
  return t_status;
}
