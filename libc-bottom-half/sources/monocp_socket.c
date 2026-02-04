#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <wasi/api.h>
#include <wasi/monocp_socket.h>

#if defined(__wasip1__)

#define MONOCP_ADDR_FAMILY_IPV4 2
#define MONOCP_ADDR_FAMILY_IPV6 10

#define MONOCP_SOCKET_FD_MAX (FD_SETSIZE - 1)
#define MONOCP_SOCKET_FD_MIN 512

typedef struct {
  uint8_t family;
  uint8_t _pad1[3];
  uint16_t port;
  uint16_t _pad2;
  uint32_t _pad3;
  uint32_t scope;
  uint8_t addr[16];
} monocp_sockaddr_t;

_Static_assert(sizeof(monocp_sockaddr_t) == 32, "monocp sockaddr size");

typedef struct {
  uint32_t handle;
  int family;
  int type;
  int protocol;
  bool nonblocking;
} monocp_socket_t;

static monocp_socket_t *monocp_sockets[FD_SETSIZE];
static uint32_t monocp_network_handle = 0;

__attribute__((__import_module__("monocp"), __import_name__("net_instance")))
extern int32_t __wasm_import_monocp_net_instance(int32_t out_handle_ptr);
__attribute__((__import_module__("monocp"), __import_name__("tcp_create")))
extern int32_t __wasm_import_monocp_tcp_create(int32_t family,
                                               int32_t out_handle_ptr);
__attribute__((__import_module__("monocp"), __import_name__("tcp_start_connect")))
extern int32_t __wasm_import_monocp_tcp_start_connect(
    int32_t socket_handle, int32_t network_handle, int32_t addr_ptr,
    int32_t addr_len);
__attribute__((__import_module__("monocp"), __import_name__("tcp_finish_connect")))
extern int32_t __wasm_import_monocp_tcp_finish_connect(int32_t socket_handle);
__attribute__((__import_module__("monocp"), __import_name__("tcp_shutdown")))
extern int32_t __wasm_import_monocp_tcp_shutdown(int32_t socket_handle,
                                                 int32_t how);
__attribute__((__import_module__("monocp"), __import_name__("tcp_read")))
extern int32_t __wasm_import_monocp_tcp_read(int32_t socket_handle,
                                             int32_t buf_ptr,
                                             int32_t buf_len,
                                             int32_t nread_ptr);
__attribute__((__import_module__("monocp"), __import_name__("tcp_peek")))
extern int32_t __wasm_import_monocp_tcp_peek(int32_t socket_handle,
                                             int32_t buf_ptr,
                                             int32_t buf_len,
                                             int32_t nread_ptr);
__attribute__((__import_module__("monocp"), __import_name__("tcp_write")))
extern int32_t __wasm_import_monocp_tcp_write(int32_t socket_handle,
                                              int32_t buf_ptr,
                                              int32_t buf_len,
                                              int32_t nwritten_ptr);
__attribute__((__import_module__("monocp"), __import_name__("tcp_local_addr")))
extern int32_t __wasm_import_monocp_tcp_local_addr(int32_t socket_handle,
                                                   int32_t addr_ptr,
                                                   int32_t addr_len);
__attribute__((__import_module__("monocp"), __import_name__("tcp_remote_addr")))
extern int32_t __wasm_import_monocp_tcp_remote_addr(int32_t socket_handle,
                                                    int32_t addr_ptr,
                                                    int32_t addr_len);
__attribute__((__import_module__("monocp"), __import_name__("tcp_close")))
extern int32_t __wasm_import_monocp_tcp_close(int32_t socket_handle);
__attribute__((__import_module__("monocp"), __import_name__("dns_resolve")))
extern int32_t __wasm_import_monocp_dns_resolve(int32_t network_handle,
                                                int32_t name_ptr,
                                                int32_t name_len,
                                                int32_t out_handle_ptr);
__attribute__((__import_module__("monocp"), __import_name__("dns_resolve_next")))
extern int32_t __wasm_import_monocp_dns_resolve_next(int32_t resolver_handle,
                                                     int32_t addr_ptr,
                                                     int32_t done_ptr);
__attribute__((__import_module__("monocp"), __import_name__("dns_close")))
extern int32_t __wasm_import_monocp_dns_close(int32_t resolver_handle);

static monocp_socket_t *monocp_socket_get(int fd) {
  if (fd < 0 || fd >= FD_SETSIZE)
    return NULL;
  return monocp_sockets[fd];
}

bool __wasilibc_monocp_is_socket_fd(int fd) {
  return monocp_socket_get(fd) != NULL;
}

int __wasilibc_monocp_get_network(uint32_t *out_handle) {
  if (monocp_network_handle != 0) {
    *out_handle = monocp_network_handle;
    return 0;
  }
  uint32_t handle = 0;
  int32_t rc =
      __wasm_import_monocp_net_instance((int32_t)(uintptr_t)&handle);
  if (rc != 0) {
    errno = rc;
    return -1;
  }
  monocp_network_handle = handle;
  *out_handle = handle;
  return 0;
}

static bool wasi_fd_in_use(int fd) {
  __wasi_fdstat_t stat;
  return __wasi_fd_fdstat_get(fd, &stat) == 0;
}

static int monocp_alloc_fd(void) {
  for (int fd = MONOCP_SOCKET_FD_MAX; fd >= MONOCP_SOCKET_FD_MIN; --fd) {
    if (monocp_sockets[fd] != NULL)
      continue;
    if (wasi_fd_in_use(fd))
      continue;
    return fd;
  }
  errno = EMFILE;
  return -1;
}

static int monocp_sockaddr_from_native(const struct sockaddr *addr,
                                       socklen_t addrlen,
                                       monocp_sockaddr_t *out) {
  memset(out, 0, sizeof(*out));
  if (!addr) {
    errno = EINVAL;
    return -1;
  }
  if (addr->sa_family == AF_INET) {
    if (addrlen < sizeof(struct sockaddr_in)) {
      errno = EINVAL;
      return -1;
    }
    const struct sockaddr_in *in = (const struct sockaddr_in *)addr;
    out->family = MONOCP_ADDR_FAMILY_IPV4;
    out->port = ntohs(in->sin_port);
    memcpy(out->addr, &in->sin_addr, 4);
    return 0;
  }
  if (addr->sa_family == AF_INET6) {
    if (addrlen < sizeof(struct sockaddr_in6)) {
      errno = EINVAL;
      return -1;
    }
    const struct sockaddr_in6 *in6 = (const struct sockaddr_in6 *)addr;
    out->family = MONOCP_ADDR_FAMILY_IPV6;
    out->port = ntohs(in6->sin6_port);
    out->scope = in6->sin6_scope_id;
    memcpy(out->addr, &in6->sin6_addr, 16);
    return 0;
  }
  errno = EAFNOSUPPORT;
  return -1;
}

static int monocp_sockaddr_to_native(const monocp_sockaddr_t *in,
                                     struct sockaddr *addr,
                                     socklen_t *addrlen) {
  if (!addr || !addrlen) {
    errno = EINVAL;
    return -1;
  }
  if (in->family == MONOCP_ADDR_FAMILY_IPV4) {
    socklen_t need = sizeof(struct sockaddr_in);
    if (*addrlen < need) {
      *addrlen = need;
      errno = EINVAL;
      return -1;
    }
    struct sockaddr_in out = {
        .sin_family = AF_INET,
        .sin_port = htons(in->port),
    };
    memcpy(&out.sin_addr, in->addr, 4);
    memcpy(addr, &out, need);
    *addrlen = need;
    return 0;
  }
  if (in->family == MONOCP_ADDR_FAMILY_IPV6) {
    socklen_t need = sizeof(struct sockaddr_in6);
    if (*addrlen < need) {
      *addrlen = need;
      errno = EINVAL;
      return -1;
    }
    struct sockaddr_in6 out = {
        .sin6_family = AF_INET6,
        .sin6_port = htons(in->port),
        .sin6_scope_id = in->scope,
    };
    memcpy(&out.sin6_addr, in->addr, 16);
    memcpy(addr, &out, need);
    *addrlen = need;
    return 0;
  }
  errno = EAFNOSUPPORT;
  return -1;
}

int socket(int domain, int type, int protocol) {
  int socktype = type & ~(SOCK_CLOEXEC | SOCK_NONBLOCK);
  if (socktype != SOCK_STREAM) {
    errno = EPROTONOSUPPORT;
    return -1;
  }
  if (protocol != 0 && protocol != IPPROTO_TCP) {
    errno = EPROTONOSUPPORT;
    return -1;
  }
  int family;
  if (domain == AF_INET)
    family = MONOCP_ADDR_FAMILY_IPV4;
  else if (domain == AF_INET6)
    family = MONOCP_ADDR_FAMILY_IPV6;
  else {
    errno = EAFNOSUPPORT;
    return -1;
  }

  uint32_t network;
  if (__wasilibc_monocp_get_network(&network) < 0)
    return -1;

  uint32_t handle = 0;
  int32_t rc = __wasm_import_monocp_tcp_create(family,
                                               (int32_t)(uintptr_t)&handle);
  if (rc != 0) {
    errno = rc;
    return -1;
  }

  int fd = monocp_alloc_fd();
  if (fd < 0) {
    __wasm_import_monocp_tcp_close((int32_t)handle);
    return -1;
  }

  monocp_socket_t *sock = calloc(1, sizeof(*sock));
  if (!sock) {
    __wasm_import_monocp_tcp_close((int32_t)handle);
    errno = ENOMEM;
    return -1;
  }
  sock->handle = handle;
  sock->family = domain;
  sock->type = socktype;
  sock->protocol = protocol;
  sock->nonblocking = (type & SOCK_NONBLOCK) != 0;
  monocp_sockets[fd] = sock;
  return fd;
}

int connect(int fd, const struct sockaddr *addr, socklen_t addrlen) {
  monocp_socket_t *sock = monocp_socket_get(fd);
  if (!sock) {
    errno = EBADF;
    return -1;
  }
  monocp_sockaddr_t maddr;
  if (monocp_sockaddr_from_native(addr, addrlen, &maddr) < 0)
    return -1;

  uint32_t network;
  if (__wasilibc_monocp_get_network(&network) < 0)
    return -1;

  int32_t rc = __wasm_import_monocp_tcp_start_connect(
      (int32_t)sock->handle, (int32_t)network,
      (int32_t)(uintptr_t)&maddr, (int32_t)sizeof(maddr));
  if (rc != 0) {
    errno = rc;
    return -1;
  }
  rc = __wasm_import_monocp_tcp_finish_connect((int32_t)sock->handle);
  if (rc != 0 && rc != __WASI_ERRNO_AGAIN) {
    errno = rc;
    return -1;
  }
  return 0;
}

int bind(int fd, const struct sockaddr *addr, socklen_t addrlen) {
  (void)addr;
  (void)addrlen;
  if (__wasilibc_monocp_is_socket_fd(fd)) {
    errno = EOPNOTSUPP;
    return -1;
  }
  errno = ENOTSOCK;
  return -1;
}

int listen(int fd, int backlog) {
  (void)backlog;
  if (__wasilibc_monocp_is_socket_fd(fd)) {
    errno = EOPNOTSUPP;
    return -1;
  }
  errno = ENOTSOCK;
  return -1;
}

int getsockname(int fd, struct sockaddr *addr, socklen_t *addrlen) {
  if (__wasilibc_monocp_is_socket_fd(fd))
    return __wasilibc_monocp_getsockname(fd, addr, addrlen);
  errno = ENOTSOCK;
  return -1;
}

int getpeername(int fd, struct sockaddr *addr, socklen_t *addrlen) {
  if (__wasilibc_monocp_is_socket_fd(fd))
    return __wasilibc_monocp_getpeername(fd, addr, addrlen);
  errno = ENOTSOCK;
  return -1;
}

int setsockopt(int fd, int level, int optname, const void *optval,
               socklen_t optlen) {
  if (__wasilibc_monocp_is_socket_fd(fd)) {
    return __wasilibc_monocp_setsockopt(fd, level, optname, optval, optlen);
  }
  errno = ENOTSOCK;
  return -1;
}

int __wasilibc_monocp_close(int fd) {
  monocp_socket_t *sock = monocp_socket_get(fd);
  if (!sock) {
    errno = EBADF;
    return -1;
  }
  __wasm_import_monocp_tcp_close((int32_t)sock->handle);
  monocp_sockets[fd] = NULL;
  free(sock);
  return 0;
}

ssize_t __wasilibc_monocp_read(int fd, void *buf, size_t len) {
  monocp_socket_t *sock = monocp_socket_get(fd);
  if (!sock) {
    errno = EBADF;
    return -1;
  }
  if (len == 0)
    return 0;

  if (sock->nonblocking) {
    uint8_t tmp;
    uint32_t peeked = 0;
    int32_t rc = __wasm_import_monocp_tcp_peek(
        (int32_t)sock->handle, (int32_t)(uintptr_t)&tmp, 1,
        (int32_t)(uintptr_t)&peeked);
    if (rc == __WASI_ERRNO_AGAIN) {
      errno = EAGAIN;
      return -1;
    }
    if (rc != 0) {
      errno = rc;
      return -1;
    }
    if (peeked == 0)
      return 0;
  }

  uint32_t nread = 0;
  int32_t rc = __wasm_import_monocp_tcp_read(
      (int32_t)sock->handle, (int32_t)(uintptr_t)buf, (int32_t)len,
      (int32_t)(uintptr_t)&nread);
  if (rc != 0) {
    errno = rc;
    return -1;
  }
  return (ssize_t)nread;
}

ssize_t __wasilibc_monocp_write(int fd, const void *buf, size_t len) {
  monocp_socket_t *sock = monocp_socket_get(fd);
  if (!sock) {
    errno = EBADF;
    return -1;
  }
  uint32_t nwritten = 0;
  int32_t rc = __wasm_import_monocp_tcp_write(
      (int32_t)sock->handle, (int32_t)(uintptr_t)buf, (int32_t)len,
      (int32_t)(uintptr_t)&nwritten);
  if (rc != 0) {
    errno = rc;
    return -1;
  }
  return (ssize_t)nwritten;
}

ssize_t __wasilibc_monocp_recv(int fd, void *buf, size_t len, int flags) {
  monocp_socket_t *sock = monocp_socket_get(fd);
  if (!sock) {
    errno = EBADF;
    return -1;
  }
  if (flags & ~(MSG_PEEK | MSG_WAITALL)) {
    errno = EOPNOTSUPP;
    return -1;
  }
  if (len == 0)
    return 0;
  if ((flags & MSG_PEEK) != 0) {
    uint32_t nread = 0;
    int32_t rc = __wasm_import_monocp_tcp_peek(
        (int32_t)sock->handle, (int32_t)(uintptr_t)buf, (int32_t)len,
        (int32_t)(uintptr_t)&nread);
    if (rc == __WASI_ERRNO_AGAIN) {
      errno = EAGAIN;
      return -1;
    }
    if (rc != 0) {
      errno = rc;
      return -1;
    }
    return (ssize_t)nread;
  }
  return __wasilibc_monocp_read(fd, buf, len);
}

ssize_t __wasilibc_monocp_send(int fd, const void *buf, size_t len,
                               int flags) {
#ifdef MSG_NOSIGNAL
  if (flags != 0 && flags != MSG_NOSIGNAL) {
    errno = EOPNOTSUPP;
    return -1;
  }
#else
  if (flags != 0) {
    errno = EOPNOTSUPP;
    return -1;
  }
#endif
  return __wasilibc_monocp_write(fd, buf, len);
}

int __wasilibc_monocp_getsockname(int fd, struct sockaddr *addr,
                                  socklen_t *addrlen) {
  monocp_socket_t *sock = monocp_socket_get(fd);
  if (!sock) {
    errno = EBADF;
    return -1;
  }
  monocp_sockaddr_t maddr;
  int32_t rc = __wasm_import_monocp_tcp_local_addr(
      (int32_t)sock->handle, (int32_t)(uintptr_t)&maddr,
      (int32_t)sizeof(maddr));
  if (rc != 0) {
    errno = rc;
    return -1;
  }
  return monocp_sockaddr_to_native(&maddr, addr, addrlen);
}

int __wasilibc_monocp_getpeername(int fd, struct sockaddr *addr,
                                  socklen_t *addrlen) {
  monocp_socket_t *sock = monocp_socket_get(fd);
  if (!sock) {
    errno = EBADF;
    return -1;
  }
  monocp_sockaddr_t maddr;
  int32_t rc = __wasm_import_monocp_tcp_remote_addr(
      (int32_t)sock->handle, (int32_t)(uintptr_t)&maddr,
      (int32_t)sizeof(maddr));
  if (rc != 0) {
    errno = rc;
    return -1;
  }
  return monocp_sockaddr_to_native(&maddr, addr, addrlen);
}

int __wasilibc_monocp_shutdown(int fd, int how) {
  monocp_socket_t *sock = monocp_socket_get(fd);
  if (!sock) {
    errno = EBADF;
    return -1;
  }
  int32_t rc =
      __wasm_import_monocp_tcp_shutdown((int32_t)sock->handle, (int32_t)how);
  if (rc != 0) {
    errno = rc;
    return -1;
  }
  return 0;
}

int __wasilibc_monocp_setsockopt(int fd, int level, int optname,
                                 const void *optval, socklen_t optlen) {
  (void)optval;
  (void)optlen;
  if (!monocp_socket_get(fd)) {
    errno = EBADF;
    return -1;
  }
  if (level == SOL_SOCKET) {
    switch (optname) {
#ifdef SO_RCVBUF
      case SO_RCVBUF:
#endif
#ifdef SO_SNDBUF
      case SO_SNDBUF:
#endif
#ifdef SO_REUSEADDR
      case SO_REUSEADDR:
#endif
#ifdef SO_KEEPALIVE
      case SO_KEEPALIVE:
#endif
#ifdef SO_RCVTIMEO
      case SO_RCVTIMEO:
#endif
#ifdef SO_SNDTIMEO
      case SO_SNDTIMEO:
#endif
        return 0;
      default:
        errno = ENOPROTOOPT;
        return -1;
    }
  }
#ifdef IPV6_V6ONLY
  if (level == IPPROTO_IPV6 && optname == IPV6_V6ONLY)
    return 0;
#endif
  errno = ENOPROTOOPT;
  return -1;
}

int __wasilibc_monocp_getsockopt(int fd, int level, int optname, void *optval,
                                 socklen_t *optlen) {
  if (!monocp_socket_get(fd)) {
    errno = EBADF;
    return -1;
  }
  if (!optval || !optlen || *optlen < sizeof(int)) {
    errno = EINVAL;
    return -1;
  }
  if (level != SOL_SOCKET) {
    errno = ENOPROTOOPT;
    return -1;
  }
  int value = 0;
  switch (optname) {
    case SO_TYPE:
      value = SOCK_STREAM;
      break;
#ifdef SO_ERROR
    case SO_ERROR:
      value = 0;
      break;
#endif
    default:
      errno = ENOPROTOOPT;
      return -1;
  }
  memcpy(optval, &value, sizeof(int));
  *optlen = sizeof(int);
  return 0;
}

int __wasilibc_monocp_fcntl_getfl(int fd) {
  monocp_socket_t *sock = monocp_socket_get(fd);
  if (!sock) {
    errno = EBADF;
    return -1;
  }
  int flags = O_RDWR;
  if (sock->nonblocking)
    flags |= O_NONBLOCK;
  return flags;
}

int __wasilibc_monocp_fcntl_setfl(int fd, int flags) {
  monocp_socket_t *sock = monocp_socket_get(fd);
  if (!sock) {
    errno = EBADF;
    return -1;
  }
  sock->nonblocking = (flags & O_NONBLOCK) != 0;
  return 0;
}

int __wasilibc_monocp_poll(struct pollfd *fds, nfds_t nfds, int timeout,
                           bool *handled) {
  bool has_socket = false;
  for (nfds_t i = 0; i < nfds; ++i) {
    if (fds[i].fd >= 0 && monocp_socket_get(fds[i].fd)) {
      has_socket = true;
      break;
    }
  }
  if (!has_socket) {
    *handled = false;
    return 0;
  }
  *handled = true;

  struct timespec start;
  bool has_deadline = false;
  if (timeout >= 0) {
    clock_gettime(CLOCK_MONOTONIC, &start);
    has_deadline = true;
  }

  while (true) {
    int ready = 0;
    for (nfds_t i = 0; i < nfds; ++i) {
      fds[i].revents = 0;
      if (fds[i].fd < 0)
        continue;

      monocp_socket_t *sock = monocp_socket_get(fds[i].fd);
      if (!sock) {
        if (fds[i].events & (POLLRDNORM | POLLIN))
          fds[i].revents |= POLLRDNORM;
        if (fds[i].events & (POLLWRNORM | POLLOUT))
          fds[i].revents |= POLLWRNORM;
        if (fds[i].revents)
          ++ready;
        continue;
      }

      if (fds[i].events & (POLLRDNORM | POLLIN)) {
        uint8_t tmp;
        uint32_t nread = 0;
        int32_t rc = __wasm_import_monocp_tcp_peek(
            (int32_t)sock->handle, (int32_t)(uintptr_t)&tmp, 1,
            (int32_t)(uintptr_t)&nread);
        if (rc == 0) {
          fds[i].revents |= POLLRDNORM;
          if (nread == 0)
            fds[i].revents |= POLLHUP;
        } else if (rc != __WASI_ERRNO_AGAIN) {
          fds[i].revents |= POLLERR;
        }
      }
      if (fds[i].events & (POLLWRNORM | POLLOUT)) {
        fds[i].revents |= POLLWRNORM;
      }
      if (fds[i].revents)
        ++ready;
    }

    if (ready > 0 || timeout == 0)
      return ready;

    if (has_deadline) {
      struct timespec now;
      clock_gettime(CLOCK_MONOTONIC, &now);
      long elapsed_ms =
          (long)((now.tv_sec - start.tv_sec) * 1000 +
                 (now.tv_nsec - start.tv_nsec) / 1000000);
      if (elapsed_ms >= timeout)
        return 0;
    }

    struct timespec sleep_for = {.tv_sec = 0, .tv_nsec = 10 * 1000 * 1000};
    nanosleep(&sleep_for, NULL);
  }
}

#else

int __wasilibc_monocp_get_network(uint32_t *out_handle) {
  (void)out_handle;
  errno = ENOSYS;
  return -1;
}

bool __wasilibc_monocp_is_socket_fd(int fd) {
  (void)fd;
  return false;
}

int __wasilibc_monocp_socket(int domain, int type, int protocol) {
  (void)domain;
  (void)type;
  (void)protocol;
  errno = ENOSYS;
  return -1;
}

int __wasilibc_monocp_connect(int fd, const struct sockaddr *addr,
                              socklen_t addrlen) {
  (void)fd;
  (void)addr;
  (void)addrlen;
  errno = ENOSYS;
  return -1;
}

int __wasilibc_monocp_close(int fd) {
  (void)fd;
  errno = ENOSYS;
  return -1;
}

ssize_t __wasilibc_monocp_read(int fd, void *buf, size_t len) {
  (void)fd;
  (void)buf;
  (void)len;
  errno = ENOSYS;
  return -1;
}

ssize_t __wasilibc_monocp_write(int fd, const void *buf, size_t len) {
  (void)fd;
  (void)buf;
  (void)len;
  errno = ENOSYS;
  return -1;
}

ssize_t __wasilibc_monocp_recv(int fd, void *buf, size_t len, int flags) {
  (void)fd;
  (void)buf;
  (void)len;
  (void)flags;
  errno = ENOSYS;
  return -1;
}

ssize_t __wasilibc_monocp_send(int fd, const void *buf, size_t len,
                               int flags) {
  (void)fd;
  (void)buf;
  (void)len;
  (void)flags;
  errno = ENOSYS;
  return -1;
}

int __wasilibc_monocp_getsockname(int fd, struct sockaddr *addr,
                                  socklen_t *addrlen) {
  (void)fd;
  (void)addr;
  (void)addrlen;
  errno = ENOSYS;
  return -1;
}

int __wasilibc_monocp_getpeername(int fd, struct sockaddr *addr,
                                  socklen_t *addrlen) {
  (void)fd;
  (void)addr;
  (void)addrlen;
  errno = ENOSYS;
  return -1;
}

int __wasilibc_monocp_shutdown(int fd, int how) {
  (void)fd;
  (void)how;
  errno = ENOSYS;
  return -1;
}

int __wasilibc_monocp_setsockopt(int fd, int level, int optname,
                                 const void *optval, socklen_t optlen) {
  (void)fd;
  (void)level;
  (void)optname;
  (void)optval;
  (void)optlen;
  errno = ENOSYS;
  return -1;
}

int __wasilibc_monocp_getsockopt(int fd, int level, int optname, void *optval,
                                 socklen_t *optlen) {
  (void)fd;
  (void)level;
  (void)optname;
  (void)optval;
  (void)optlen;
  errno = ENOSYS;
  return -1;
}

int __wasilibc_monocp_fcntl_getfl(int fd) {
  (void)fd;
  errno = ENOSYS;
  return -1;
}

int __wasilibc_monocp_fcntl_setfl(int fd, int flags) {
  (void)fd;
  (void)flags;
  errno = ENOSYS;
  return -1;
}

int __wasilibc_monocp_poll(struct pollfd *fds, nfds_t nfds, int timeout,
                           bool *handled) {
  (void)fds;
  (void)nfds;
  (void)timeout;
  *handled = false;
  return 0;
}

#endif
