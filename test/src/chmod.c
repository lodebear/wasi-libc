#include "test.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void) {
  int dir = open(".", O_RDONLY | O_DIRECTORY);
  int fd = openat(dir, "file", O_CREAT | O_RDWR, 0600);
  if (fd < 0)
    return 1;

  struct stat before, after;
  if (fstat(fd, &before) || chmod("file", 0700) || fchmod(fd, 0111) ||
      fchmodat(dir, "file", 0, 0) || fstat(fd, &after) ||
      before.st_mode != after.st_mode)
    t_error("mode copies should succeed without changing permissions\n");
  close(fd);

  if (fchmod(fd, 0600) != -1 || errno != EBADF)
    t_error("expected EBADF on a closed file\n");
  if (chmod("missing", 0600) != -1 || errno != ENOENT)
    t_error("expected ENOENT on a missing file\n");
  if (fchmodat(dir, "file", 0600, AT_REMOVEDIR) != -1 || errno != EINVAL)
    t_error("expected EINVAL for invalid flags\n");
  if (symlink("missing", "link") ||
      fchmodat(dir, "link", 0600, AT_SYMLINK_NOFOLLOW) ||
      fchmodat(dir, "link", 0600, 0) != -1 || errno != ENOENT)
    t_error("failed to respect AT_SYMLINK_NOFOLLOW\n");
  close(dir);
  return t_status;
}
