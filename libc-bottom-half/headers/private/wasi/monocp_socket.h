#ifndef WASI_MONOCP_SOCKET_H
#define WASI_MONOCP_SOCKET_H

#include <poll.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/socket.h>

#ifdef __cplusplus
extern "C" {
#endif

bool __wasilibc_monocp_is_socket_fd(int fd);
int __wasilibc_monocp_get_network(uint32_t *out_handle);

int __wasilibc_monocp_socket(int domain, int type, int protocol);
int __wasilibc_monocp_connect(int fd, const struct sockaddr *addr,
                              socklen_t addrlen);
int __wasilibc_monocp_close(int fd);

ssize_t __wasilibc_monocp_read(int fd, void *buf, size_t len);
ssize_t __wasilibc_monocp_write(int fd, const void *buf, size_t len);
ssize_t __wasilibc_monocp_recv(int fd, void *buf, size_t len, int flags);
ssize_t __wasilibc_monocp_send(int fd, const void *buf, size_t len, int flags);

int __wasilibc_monocp_getsockname(int fd, struct sockaddr *addr,
                                  socklen_t *addrlen);
int __wasilibc_monocp_getpeername(int fd, struct sockaddr *addr,
                                  socklen_t *addrlen);
int __wasilibc_monocp_shutdown(int fd, int how);

int __wasilibc_monocp_setsockopt(int fd, int level, int optname,
                                 const void *optval, socklen_t optlen);
int __wasilibc_monocp_getsockopt(int fd, int level, int optname,
                                 void *optval, socklen_t *optlen);

int __wasilibc_monocp_fcntl_getfl(int fd);
int __wasilibc_monocp_fcntl_setfl(int fd, int flags);

int __wasilibc_monocp_poll(struct pollfd *fds, nfds_t nfds, int timeout,
                           bool *handled);

#ifdef __cplusplus
}
#endif

#endif
