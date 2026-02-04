#include <errno.h>
#include <__header_sys_resource.h>
#include <unistd.h>

#if defined(__wasi__) || defined(__wasip1__)
int dup(int fd) {
  (void)fd;
  errno = ENOSYS;
  return -1;
}

int dup2(int fd, int fd2) {
  (void)fd;
  (void)fd2;
  errno = ENOSYS;
  return -1;
}

int dup3(int fd, int fd2, int flags) {
  (void)fd;
  (void)fd2;
  (void)flags;
  errno = ENOSYS;
  return -1;
}

int pipe(int fds[2]) {
  (void)fds;
  errno = ENOSYS;
  return -1;
}

int pipe2(int fds[2], int flags) {
  (void)fds;
  (void)flags;
  errno = ENOSYS;
  return -1;
}

int getrlimit(int resource, struct rlimit *rlim) {
  if (!rlim) {
    errno = EINVAL;
    return -1;
  }
  if (resource != RLIMIT_NOFILE) {
    errno = EINVAL;
    return -1;
  }
  rlim->rlim_cur = 1024;
  rlim->rlim_max = 1024;
  return 0;
}

int setrlimit(int resource, const struct rlimit *rlim) {
  (void)resource;
  (void)rlim;
  errno = ENOSYS;
  return -1;
}
#endif
