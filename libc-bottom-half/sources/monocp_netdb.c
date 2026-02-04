#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wasi/api.h>
#include <wasi/monocp_socket.h>

#if defined(__wasip1__)

_Thread_local int h_errno = 0;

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

#define MONOCP_ADDR_FAMILY_IPV4 2
#define MONOCP_ADDR_FAMILY_IPV6 10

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

static int parse_service(const char *serv, int *port_out) {
  if (!serv) {
    *port_out = 0;
    return 0;
  }
  char *end = NULL;
  long port = strtol(serv, &end, 10);
  if (end && *end == '\0') {
    if (port < 0 || port > 65535)
      return EAI_SERVICE;
    *port_out = (int)port;
    return 0;
  }
  if (strcmp(serv, "http") == 0) {
    *port_out = 80;
    return 0;
  }
  if (strcmp(serv, "https") == 0) {
    *port_out = 443;
    return 0;
  }
  if (strcmp(serv, "ftp") == 0) {
    *port_out = 21;
    return 0;
  }
  return EAI_SERVICE;
}

static int add_addrinfo(int family, const void *addr_bytes, int port,
                        int socktype, const struct addrinfo *restrict hint,
                        struct addrinfo **restrict current,
                        struct addrinfo **restrict res) {
  if (hint) {
    if (hint->ai_family != AF_UNSPEC && hint->ai_family != family)
      return 0;
    if (hint->ai_socktype != 0 && hint->ai_socktype != socktype)
      return 0;
  }

  struct sockaddr *addr = NULL;
  socklen_t addrlen = 0;
  if (family == AF_INET) {
    addrlen = sizeof(struct sockaddr_in);
    struct sockaddr_in *sin = malloc(addrlen);
    if (!sin)
      return EAI_MEMORY;
    memset(sin, 0, addrlen);
    sin->sin_family = AF_INET;
    sin->sin_port = htons((uint16_t)port);
    memcpy(&sin->sin_addr, addr_bytes, 4);
    addr = (struct sockaddr *)sin;
  } else if (family == AF_INET6) {
    addrlen = sizeof(struct sockaddr_in6);
    struct sockaddr_in6 *sin6 = malloc(addrlen);
    if (!sin6)
      return EAI_MEMORY;
    memset(sin6, 0, addrlen);
    sin6->sin6_family = AF_INET6;
    sin6->sin6_port = htons((uint16_t)port);
    memcpy(&sin6->sin6_addr, addr_bytes, 16);
    addr = (struct sockaddr *)sin6;
  } else {
    return 0;
  }

  struct addrinfo *result = calloc(1, sizeof(struct addrinfo));
  if (!result) {
    free(addr);
    return EAI_MEMORY;
  }
  result->ai_family = family;
  result->ai_socktype = socktype;
  result->ai_protocol = IPPROTO_TCP;
  result->ai_addrlen = addrlen;
  result->ai_addr = addr;
  result->ai_next = NULL;

  if (*current) {
    (*current)->ai_next = result;
    *current = result;
  } else {
    *current = result;
    *res = result;
  }
  return 0;
}

static int add_localhost_addrs(int port, int socktype,
                               const struct addrinfo *restrict hint,
                               struct addrinfo **restrict res) {
  struct addrinfo *current = NULL;
  int ret = 0;
  uint8_t v4[4] = {127, 0, 0, 1};
  uint8_t v6[16] = {0};
  v6[15] = 1;
  ret = add_addrinfo(AF_INET, v4, port, socktype, hint, &current, res);
  if (ret != 0)
    return ret;
  ret = add_addrinfo(AF_INET6, v6, port, socktype, hint, &current, res);
  return ret;
}

int getaddrinfo(const char *restrict host, const char *restrict serv,
                const struct addrinfo *restrict hint,
                struct addrinfo **restrict res) {
  if (!res)
    return EAI_FAIL;
  *res = NULL;

  int port = 0;
  int ret = parse_service(serv, &port);
  if (ret != 0)
    return ret;

  int socktype = SOCK_STREAM;
  if (hint && hint->ai_socktype)
    socktype = hint->ai_socktype;

  if (!host || *host == '\0')
    host = "localhost";

  if (strcmp(host, "localhost") == 0) {
    ret = add_localhost_addrs(port, socktype, hint, res);
    return ret == 0 && *res ? 0 : (ret ? ret : EAI_NONAME);
  }

  struct in_addr ipv4;
  if (inet_pton(AF_INET, host, &ipv4) == 1) {
    struct addrinfo *current = NULL;
    ret = add_addrinfo(AF_INET, &ipv4, port, socktype, hint, &current, res);
    return ret == 0 && *res ? 0 : ret;
  }

  struct in6_addr ipv6;
  if (inet_pton(AF_INET6, host, &ipv6) == 1) {
    struct addrinfo *current = NULL;
    ret = add_addrinfo(AF_INET6, &ipv6, port, socktype, hint, &current, res);
    return ret == 0 && *res ? 0 : ret;
  }

  if (hint && (hint->ai_flags & AI_NUMERICHOST))
    return EAI_NONAME;

  uint32_t network;
  if (__wasilibc_monocp_get_network(&network) < 0)
    return EAI_SYSTEM;

  uint32_t resolver = 0;
  int32_t rc = __wasm_import_monocp_dns_resolve(
      (int32_t)network, (int32_t)(uintptr_t)host, (int32_t)strlen(host),
      (int32_t)(uintptr_t)&resolver);
  if (rc != 0) {
    errno = rc;
    return EAI_SYSTEM;
  }

  struct addrinfo *current = NULL;
  while (true) {
    monocp_sockaddr_t addr;
    uint32_t done = 0;
    rc = __wasm_import_monocp_dns_resolve_next(
        (int32_t)resolver, (int32_t)(uintptr_t)&addr,
        (int32_t)(uintptr_t)&done);
    if (rc != 0) {
      __wasm_import_monocp_dns_close((int32_t)resolver);
      freeaddrinfo(*res);
      errno = rc;
      return EAI_SYSTEM;
    }
    if (done)
      break;
    if (addr.family == MONOCP_ADDR_FAMILY_IPV4) {
      ret = add_addrinfo(AF_INET, addr.addr, port, socktype, hint, &current,
                         res);
    } else if (addr.family == MONOCP_ADDR_FAMILY_IPV6) {
      ret = add_addrinfo(AF_INET6, addr.addr, port, socktype, hint, &current,
                         res);
    } else {
      ret = 0;
    }
    if (ret != 0) {
      __wasm_import_monocp_dns_close((int32_t)resolver);
      freeaddrinfo(*res);
      return ret;
    }
  }

  __wasm_import_monocp_dns_close((int32_t)resolver);
  if (*res == NULL)
    return EAI_NONAME;
  return 0;
}

void freeaddrinfo(struct addrinfo *res) {
  while (res) {
    struct addrinfo *next = res->ai_next;
    free(res->ai_addr);
    free(res->ai_canonname);
    free(res);
    res = next;
  }
}

static int write_port(char *serv, socklen_t servlen, uint16_t port) {
  if (!serv || servlen == 0)
    return 0;
  int written = snprintf(serv, servlen, "%u", (unsigned)port);
  if (written < 0 || (socklen_t)written >= servlen)
    return EAI_OVERFLOW;
  return 0;
}

int getnameinfo(const struct sockaddr *sa, socklen_t salen,
                char *restrict host, socklen_t hostlen, char *restrict serv,
                socklen_t servlen, int flags) {
  (void)flags;
  if (!sa)
    return EAI_FAIL;
  if (sa->sa_family == AF_INET) {
    if (salen < sizeof(struct sockaddr_in))
      return EAI_FAMILY;
    const struct sockaddr_in *sin = (const struct sockaddr_in *)sa;
    if (host && hostlen > 0) {
      if (!inet_ntop(AF_INET, &sin->sin_addr, host, hostlen))
        return EAI_OVERFLOW;
    }
    return write_port(serv, servlen, ntohs(sin->sin_port));
  }
  if (sa->sa_family == AF_INET6) {
    if (salen < sizeof(struct sockaddr_in6))
      return EAI_FAMILY;
    const struct sockaddr_in6 *sin6 = (const struct sockaddr_in6 *)sa;
    if (host && hostlen > 0) {
      if (!inet_ntop(AF_INET6, &sin6->sin6_addr, host, hostlen))
        return EAI_OVERFLOW;
    }
    return write_port(serv, servlen, ntohs(sin6->sin6_port));
  }
  return EAI_FAMILY;
}

const char *gai_strerror(int code) {
  switch (code) {
  case 0:
    return "success";
  case EAI_BADFLAGS:
    return "bad flags";
  case EAI_NONAME:
    return "name or service not known";
  case EAI_AGAIN:
    return "temporary failure";
  case EAI_FAIL:
    return "permanent failure";
  case EAI_FAMILY:
    return "unsupported family";
  case EAI_SOCKTYPE:
    return "unsupported socktype";
  case EAI_SERVICE:
    return "service not supported";
  case EAI_MEMORY:
    return "out of memory";
  case EAI_SYSTEM:
    return "system error";
  case EAI_OVERFLOW:
    return "buffer overflow";
  default:
    return "unknown error";
  }
}

#endif
