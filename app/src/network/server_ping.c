#include "server_ping.h"
#include "server_bootstrap.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <framework/twindow.h>

#ifdef __ANDROID__
#include <jni.h>
extern JNIEnv* tandroid_jni_env(void);
extern void tandroid_jni_env_release(JNIEnv* env);
extern jobject tandroid_activity(void);
#endif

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
#define TCP_TIMEOUT_MS 900
#define MAX_PUBLIC_SERVERS 512
#define DOME_SERVER_COUNT 7
#define BOOTSTRAP_URL "https://slither.io/i80124m.txt"

typedef struct probe_entry {
  int id;
  char ip[16];
  int port;
  bool dome;
  _Atomic int state;
  _Atomic int ms;
} probe_entry;

static probe_entry public_entries[MAX_PUBLIC_SERVERS];
static int public_count;
static _Atomic int active_public_count;

static probe_entry dome_entries[DOME_SERVER_COUNT] = {
    {-1, "139.84.170.60", 444, true},
    {-1, "45.76.102.107", 444, true},
    {-1, "206.206.76.190", 444, true},
    {-1, "51.91.19.175", 444, true},
    {-1, "206.221.176.241", 444, true},
    {-1, "45.77.5.207", 442, true},
    {-1, "216.128.169.33", 444, true},
};

static const char* dome_names[DOME_SERVER_COUNT] = {
    "IN BATTLEFOME", "JP BATTLEFOME", "SG BATTLEFOME", "EU BATTLEFOME",
    "US BATTLEFOME", "US BATTLEFOME / West Coast", "BR BATTLEFOME"};

#ifdef _WIN32
static CRITICAL_SECTION entries_lock;
static bool entries_lock_init;
static void lock_entries(void) {
  if (!entries_lock_init) {
    InitializeCriticalSection(&entries_lock);
    entries_lock_init = true;
  }
  EnterCriticalSection(&entries_lock);
}
static void unlock_entries(void) { LeaveCriticalSection(&entries_lock); }
#else
static pthread_mutex_t entries_lock = PTHREAD_MUTEX_INITIALIZER;
static void lock_entries(void) { pthread_mutex_lock(&entries_lock); }
static void unlock_entries(void) { pthread_mutex_unlock(&entries_lock); }
#endif

static _Atomic int next_entry;
static _Atomic int active_workers;
static _Atomic int sweep_total;
static bool started;

#define SERVER_CACHE_FILE "servers.dat"
#define SERVER_CACHE_MAGIC 0x52534C56u
#define SERVER_CACHE_VERSION 3u

typedef struct server_cache_header {
  uint32_t magic;
  uint32_t version;
  uint32_t count;
} server_cache_header;

typedef struct server_cache_entry {
  int32_t id;
  char ip[16];
  int32_t port;
  int32_t dome;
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

static bool tcp_ping(const char* ip, int port, int timeout_ms, int* out_ms) {
  struct sockaddr_in target;
  if (!make_addr(ip, port, &target)) return false;
  socket_t fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd == BAD_SOCKET) return false;
  set_nonblocking(fd);

  uint64_t start = now_ms();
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
  uint64_t deadline = start + (uint64_t)timeout_ms;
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
      *out_ms = (int)(now_ms() - start);
      ok = true;
    }
    break;
  }

  close_socket(fd);
  return ok;
}

static int fetch_bootstrap_servers(bootstrap_server* out, int max_out) {
#ifdef __ANDROID__
  JNIEnv* jni = tandroid_jni_env();
  jobject activity = tandroid_activity();
  if (!jni || !activity) {
    if (jni) tandroid_jni_env_release(jni);
    return 0;
  }

  int count = 0;
  jclass cls = NULL;
  jmethodID method = NULL;
  jstring url = NULL;
  jbyteArray bytes = NULL;
  char* raw = NULL;

  cls = (*jni)->GetObjectClass(jni, activity);
  if (!cls || (*jni)->ExceptionCheck(jni)) goto cleanup;
  method =
      (*jni)->GetMethodID(jni, cls, "fetchUrlBytes", "(Ljava/lang/String;)[B");
  if (!method || (*jni)->ExceptionCheck(jni)) goto cleanup;
  url = (*jni)->NewStringUTF(jni, BOOTSTRAP_URL);
  if (!url || (*jni)->ExceptionCheck(jni)) goto cleanup;

  bytes = (jbyteArray)(*jni)->CallObjectMethod(jni, activity, method, url);
  if ((*jni)->ExceptionCheck(jni) || !bytes) goto cleanup;

  jsize len = (*jni)->GetArrayLength(jni, bytes);
  if (len <= 0) goto cleanup;
  raw = malloc((size_t)len);
  if (!raw) goto cleanup;
  (*jni)->GetByteArrayRegion(jni, bytes, 0, len, (jbyte*)raw);
  if ((*jni)->ExceptionCheck(jni)) goto cleanup;

  count = server_bootstrap_parse(raw, (size_t)len, out, max_out, true);

cleanup:
  if ((*jni)->ExceptionCheck(jni)) (*jni)->ExceptionClear(jni);
  free(raw);
  if (bytes) (*jni)->DeleteLocalRef(jni, bytes);
  if (url) (*jni)->DeleteLocalRef(jni, url);
  if (cls) (*jni)->DeleteLocalRef(jni, cls);
  tandroid_jni_env_release(jni);
  return count;
#else
  (void)out;
  (void)max_out;
  return 0;
#endif
}

static probe_entry* entry_at(int index, int pub_n) {
  if (index < pub_n) return &public_entries[index];
  int dome_idx = index - pub_n;
  if (dome_idx >= 0 && dome_idx < DOME_SERVER_COUNT)
    return &dome_entries[dome_idx];
  return NULL;
}

static void probe_worker(void) {
  int total = atomic_load_explicit(&sweep_total, memory_order_acquire);
  int pub_n = atomic_load_explicit(&active_public_count, memory_order_acquire);
  for (;;) {
    int index = atomic_fetch_add_explicit(&next_entry, 1, memory_order_relaxed);
    if (index >= total) break;
    probe_entry* entry = entry_at(index, pub_n);
    if (!entry) break;

    char ip[16];
    int ping_port;
    lock_entries();
    memcpy(ip, entry->ip, sizeof(ip));
    ping_port = entry->dome ? entry->port : 81;
    unlock_entries();

    int ms = -1;
    bool ok = tcp_ping(ip, ping_port, TCP_TIMEOUT_MS, &ms);
    if (ok) {
      atomic_store_explicit(&entry->ms, ms, memory_order_relaxed);
      atomic_store_explicit(&entry->state, PING_OK, memory_order_relaxed);
    } else {
      atomic_store_explicit(&entry->state, PING_DEAD, memory_order_relaxed);
    }
  }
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

static void bootstrap_and_probe(void) {
  bootstrap_server* fetched =
      malloc((size_t)MAX_PUBLIC_SERVERS * sizeof(bootstrap_server));
  int fetched_count = 0;
  if (fetched) {
    fetched_count = fetch_bootstrap_servers(fetched, MAX_PUBLIC_SERVERS);
  }

  lock_entries();
  if (fetched_count > 0) {
    for (int i = 0; i < fetched_count; i++) {
      public_entries[i].id = fetched[i].id;
      memcpy(public_entries[i].ip, fetched[i].ip, sizeof(public_entries[i].ip));
      public_entries[i].port = fetched[i].port;
      public_entries[i].dome = false;
      atomic_store_explicit(&public_entries[i].state, PING_PENDING,
                            memory_order_relaxed);
      atomic_store_explicit(&public_entries[i].ms, -1, memory_order_relaxed);
    }
    public_count = fetched_count;
    atomic_store_explicit(&active_public_count, fetched_count,
                          memory_order_release);
  } else {
    for (int i = 0; i < public_count; i++) {
      atomic_store_explicit(&public_entries[i].state, PING_PENDING,
                            memory_order_relaxed);
      atomic_store_explicit(&public_entries[i].ms, -1, memory_order_relaxed);
    }
  }
  int pub_n = public_count;
  unlock_entries();
  free(fetched);

  atomic_store_explicit(&sweep_total, pub_n + DOME_SERVER_COUNT,
                        memory_order_release);
  atomic_store_explicit(&next_entry, 0, memory_order_release);
  atomic_store_explicit(&active_workers, PROBE_THREAD_COUNT,
                        memory_order_release);
  for (int i = 1; i < PROBE_THREAD_COUNT; i++) start_worker();
  probe_worker();
}

#ifdef _WIN32
static DWORD WINAPI bootstrap_thread_entry(LPVOID arg) {
  (void)arg;
  bootstrap_and_probe();
  return 0;
}
static void start_bootstrap_thread(void) {
  HANDLE thread = CreateThread(NULL, 0, bootstrap_thread_entry, NULL, 0, NULL);
  if (thread)
    CloseHandle(thread);
  else
    atomic_fetch_sub(&active_workers, 1);
}
#else
static void* bootstrap_thread_entry(void* arg) {
  (void)arg;
  bootstrap_and_probe();
  return NULL;
}
static void start_bootstrap_thread(void) {
  pthread_t thread;
  if (pthread_create(&thread, NULL, bootstrap_thread_entry, NULL) == 0)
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
    uint32_t max_count = MAX_PUBLIC_SERVERS + DOME_SERVER_COUNT;
    if (header.magic == SERVER_CACHE_MAGIC &&
        header.version == SERVER_CACHE_VERSION &&
        header.count > 0 && header.count <= max_count) {
      size_t needed =
          sizeof(header) + (size_t)header.count * sizeof(server_cache_entry);
      if (size >= needed) {
        const server_cache_entry* cached =
            (const server_cache_entry*)((const uint8_t*)data + sizeof(header));
        lock_entries();
        int loaded_pub = 0;
        for (uint32_t i = 0; i < header.count; i++) {
          if (cached[i].dome) {
            for (int j = 0; j < DOME_SERVER_COUNT; j++) {
              if (dome_entries[j].port == cached[i].port &&
                  strcmp(dome_entries[j].ip, cached[i].ip) == 0) {
                atomic_store(&dome_entries[j].state, cached[i].state);
                atomic_store(&dome_entries[j].ms, cached[i].ms);
                break;
              }
            }
          } else if (loaded_pub < MAX_PUBLIC_SERVERS) {
            probe_entry* dst = &public_entries[loaded_pub++];
            dst->id = cached[i].id;
            memcpy(dst->ip, cached[i].ip, sizeof(dst->ip));
            dst->ip[sizeof(dst->ip) - 1] = '\0';
            dst->port = cached[i].port;
            dst->dome = false;
            atomic_store(&dst->state, cached[i].state);
            atomic_store(&dst->ms, cached[i].ms);
          }
        }
        public_count = loaded_pub;
        atomic_store_explicit(&active_public_count, loaded_pub,
                              memory_order_release);
        atomic_store_explicit(&sweep_total, loaded_pub + DOME_SERVER_COUNT,
                              memory_order_release);
        unlock_entries();
        ok = loaded_pub > 0;
      }
    }
  }
  tfree_file(data);
  return ok;
}

static void save_server_cache(void) {
  const char* path = server_cache_path();
  if (!path) return;
  lock_entries();
  int pub_n = public_count;
  uint32_t total = (uint32_t)(pub_n + DOME_SERVER_COUNT);
  size_t size = sizeof(server_cache_header) +
                (size_t)total * sizeof(server_cache_entry);
  server_cache_header* header = malloc(size);
  if (!header) {
    unlock_entries();
    return;
  }
  header->magic = SERVER_CACHE_MAGIC;
  header->version = SERVER_CACHE_VERSION;
  header->count = total;
  server_cache_entry* cached = (server_cache_entry*)(header + 1);
  for (int i = 0; i < pub_n; i++) {
    cached[i].id = public_entries[i].id;
    snprintf(cached[i].ip, sizeof(cached[i].ip), "%s", public_entries[i].ip);
    cached[i].port = public_entries[i].port;
    cached[i].dome = 0;
    cached[i].state =
        atomic_load_explicit(&public_entries[i].state, memory_order_relaxed);
    cached[i].ms =
        atomic_load_explicit(&public_entries[i].ms, memory_order_relaxed);
  }
  for (int i = 0; i < DOME_SERVER_COUNT; i++) {
    int idx = pub_n + i;
    cached[idx].id = dome_entries[i].id;
    snprintf(cached[idx].ip, sizeof(cached[idx].ip), "%s", dome_entries[i].ip);
    cached[idx].port = dome_entries[i].port;
    cached[idx].dome = 1;
    cached[idx].state =
        atomic_load_explicit(&dome_entries[i].state, memory_order_relaxed);
    cached[idx].ms =
        atomic_load_explicit(&dome_entries[i].ms, memory_order_relaxed);
  }
  unlock_entries();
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
  for (int i = 0; i < DOME_SERVER_COUNT; i++) {
    atomic_store(&dome_entries[i].state, PING_PENDING);
    atomic_store(&dome_entries[i].ms, -1);
  }
  cache_loaded = false;
  cache_saved = false;
  atomic_store_explicit(&active_workers, 1, memory_order_release);
  start_bootstrap_thread();
}

bool server_ping_in_progress(void) {
  return atomic_load_explicit(&active_workers, memory_order_acquire) != 0;
}

float server_ping_progress(void) {
  int total = atomic_load_explicit(&sweep_total, memory_order_acquire);
  int pub_n = atomic_load_explicit(&active_public_count, memory_order_acquire);
  if (total <= 0) return 0.0f;
  int done = 0;
  for (int i = 0; i < pub_n; i++) {
    if (atomic_load_explicit(&public_entries[i].state, memory_order_relaxed) !=
        PING_PENDING)
      done++;
  }
  for (int i = 0; i < DOME_SERVER_COUNT; i++) {
    if (atomic_load_explicit(&dome_entries[i].state, memory_order_relaxed) !=
        PING_PENDING)
      done++;
  }
  return (float)done / (float)total;
}

int server_ping_found(bool dome) {
  int found = 0;
  if (dome) {
    for (int i = 0; i < DOME_SERVER_COUNT; i++) {
      if (atomic_load_explicit(&dome_entries[i].state, memory_order_relaxed) ==
          PING_OK)
        found++;
    }
  } else {
    int pub_n =
        atomic_load_explicit(&active_public_count, memory_order_acquire);
    for (int i = 0; i < pub_n; i++) {
      if (atomic_load_explicit(&public_entries[i].state,
                               memory_order_relaxed) == PING_OK)
        found++;
    }
  }
  return found;
}

int server_ping_total(bool dome) {
  if (dome) return DOME_SERVER_COUNT;
  return atomic_load_explicit(&active_public_count, memory_order_acquire);
}

bool server_ping_get(bool dome, int index, pinged_server* out) {
  if (!out || index < 0) return false;
  if (dome) {
    if (index >= DOME_SERVER_COUNT) return false;
    probe_entry* entry = &dome_entries[index];
    out->id = entry->id;
    out->ip = entry->ip;
    out->dome = true;
    out->state = (ping_state)atomic_load_explicit(&entry->state,
                                                  memory_order_acquire);
    out->ms = atomic_load_explicit(&entry->ms, memory_order_relaxed);
    out->port = entry->port;
    out->name = dome_names[index];
    return true;
  }
  lock_entries();
  if (index >= public_count) {
    unlock_entries();
    return false;
  }
  probe_entry* entry = &public_entries[index];
  out->id = entry->id;
  out->ip = entry->ip;
  out->dome = false;
  out->state = (ping_state)atomic_load_explicit(&entry->state,
                                                memory_order_acquire);
  out->ms = atomic_load_explicit(&entry->ms, memory_order_relaxed);
  out->port = entry->port;
  out->name = NULL;
  unlock_entries();
  return true;
}
