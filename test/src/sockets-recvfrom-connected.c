#include "test.h"
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define TEST(c)                                                                \
  do {                                                                         \
    errno = 0;                                                                 \
    if (!(c))                                                                  \
      t_error("%s failed (errno = %d)\n", #c, errno);                          \
  } while (0)

int main(void) {
  int lfd = socket(AF_INET, SOCK_STREAM, 0);
  TEST(lfd >= 0);
  struct sockaddr_in addr;
  socklen_t addr_len = sizeof(addr);
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  addr.sin_port = 0;
  TEST(bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) == 0);
  TEST(getsockname(lfd, (struct sockaddr *)&addr, &addr_len) == 0);
  TEST(listen(lfd, 1) == 0);

  int cfd = socket(AF_INET, SOCK_STREAM, 0);
  TEST(cfd >= 0);
  TEST(connect(cfd, (struct sockaddr *)&addr, sizeof(addr)) == 0);
  int sfd = accept(lfd, NULL, NULL);
  TEST(sfd >= 0);

  TEST(send(cfd, "ping", 4, 0) == 4);

  struct sockaddr_in src;
  socklen_t src_len = sizeof(src);
  char buf[8] = {0};
  TEST(recvfrom(sfd, buf, sizeof(buf), 0, (struct sockaddr *)&src, &src_len) ==
       4);
  TEST(memcmp(buf, "ping", 4) == 0);
  TEST(src_len == 0);

#ifdef __wasip2__
  // wget peeks at the response, then reads it through read(). Duplicates
  // share both the unread bytes and their readiness.
  TEST(send(cfd, "next", 4, 0) == 4);
  TEST(recv(sfd, buf, 4, MSG_PEEK) == 4);
  TEST(memcmp(buf, "next", 4) == 0);
  int copy = dup(sfd);
  TEST(copy >= 0);
  struct pollfd pfd = {.fd = copy, .events = POLLIN};
  TEST(poll(&pfd, 1, 0) == 1 && (pfd.revents & POLLIN));
  TEST(recv(copy, buf, 2, MSG_PEEK | MSG_DONTWAIT) == 2);
  TEST(memcmp(buf, "ne", 2) == 0);
  TEST(read(sfd, buf, 2) == 2);
  TEST(memcmp(buf, "ne", 2) == 0);
  TEST(recv(copy, buf, sizeof(buf), MSG_DONTWAIT) == 2);
  TEST(memcmp(buf, "xt", 2) == 0);
  TEST(recv(copy, buf, 1, MSG_PEEK | MSG_DONTWAIT) == -1 && errno == EAGAIN);
  TEST(close(copy) == 0);
#endif

  TEST(close(sfd) == 0);
  TEST(close(cfd) == 0);
  TEST(close(lfd) == 0);
  return t_status;
}
