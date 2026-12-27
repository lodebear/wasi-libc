#include <__header_sys_resource.h>
#include <__macro_FD_SETSIZE.h>
#include <errno.h>

// WASI has no resource-limit API. Give getdtablesize users a fixed bound
// consistent with the descriptor set that select can represent.
int getrlimit(int resource, struct rlimit *rlim) {
  if (!rlim || resource != RLIMIT_NOFILE) {
    errno = EINVAL;
    return -1;
  }
  rlim->rlim_cur = rlim->rlim_max = FD_SETSIZE;
  return 0;
}

int setrlimit(int resource, const struct rlimit *rlim) {
  (void)resource;
  (void)rlim;
  errno = ENOSYS;
  return -1;
}
