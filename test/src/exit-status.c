#include <stdlib.h>

int main(void) {
  // Only the low byte reaches the parent, so this must succeed.
  exit(256);
}
