#include "tprof.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "tclock.h"

#ifndef _WIN32
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

#ifdef __ANDROID__
#include <android/log.h>
#define TPROFLOG(...) \
  __android_log_print(ANDROID_LOG_INFO, "VlitherProf", __VA_ARGS__)
#else
#define TPROFLOG(...) printf(__VA_ARGS__)
#endif

#define TPROF_RING 32
#define TPROF_FLUSH_NS 5000000000ULL
#define TPROF_STATS_FRAMES 240
#define TPROF_SLOW_WORK_NS 14000000ULL  // 14 ms
#define TPROF_HIST_BUCKETS 256
#define TPROF_HIST_BUCKET_NS 250000ULL  // 0.25 ms

static const char* const k_section_names[TPROF_COUNT] = {
    "pollE", "pollI", "input", "imguiN", "viewport", "screen", "gIn",
    "gDraw", "gPoll", "gOef", "gRedraw", "gHud", "imguiR", "render",
    "foodU", "foodC"};

typedef struct tprof_record {
  uint64_t total;
  uint64_t wall[TPROF_COUNT];
  uint64_t thread[TPROF_COUNT];
  int cpu_end[TPROF_COUNT];
  int cpu_start;
  int cpu_end_frame;
  int freq_start;
  int freq_end;
  long vcsw;
  long nivcsw;
} tprof_record;

static tprof_record g_ring[TPROF_RING];
static int g_ring_count;
static uint64_t g_last_flush;

static uint32_t g_hist[TPROF_COUNT][TPROF_HIST_BUCKETS];
static uint32_t g_hist_thread[TPROF_COUNT][TPROF_HIST_BUCKETS];
static int g_hist_frames;

static uint64_t g_frame_start;
static uint64_t g_section_start[TPROF_COUNT];
static uint64_t g_thread_start[TPROF_COUNT];
static uint64_t g_section_wall[TPROF_COUNT];
static uint64_t g_section_thread[TPROF_COUNT];
static int g_cpu_start[TPROF_COUNT];
static int g_cpu_end[TPROF_COUNT];

static int g_cpu_frame_start;
#ifndef _WIN32
static struct rusage g_ru_start;
#endif

static int tprof_cpu(void) {
#ifdef _WIN32
  return -1;
#else
  unsigned cpu = 0;
  if (syscall(__NR_getcpu, &cpu, NULL, NULL) == 0) return (int)cpu;
  return -1;
#endif
}

static uint64_t tprof_thread_ns(void) {
#ifdef _WIN32
  return 0;
#else
  struct timespec ts;
  if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) != 0) return 0;
  return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
#endif
}

static int tprof_freq_khz(int cpu) {
  if (cpu < 0) return 0;
  char path[128];
  snprintf(path, sizeof(path),
           "/sys/devices/system/cpu/cpu%d/cpufreq/scaling_cur_freq", cpu);
  FILE* file = fopen(path, "r");
  if (!file) return 0;
  int khz = 0;
  if (fscanf(file, "%d", &khz) != 1) khz = 0;
  fclose(file);
  return khz;
}

static void tprof_hist_add(uint32_t* hist, uint64_t ns) {
  uint64_t bucket = ns / TPROF_HIST_BUCKET_NS;
  if (bucket >= TPROF_HIST_BUCKETS) bucket = TPROF_HIST_BUCKETS - 1;
  hist[bucket]++;
}

static double tprof_hist_percentile(const uint32_t* hist, double p) {
  uint64_t total = 0;
  for (int i = 0; i < TPROF_HIST_BUCKETS; i++) total += hist[i];
  if (!total) return 0.0;
  uint64_t target = (uint64_t)((double)total * p);
  uint64_t seen = 0;
  for (int i = 0; i < TPROF_HIST_BUCKETS; i++) {
    seen += hist[i];
    if (seen >= target)
      return (double)i * TPROF_HIST_BUCKET_NS / 1e6;
  }
  return (double)(TPROF_HIST_BUCKETS - 1) * TPROF_HIST_BUCKET_NS / 1e6;
}

static void tprof_flush_stats(void) {
  if (g_hist_frames == 0) return;
  char line[640];
  int off = snprintf(line, sizeof(line), "STATS n=%d", g_hist_frames);
  for (int s = 0; s < TPROF_COUNT && off < (int)sizeof(line) - 32; s++) {
    off += snprintf(line + off, sizeof(line) - off, " %s=%.1f/%.1f",
                    k_section_names[s], tprof_hist_percentile(g_hist[s], 0.5),
                    tprof_hist_percentile(g_hist[s], 0.95));
  }
  TPROFLOG("%s", line);

  off = snprintf(line, sizeof(line), "STATSCPU n=%d", g_hist_frames);
  for (int s = 0; s < TPROF_COUNT && off < (int)sizeof(line) - 32; s++) {
    if (tprof_hist_percentile(g_hist_thread[s], 0.5) == 0.0) continue;
    off += snprintf(line + off, sizeof(line) - off, " %s=%.1f/%.1f",
                    k_section_names[s],
                    tprof_hist_percentile(g_hist_thread[s], 0.5),
                    tprof_hist_percentile(g_hist_thread[s], 0.95));
  }
  TPROFLOG("%s", line);

  memset(g_hist, 0, sizeof(g_hist));
  memset(g_hist_thread, 0, sizeof(g_hist_thread));
  g_hist_frames = 0;
}

static void tprof_flush_ring(uint64_t now) {
  for (int i = 0; i < g_ring_count; i++) {
    tprof_record* r = &g_ring[i];
    char line[896];
    int off = snprintf(
        line, sizeof(line),
        "SLOW total=%.1f cpu=%d>%d freq=%d>%d vcsw=%ld ivcsw=%ld",
        (double)r->total / 1e6, r->cpu_start, r->cpu_end_frame, r->freq_start,
        r->freq_end, r->vcsw, r->nivcsw);
    for (int s = 0; s < TPROF_COUNT && off < (int)sizeof(line) - 48; s++) {
      if (r->wall[s] < 300000ULL) continue;
      off += snprintf(line + off, sizeof(line) - off, " %s=%.1f/%.1f@%d",
                      k_section_names[s], (double)r->wall[s] / 1e6,
                      (double)r->thread[s] / 1e6, r->cpu_end[s]);
    }
    TPROFLOG("%s", line);
  }
  g_ring_count = 0;
  g_last_flush = now;
}

void tprof_frame_begin(void) {
  if (!TPROF_ENABLED) return;
  g_frame_start = ttime_ns();
  g_cpu_frame_start = tprof_cpu();
  memset(g_section_wall, 0, sizeof(g_section_wall));
  memset(g_section_thread, 0, sizeof(g_section_thread));
  memset(g_cpu_start, -1, sizeof(g_cpu_start));
  memset(g_cpu_end, -1, sizeof(g_cpu_end));
#ifndef _WIN32
  getrusage(RUSAGE_THREAD, &g_ru_start);
#endif
}

void tprof_begin(tprof_section section) {
  if (!TPROF_ENABLED) return;
  if (section >= TPROF_COUNT) return;
  g_section_start[section] = ttime_ns();
  g_thread_start[section] = tprof_thread_ns();
  g_cpu_start[section] = tprof_cpu();
}

void tprof_end(tprof_section section) {
  if (!TPROF_ENABLED) return;
  if (section >= TPROF_COUNT) return;
  uint64_t now = ttime_ns();
  if (now > g_section_start[section])
    g_section_wall[section] += now - g_section_start[section];
  if (g_cpu_start[section] >= 0) {
    uint64_t thread_now = tprof_thread_ns();
    if (thread_now > g_thread_start[section])
      g_section_thread[section] += thread_now - g_thread_start[section];
    g_cpu_end[section] = tprof_cpu();
  }
}

void tprof_frame_end(void) {
  if (!TPROF_ENABLED) return;
  if (g_frame_start == 0) return;
  uint64_t now = ttime_ns();
  uint64_t total = now - g_frame_start;
  g_frame_start = 0;

  for (int s = 0; s < TPROF_COUNT; s++) {
    tprof_hist_add(g_hist[s], g_section_wall[s]);
    if (g_section_thread[s]) tprof_hist_add(g_hist_thread[s], g_section_thread[s]);
  }
  g_hist_frames++;

  long vcsw = 0;
  long nivcsw = 0;
#ifndef _WIN32
  struct rusage ru_end;
  if (getrusage(RUSAGE_THREAD, &ru_end) == 0) {
    vcsw = ru_end.ru_nvcsw - g_ru_start.ru_nvcsw;
    nivcsw = ru_end.ru_nivcsw - g_ru_start.ru_nivcsw;
  }
#endif

  if (total >= TPROF_SLOW_WORK_NS && g_ring_count < TPROF_RING) {
    tprof_record* r = &g_ring[g_ring_count++];
    r->total = total;
    memcpy(r->wall, g_section_wall, sizeof(r->wall));
    memcpy(r->thread, g_section_thread, sizeof(r->thread));
    memcpy(r->cpu_end, g_cpu_end, sizeof(r->cpu_end));
    r->cpu_start = g_cpu_frame_start;
    r->cpu_end_frame = tprof_cpu();
    r->freq_start = tprof_freq_khz(r->cpu_start);
    r->freq_end = tprof_freq_khz(r->cpu_end_frame);
    r->vcsw = vcsw;
    r->nivcsw = nivcsw;
  }

  if (g_last_flush == 0) g_last_flush = now;
  if (g_ring_count == TPROF_RING ||
      (g_ring_count > 0 && now - g_last_flush > TPROF_FLUSH_NS))
    tprof_flush_ring(now);

  if (g_hist_frames >= TPROF_STATS_FRAMES) tprof_flush_stats();
}

void tprof_frame_cancel(void) {
  g_frame_start = 0;
  memset(g_section_wall, 0, sizeof(g_section_wall));
  memset(g_section_thread, 0, sizeof(g_section_thread));
}
