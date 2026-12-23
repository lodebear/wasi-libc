#define _GNU_SOURCE
#include "test.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#define TEST(c, ...) ((c) || (t_error(#c " failed: " __VA_ARGS__), 0))

int main(int argc, char **argv) {
  char buf[PATH_MAX];
  TEST(argc == 3, "argc should be 3\n");
  TEST(argv[0] != 0, "argv[0] should not be NULL\n");
  TEST(argv[1] != 0, "argv[1] should not be NULL\n");
  TEST(argv[2] != 0, "argv[2] should not be NULL\n");
  TEST(argv[3] == NULL, "argv[3] should be NULL\n");

  const char *slash = strrchr(argv[0], '/');
  TEST(program_invocation_name == argv[0], "wrong full program name\n");
  TEST(program_invocation_short_name == (slash ? slash + 1 : argv[0]),
       "wrong short program name\n");

  for (int i = 0; i < argc; i++) {
    TEST(argv[i][0] != 0, "argument should not be empty\n");
    TEST(snprintf(buf, sizeof buf, "%s", argv[i]) < (ssize_t)sizeof buf,
         "argument is not a valid path\n");
  }
  return t_status;
}
