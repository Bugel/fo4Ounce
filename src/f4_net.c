// winhttp, ws2_32 (by number) and iphlpapi: there is no network. Bethesda.net's client, the Pip-Boy companion app and Havok's debugger get clean errors at
// once and stay off. Sockets cannot be made, so nothing else is ever asked with a real one.
// STUB, on purpose: lost are Creation Club, mods from Bethesda.net and the companion app.
#include "f4_dev.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
uint32_t w_GetLastError(void);
#define NO_NET(v) do { f4_set_error(10050); return v; } while (0)     // the network is down
#define NO_SOCKET(v) do { f4_set_error(10038); return v; } while (0)  // that is no socket
#define NO_NAME(v) do { f4_set_error(12007); return v; } while (0)    // WinHTTP: the server's name was not found
API void *w_WinHttpOpen(const uint16_t *agent, uint32_t access, const uint16_t *proxy, const uint16_t *bypass, uint32_t flags) { NO_NAME(NULL); }
API void *w_WinHttpConnect(void *s, const uint16_t *name, uint16_t port, uint32_t r) { NO_NAME(NULL); }
API void *w_WinHttpOpenRequest(void *c, const uint16_t *verb, const uint16_t *path, const uint16_t *ver, const uint16_t *ref, const uint16_t **types, uint32_t flags) { NO_NAME(NULL); }
API int w_WinHttpCloseHandle(void *h) { return 1; }
API void *w_WinHttpSetStatusCallback(void *h, void *fn, uint32_t flags, uint64_t r) { return (void *)(intptr_t)-1; }
API int w_WinHttpSetTimeouts(void *h, int a, int b, int c, int d) { NO_NAME(0); }
API int w_WinHttpSetOption(void *h, uint32_t o, void *v, uint32_t n) { NO_NAME(0); }
API int w_WinHttpSendRequest(void *h, const uint16_t *head, uint32_t n, void *opt, uint32_t on, uint32_t total, uint64_t ctx) { NO_NAME(0); }
API int w_WinHttpReceiveResponse(void *h, void *r) { NO_NAME(0); }
API int w_WinHttpAddRequestHeaders(void *h, const uint16_t *s, uint32_t n, uint32_t f) { NO_NAME(0); }
API int w_WinHttpQueryHeaders(void *h, uint32_t what, const uint16_t *name, void *to, uint32_t *n, uint32_t *i) { NO_NAME(0); }
API int w_WinHttpQueryDataAvailable(void *h, uint32_t *n) { if (n) *n = 0; NO_NAME(0); }
API int w_WinHttpReadData(void *h, void *to, uint32_t n, uint32_t *got) { if (got) *got = 0; NO_NAME(0); }
API int w_WinHttpWriteData(void *h, const void *p, uint32_t n, uint32_t *did) { if (did) *did = 0; NO_NAME(0); }
API uint32_t w_GetAdaptersAddresses(uint32_t family, uint32_t flags, void *r, void *to, uint32_t *size) { return 232; }   // no data: the caller does without

typedef struct { uint16_t family, port; uint32_t ip; uint8_t zero[8]; } address;
typedef struct addrinfo16 { int32_t flags, family, type, protocol; uint64_t len; uint16_t *name; address *addr; struct addrinfo16 *next; } addrinfo16;
static uint16_t swap2(uint16_t v) { return v << 8 | v >> 8; }
API int w_ws2_32_115(uint16_t v, uint8_t *data) { if (data) { memset(data, 0, 408); data[0] = v; data[1] = v >> 8; data[2] = 2; data[3] = 2; } return 0; }   // WSAStartup
API int w_ws2_32_116(void) { return 0; }                                                                // WSACleanup
API int w_ws2_32_111(void) { return (int)w_GetLastError(); }                                            // WSAGetLastError
API uint64_t w_ws2_32_23(int family, int type, int protocol) { NO_NET(~0ull); }                         // socket
API uint64_t w_WSASocketW(int family, int type, int protocol, void *info, uint32_t group, uint32_t flags) { NO_NET(~0ull); }
API uint64_t w_ws2_32_1(uint64_t s, void *a, int *n) { NO_SOCKET(~0ull); }                              // accept
API int w_ws2_32_2(uint64_t s, const void *a, int n) { NO_SOCKET(-1); }                                 // bind
API int w_ws2_32_3(uint64_t s) { NO_SOCKET(-1); }                                                       // closesocket
API int w_ws2_32_4(uint64_t s, const void *a, int n) { NO_SOCKET(-1); }                                 // connect
API int w_ws2_32_6(uint64_t s, void *a, int *n) { NO_SOCKET(-1); }                                      // getsockname
API uint32_t w_ws2_32_8(uint32_t v) { return __builtin_bswap32(v); }                                    // htonl
API uint16_t w_ws2_32_9(uint16_t v) { return swap2(v); }                                                // htons
API int w_ws2_32_10(uint64_t s, int32_t cmd, uint32_t *v) { NO_SOCKET(-1); }                            // ioctlsocket
API uint32_t w_ws2_32_11(const char *t) { unsigned a, b, c, d; return t && sscanf(t, "%u.%u.%u.%u", &a, &b, &c, &d) == 4 && a < 256 && b < 256 && c < 256 && d < 256 ? a | b << 8 | c << 16 | d << 24 : ~0u; }   // inet_addr
API char *w_ws2_32_12(uint32_t ip) { static __thread char t[16]; snprintf(t, sizeof t, "%u.%u.%u.%u", ip & 255, ip >> 8 & 255, ip >> 16 & 255, ip >> 24); return t; }   // inet_ntoa
API int w_ws2_32_13(uint64_t s, int n) { NO_SOCKET(-1); }                                               // listen
API uint32_t w_ws2_32_14(uint32_t v) { return __builtin_bswap32(v); }                                   // ntohl
API uint16_t w_ws2_32_15(uint16_t v) { return swap2(v); }                                               // ntohs
API int w_ws2_32_16(uint64_t s, void *p, int n, int f) { NO_SOCKET(-1); }                               // recv
API int w_ws2_32_17(uint64_t s, void *p, int n, int f, void *a, int *an) { NO_SOCKET(-1); }             // recvfrom
API int w_ws2_32_19(uint64_t s, const void *p, int n, int f) { NO_SOCKET(-1); }                         // send
API int w_ws2_32_20(uint64_t s, const void *p, int n, int f, const void *a, int an) { NO_SOCKET(-1); }  // sendto
API int w_ws2_32_21(uint64_t s, int l, int o, const void *v, int n) { NO_SOCKET(-1); }                  // setsockopt
API int w_ws2_32_22(uint64_t s, int how) { NO_SOCKET(-1); }                                             // shutdown
API int w_ws2_32_18(int n, void *r, void *w, void *e, const int32_t *t)                                 // select. The time to wait is kept, up to 50 ms: threads that wait in a loop must not take a processor
{
    if (t && (t[0] > 0 || t[1] > 0)) { int32_t us = t[0] > 0 || t[1] > 50000 ? 50000 : t[1]; struct timespec s = {0, us * 1000l}; nanosleep(&s, NULL); }
    NO_SOCKET(-1);
}
API int w_ws2_32_151(uint64_t s, void *set) { return 0; }                                               // __WSAFDIsSet
API int w_ws2_32_101(uint64_t s, void *w, uint32_t m, int32_t e) { NO_SOCKET(-1); }                     // WSAAsyncSelect
API void *w_ws2_32_52(const char *n) { f4_set_error(11001); return NULL; }                              // gethostbyname
API int w_ws2_32_57(char *to, int n) { if (!to || n < 7) { f4_set_error(10014); return -1; } strcpy(to, "switch"); return 0; }   // gethostname
API int w_GetAddrInfoW(const uint16_t *node, const uint16_t *service, const addrinfo16 *h, addrinfo16 **out)   // the companion's code uses the answer without a look at the result, so "any address of this machine" is answered
{
    if (out) *out = NULL; if (node || !out) { f4_set_error(11001); return 11001; }
    addrinfo16 *a = calloc(1, sizeof *a + sizeof(address)); if (!a) return 8; uint32_t port = 0; for (; service && *service >= '0' && *service <= '9'; service++) port = port * 10 + *service - '0';
    a->family = 2; a->type = h ? h->type : 1; a->protocol = h ? h->protocol : 6; a->len = sizeof(address); a->addr = (address *)(a + 1); a->addr->family = 2; a->addr->port = swap2(port); *out = a; return 0;
}
API void w_FreeAddrInfoW(addrinfo16 *a) { free(a); }
