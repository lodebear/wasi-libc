// Limit each host grant without depending on a particular stream buffer size.
#include "test.h"
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <wasi/wasip2.h>

static int grants;
static int fail_after = -1;

bool __real_streams_method_output_stream_check_write(
    streams_borrow_output_stream_t, uint64_t *, streams_stream_error_t *);

bool __wrap_streams_method_output_stream_check_write(
    streams_borrow_output_stream_t out, uint64_t *count,
    streams_stream_error_t *err) {
  if (grants == fail_after) {
    fail_after = -1;
    err->tag = STREAMS_STREAM_ERROR_CLOSED;
    return false;
  }
  if (!__real_streams_method_output_stream_check_write(out, count, err))
    return false;
  if (*count) {
    grants++;
    if (*count > 3)
      *count = 3;
  }
  return true;
}

int main(void) {
  int fd = open("output", O_RDWR | O_CREAT | O_TRUNC, 0600);
  if (fd == -1)
    return 1;

  if (write(fd, "abcdefg", 7) != 7 || lseek(fd, 0, SEEK_CUR) != 7)
    t_error("blocking write stopped early\n");

  fail_after = grants + 1;
  if (write(fd, "hijk", 4) != 3 || lseek(fd, 0, SEEK_CUR) != 10)
    t_error("lost progress before a stream error\n");

  char buf[10];
  if (pread(fd, buf, sizeof buf, 0) != sizeof buf ||
      memcmp(buf, "abcdefghij", sizeof buf))
    t_error("wrong file contents\n");

  fail_after = grants;
  if (write(fd, "", 0) != 0 || write(fd, "x", 1) != -1 || errno != EPIPE)
    t_error("empty write consumed a pending error\n");
  close(fd);

  if (fcntl(STDOUT_FILENO, F_SETFL, O_NONBLOCK) < 0 ||
      write(STDOUT_FILENO, "abcdefg", 7) != 3)
    t_error("non-blocking write should stop after one grant\n");
  return t_status;
}
