#include "server_ping.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <framework/twindow.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef SOCKET socket_t;
typedef int socklen_type;
#define BAD_SOCKET INVALID_SOCKET
#define close_socket closesocket
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
typedef int socket_t;
typedef socklen_t socklen_type;
#define BAD_SOCKET (-1)
#define close_socket close
#endif

#include <stdatomic.h>

#define PROBE_THREAD_COUNT 8
#define ICMP_TIMEOUT_MS 800
#define TCP_TIMEOUT_MS 900

typedef struct probe_entry {
  int id;
  const char* ip;
  int port;
  bool dome;
  _Atomic int state;
  _Atomic int ms;
} probe_entry;

// Public endpoints first, BattleDome after: index math relies on that order.
static probe_entry entries[] = {
    {6129, "15.204.212.200", 443, false},
    {7870, "15.204.212.200", 444, false},
    {4863, "15.204.212.200", 475, false},
    {8335, "15.204.213.229", 443, false},
    {2740, "15.204.213.229", 444, false},
    {8472, "15.204.213.229", 475, false},
    {6250, "15.235.216.115", 443, false},
    {5315, "15.235.216.115", 444, false},
    {2928, "15.235.216.115", 475, false},
    {8597, "15.235.216.150", 443, false},
    {4924, "15.235.216.150", 444, false},
    {6050, "15.235.216.150", 475, false},
    {7460, "15.235.218.24", 443, false},
    {2220, "15.235.218.24", 444, false},
    {2065, "15.235.218.24", 475, false},
    {9259, "23.29.125.178", 443, false},
    {8400, "23.29.125.178", 444, false},
    {7711, "23.29.125.178", 475, false},
    {9566, "23.227.195.74", 443, false},
    {4164, "23.227.195.74", 444, false},
    {2761, "23.227.195.74", 475, false},
    {9121, "45.158.39.98", 443, false},
    {9119, "45.158.39.98", 444, false},
    {6564, "45.158.39.98", 475, false},
    {2819, "45.158.39.114", 443, false},
    {5196, "45.158.39.114", 444, false},
    {8880, "45.158.39.114", 475, false},
    {5674, "45.158.39.122", 443, false},
    {5671, "45.158.39.122", 444, false},
    {2484, "45.158.39.122", 475, false},
    {9329, "51.161.208.162", 443, false},
    {4305, "51.161.208.162", 444, false},
    {2292, "51.161.208.162", 475, false},
    {6698, "51.161.209.120", 443, false},
    {7531, "51.161.209.120", 444, false},
    {5728, "51.161.209.120", 475, false},
    {3394, "57.128.20.155", 443, false},
    {2689, "57.128.20.155", 444, false},
    {3603, "57.128.20.155", 475, false},
    {4368, "57.128.202.109", 443, false},
    {5574, "57.128.202.109", 444, false},
    {3336, "57.128.202.109", 475, false},
    {4646, "57.128.202.110", 443, false},
    {7707, "57.128.202.110", 444, false},
    {6377, "57.128.202.110", 475, false},
    {6117, "57.128.202.111", 443, false},
    {9163, "57.128.202.111", 444, false},
    {4622, "57.128.202.111", 475, false},
    {9637, "57.129.37.42", 443, false},
    {4263, "57.129.37.42", 444, false},
    {5608, "57.129.37.42", 475, false},
    {6934, "57.129.37.44", 443, false},
    {2407, "57.129.37.44", 444, false},
    {8255, "57.129.37.44", 475, false},
    {3281, "66.165.238.34", 443, false},
    {4371, "66.165.238.34", 444, false},
    {8344, "66.165.238.34", 475, false},
    {7563, "92.222.100.202", 443, false},
    {7806, "92.222.100.202", 444, false},
    {5834, "92.222.100.202", 475, false},
    {6596, "92.222.100.203", 443, false},
    {9893, "92.222.100.203", 444, false},
    {8039, "92.222.100.203", 475, false},
    {5362, "94.20.222.150", 443, false},
    {4490, "94.20.222.150", 444, false},
    {7901, "94.20.222.150", 475, false},
    {3833, "95.216.38.155", 443, false},
    {3215, "95.216.38.155", 444, false},
    {4192, "95.216.38.155", 475, false},
    {4617, "95.216.39.140", 443, false},
    {3739, "95.216.39.140", 444, false},
    {5188, "95.216.39.140", 475, false},
    {6873, "95.216.39.141", 443, false},
    {3082, "95.216.39.141", 444, false},
    {7989, "95.216.39.141", 475, false},
    {8492, "102.218.213.17", 443, false},
    {7376, "102.218.213.17", 444, false},
    {7720, "102.218.213.17", 475, false},
    {7539, "103.4.29.17", 443, false},
    {7380, "103.4.29.17", 444, false},
    {8966, "103.4.29.17", 475, false},
    {4116, "107.155.76.138", 443, false},
    {7771, "107.155.76.138", 444, false},
    {6383, "107.155.76.138", 475, false},
    {8920, "107.155.83.170", 443, false},
    {8070, "107.155.83.170", 444, false},
    {6211, "107.155.83.170", 475, false},
    {2497, "107.155.98.194", 443, false},
    {3619, "107.155.98.194", 444, false},
    {4614, "107.155.98.194", 475, false},
    {3402, "107.155.103.54", 443, false},
    {2260, "107.155.103.54", 444, false},
    {7628, "107.155.103.54", 475, false},
    {8678, "135.125.74.228", 443, false},
    {4369, "135.125.74.228", 444, false},
    {8908, "135.125.74.228", 475, false},
    {5443, "135.125.74.229", 443, false},
    {9668, "135.125.74.229", 444, false},
    {4886, "135.125.74.229", 475, false},
    {9051, "135.125.74.230", 443, false},
    {8145, "135.125.74.230", 444, false},
    {2550, "135.125.74.230", 475, false},
    {5535, "144.168.36.90", 443, false},
    {7317, "144.168.36.90", 444, false},
    {4513, "144.168.36.90", 475, false},
    {2817, "144.168.36.194", 443, false},
    {4292, "144.168.36.194", 444, false},
    {4917, "144.168.36.194", 475, false},
    {6029, "148.113.20.151", 443, false},
    {8828, "148.113.20.151", 444, false},
    {4817, "148.113.20.151", 475, false},
    {5866, "162.19.235.91", 443, false},
    {8902, "162.19.235.91", 444, false},
    {2869, "162.19.235.91", 475, false},
    {6041, "181.41.140.146", 443, false},
    {8848, "181.41.140.146", 444, false},
    {4219, "181.41.140.146", 475, false},
    {8979, "181.41.140.170", 443, false},
    {4571, "181.41.140.170", 444, false},
    {6561, "181.41.140.170", 475, false},
    {7031, "181.41.140.178", 443, false},
    {8127, "181.41.140.178", 444, false},
    {9178, "181.41.140.178", 475, false},
    {6644, "185.199.38.101", 443, false},
    {3586, "185.199.38.101", 444, false},
    {5399, "185.199.38.101", 475, false},
    {9437, "192.211.52.146", 443, false},
    {5724, "192.211.52.146", 444, false},
    {7477, "192.211.52.146", 475, false},
    {4620, "198.244.228.230", 443, false},
    {2819, "198.244.228.230", 444, false},
    {5271, "198.244.228.230", 475, false},
    {5651, "198.244.231.35", 443, false},
    {6622, "198.244.231.35", 444, false},
    {3442, "198.244.231.35", 475, false},
    {2207, "213.159.5.171", 443, false},
    {7490, "213.159.5.171", 444, false},
    {4442, "213.159.5.171", 475, false},
    {3088, "217.138.162.194", 443, false},
    {9670, "217.138.162.194", 444, false},
    {9706, "217.138.162.194", 475, false},

    {-1, "139.84.170.60", 444, true},
    {-1, "45.76.102.107", 444, true},
    {-1, "206.206.76.190", 444, true},
    {-1, "51.91.19.175", 444, true},
    {-1, "206.221.176.241", 444, true},
    {-1, "45.77.5.207", 442, true},
    {-1, "216.128.169.33", 444, true},
};

#define PUBLIC_SERVER_COUNT 141
#define DOME_SERVER_COUNT 7
#define ENTRY_COUNT (PUBLIC_SERVER_COUNT + DOME_SERVER_COUNT)

_Static_assert(sizeof(entries) / sizeof(entries[0]) == ENTRY_COUNT,
               "server table does not match the declared counts");

static _Atomic int next_entry;
static _Atomic int active_workers;
static bool started;

static const char* dome_names[DOME_SERVER_COUNT] = {
    "IN BATTLEFOME", "JP BATTLEFOME", "SG BATTLEFOME", "EU BATTLEFOME",
    "US BATTLEFOME", "US BATTLEFOME / West Coast", "BR BATTLEFOME"};

// Last sweep, kept in the app data dir so entering the list does not ping
// every endpoint again. This is not the Vulkan pipeline cache.
#define SERVER_CACHE_FILE "servers.dat"
#define SERVER_CACHE_MAGIC 0x52534C56u  // "VLSR"
#define SERVER_CACHE_VERSION 1u

typedef struct server_cache_header {
  uint32_t magic;
  uint32_t version;
  uint32_t count;
} server_cache_header;

typedef struct server_cache_entry {
  char ip[16];
  int32_t port;
  int32_t state;
  int32_t ms;
} server_cache_entry;

static bool cache_loaded;
static bool cache_saved;
static char cache_path[512];

static uint64_t now_ms(void) {
#ifdef _WIN32
  return (uint64_t)GetTickCount64();
#else
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
#endif
}

static unsigned long process_id(void) {
#ifdef _WIN32
  return (unsigned long)GetCurrentProcessId();
#else
  return (unsigned long)getpid();
#endif
}

static void set_nonblocking(socket_t fd) {
#ifdef _WIN32
  u_long mode = 1;
  ioctlsocket(fd, FIONBIO, &mode);
#else
  int flags = fcntl(fd, F_GETFL, 0);
  if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
#endif
}

static bool make_addr(const char* ip, int port, struct sockaddr_in* addr) {
  memset(addr, 0, sizeof(*addr));
  addr->sin_family = AF_INET;
  addr->sin_port = htons((uint16_t)port);
  return inet_pton(AF_INET, ip, &addr->sin_addr) == 1;
}

static uint16_t icmp_checksum(const void* data, size_t len) {
  const uint16_t* words = (const uint16_t*)data;
  uint32_t sum = 0;
  while (len > 1) {
    sum += *words++;
    len -= 2;
  }
  if (len) sum += *(const uint8_t*)words;
  while (sum >> 16) sum = (sum & 0xffff) + (sum >> 16);
  return (uint16_t)~sum;
}

// Returns the round trip in ms, -1 when the host did not answer, and -2 when
// this platform does not allow ICMP sockets (the caller then skips phase 1).
static int icmp_ping(const char* ip, int timeout_ms) {
  bool raw = false;
  socket_t fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_ICMP);
  if (fd == BAD_SOCKET) {
    fd = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    raw = true;
  }
  if (fd == BAD_SOCKET) return -2;

  struct sockaddr_in target;
  if (!make_addr(ip, 0, &target)) {
    close_socket(fd);
    return -2;
  }

  struct {
    uint8_t type;
    uint8_t code;
    uint16_t checksum;
    uint16_t id;
    uint16_t seq;
  } packet = {.type = 8,
              .code = 0,
              .checksum = 0,
              .id = (uint16_t)process_id(),
              .seq = 1};
  packet.checksum = icmp_checksum(&packet, sizeof(packet));

  uint64_t sent = now_ms();
  if (sendto(fd, (const char*)&packet, sizeof(packet), 0,
             (struct sockaddr*)&target, (socklen_type)sizeof(target)) < 0) {
    close_socket(fd);
    return -2;
  }

  for (;;) {
    int left = timeout_ms - (int)(now_ms() - sent);
    if (left <= 0) break;
    fd_set readable;
    FD_ZERO(&readable);
    FD_SET(fd, &readable);
    struct timeval tv = {.tv_sec = left / 1000,
                        .tv_usec = (left % 1000) * 1000};
#ifdef _WIN32
    int selected = select(0, &readable, NULL, NULL, &tv);
#else
    int selected = select(fd + 1, &readable, NULL, NULL, &tv);
#endif
    if (selected <= 0) break;

    char buffer[512];
    struct sockaddr_in from;
    socklen_type from_len = (socklen_type)sizeof(from);
    int received =
        (int)recvfrom(fd, (char*)buffer, (int)sizeof(buffer), 0,
                      (struct sockaddr*)&from, &from_len);
    if (received <= 0) continue;
    if (from.sin_addr.s_addr != target.sin_addr.s_addr) continue;

    int offset = raw ? (buffer[0] & 0x0f) * 4 : 0;
    if (received <= offset) continue;
    if ((uint8_t)buffer[offset] != 0) continue;  // 0 = echo reply

    int rtt = (int)(now_ms() - sent);
    close_socket(fd);
    return rtt;
  }

  close_socket(fd);
  return -1;
}

// Non-blocking connect to one port. Returns the latency in ms on success.
static bool tcp_ping(const char* ip, int port, int timeout_ms, int* out_ms) {
  struct sockaddr_in target;
  if (!make_addr(ip, port, &target)) return false;
  socket_t fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd == BAD_SOCKET) return false;
  set_nonblocking(fd);

  uint64_t started = now_ms();
  int result =
      connect(fd, (struct sockaddr*)&target, (socklen_type)sizeof(target));
  if (result == 0) {
    *out_ms = 0;
    close_socket(fd);
    return true;
  }
#ifdef _WIN32
  bool in_progress = WSAGetLastError() == WSAEWOULDBLOCK;
#else
  bool in_progress = errno == EINPROGRESS;
#endif
  if (!in_progress) {
    close_socket(fd);
    return false;
  }

  bool ok = false;
  uint64_t deadline = started + (uint64_t)timeout_ms;
  for (;;) {
    int left = (int)(deadline - now_ms());
    if (left <= 0) break;
    fd_set writable;
    fd_set errors;
    FD_ZERO(&writable);
    FD_ZERO(&errors);
    FD_SET(fd, &writable);
    FD_SET(fd, &errors);
    struct timeval tv = {.tv_sec = left / 1000,
                        .tv_usec = (left % 1000) * 1000};
#ifdef _WIN32
    int selected = select(0, NULL, &writable, &errors, &tv);
#else
    int selected = select((int)fd + 1, NULL, &writable, &errors, &tv);
#endif
    if (selected <= 0) break;
    if (!FD_ISSET(fd, &writable) && !FD_ISSET(fd, &errors)) continue;

    int error = 0;
    socklen_type error_len = (socklen_type)sizeof(error);
    getsockopt(fd, SOL_SOCKET, SO_ERROR, (char*)&error, &error_len);
    if (error == 0) {
      *out_ms = (int)(now_ms() - started);
      ok = true;
    }
    break;
  }

  close_socket(fd);
  return ok;
}

static void probe_worker(void) {
  for (;;) {
    int index = atomic_fetch_add_explicit(&next_entry, 1, memory_order_relaxed);
    if (index >= ENTRY_COUNT) break;
    probe_entry* entry = &entries[index];

    int icmp = icmp_ping(entry->ip, ICMP_TIMEOUT_MS);
    if (icmp == -1) {  // phase 1 failed: discard
      atomic_store_explicit(&entry->state, PING_DEAD, memory_order_relaxed);
      continue;
    }
    // icmp == -2: no ICMP permission here, go straight to the TCP check.
    int ms = -1;
    bool ok = tcp_ping(entry->ip, entry->port, TCP_TIMEOUT_MS, &ms);
    if (ok) {
      atomic_store_explicit(&entry->ms, ms, memory_order_relaxed);
      atomic_store_explicit(&entry->state, PING_OK, memory_order_relaxed);
    } else {
      atomic_store_explicit(&entry->state, PING_DEAD, memory_order_relaxed);
    }
  }
  // acq_rel chains the workers: the final decrement publishes every result
  // written by the previous workers to the thread that sees 0.
  atomic_fetch_sub_explicit(&active_workers, 1, memory_order_acq_rel);
}

#ifdef _WIN32
static DWORD WINAPI worker_entry(LPVOID arg) {
  (void)arg;
  probe_worker();
  return 0;
}
static void start_worker(void) {
  HANDLE thread = CreateThread(NULL, 0, worker_entry, NULL, 0, NULL);
  if (thread)
    CloseHandle(thread);
  else
    atomic_fetch_sub(&active_workers, 1);
}
#else
static void* worker_entry(void* arg) {
  (void)arg;
  probe_worker();
  return NULL;
}
static void start_worker(void) {
  pthread_t thread;
  if (pthread_create(&thread, NULL, worker_entry, NULL) == 0)
    pthread_detach(thread);
  else
    atomic_fetch_sub(&active_workers, 1);
}
#endif

static const char* server_cache_path(void) {
  if (cache_path[0] != '\0') return cache_path;
  char* pref = tget_pref_path("vlither", "nolimits");
  if (!pref) return NULL;
  snprintf(cache_path, sizeof(cache_path), "%s%s", pref, SERVER_CACHE_FILE);
  tfree_file(pref);
  return cache_path;
}

static bool load_server_cache(void) {
  const char* path = server_cache_path();
  if (!path) return false;
  size_t size = 0;
  void* data = tload_file(path, &size);
  if (!data) return false;

  bool ok = false;
  server_cache_header header;
  if (size >= sizeof(header)) {
    memcpy(&header, data, sizeof(header));
    size_t needed =
        sizeof(header) + (size_t)header.count * sizeof(server_cache_entry);
    if (header.magic == SERVER_CACHE_MAGIC &&
        header.version == SERVER_CACHE_VERSION &&
        header.count == ENTRY_COUNT && size >= needed) {
      ok = true;
      const server_cache_entry* cached =
          (const server_cache_entry*)((const uint8_t*)data + sizeof(header));
      for (int i = 0; i < ENTRY_COUNT && ok; i++) {
        ok = false;
        for (int j = 0; j < ENTRY_COUNT; j++) {
          if (entries[j].port == cached[i].port &&
              strcmp(entries[j].ip, cached[i].ip) == 0) {
            atomic_store(&entries[j].state, cached[i].state);
            atomic_store(&entries[j].ms, cached[i].ms);
            ok = true;
            break;
          }
        }
      }
    }
  }
  tfree_file(data);
  return ok;
}

static void save_server_cache(void) {
  const char* path = server_cache_path();
  if (!path) return;
  size_t size = sizeof(server_cache_header) +
                (size_t)ENTRY_COUNT * sizeof(server_cache_entry);
  server_cache_header* header = malloc(size);
  if (!header) return;
  header->magic = SERVER_CACHE_MAGIC;
  header->version = SERVER_CACHE_VERSION;
  header->count = ENTRY_COUNT;
  server_cache_entry* cached = (server_cache_entry*)(header + 1);
  for (int i = 0; i < ENTRY_COUNT; i++) {
    snprintf(cached[i].ip, sizeof(cached[i].ip), "%s", entries[i].ip);
    cached[i].port = entries[i].port;
    cached[i].state =
        atomic_load_explicit(&entries[i].state, memory_order_relaxed);
    cached[i].ms = atomic_load_explicit(&entries[i].ms, memory_order_relaxed);
  }
  tsave_file(path, header, size);
  free(header);
}

void server_ping_start(void) {
#ifdef _WIN32
  static bool wsa_started;
  if (!wsa_started) {
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
    wsa_started = true;
  }
#endif
  if (started) return;
  started = true;
  if (load_server_cache()) {
    cache_loaded = true;
    cache_saved = true;
    return;
  }
  server_ping_refresh();
}

void server_ping_update(void) {
  if (!started || cache_saved) return;
  if (atomic_load_explicit(&active_workers, memory_order_acquire) != 0) return;
  save_server_cache();
  cache_saved = true;
}

bool server_ping_from_cache(void) { return cache_loaded; }

void server_ping_refresh(void) {
  if (atomic_load_explicit(&active_workers, memory_order_acquire) != 0) return;
  for (int i = 0; i < ENTRY_COUNT; i++) {
    atomic_store(&entries[i].state, PING_PENDING);
    atomic_store(&entries[i].ms, -1);
  }
  cache_loaded = false;
  cache_saved = false;
  atomic_store(&next_entry, 0);
  atomic_store(&active_workers, PROBE_THREAD_COUNT);
  for (int i = 0; i < PROBE_THREAD_COUNT; i++) start_worker();
}

bool server_ping_in_progress(void) {
  return atomic_load_explicit(&active_workers, memory_order_acquire) != 0;
}

float server_ping_progress(void) {
  int done = 0;
  for (int i = 0; i < ENTRY_COUNT; i++)
    if (atomic_load_explicit(&entries[i].state, memory_order_relaxed) !=
        PING_PENDING)
      done++;
  return (float)done / (float)ENTRY_COUNT;
}

int server_ping_found(bool dome) {
  int base = dome ? PUBLIC_SERVER_COUNT : 0;
  int count = dome ? DOME_SERVER_COUNT : PUBLIC_SERVER_COUNT;
  int found = 0;
  for (int i = 0; i < count; i++) {
    probe_entry* entry = &entries[base + i];
    if (atomic_load_explicit(&entry->state, memory_order_relaxed) == PING_OK)
      found++;
  }
  return found;
}

int server_ping_total(bool dome) {
  return dome ? DOME_SERVER_COUNT : PUBLIC_SERVER_COUNT;
}

bool server_ping_get(bool dome, int index, pinged_server* out) {
  int base = dome ? PUBLIC_SERVER_COUNT : 0;
  int count = dome ? DOME_SERVER_COUNT : PUBLIC_SERVER_COUNT;
  if (index < 0 || index >= count) return false;
  probe_entry* entry = &entries[base + index];
  out->id = entry->id;
  out->ip = entry->ip;
  out->dome = entry->dome;
  out->state = (ping_state)atomic_load_explicit(&entry->state,
                                               memory_order_acquire);
  out->ms = atomic_load_explicit(&entry->ms, memory_order_relaxed);
  out->port = entry->port;
  out->name = dome ? dome_names[index] : NULL;
  return true;
}
