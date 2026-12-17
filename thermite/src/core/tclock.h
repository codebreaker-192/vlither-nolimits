#ifndef TCLOCK_H
#define TCLOCK_H

#include <errno.h>
#include <stdint.h>
#include <time.h>

// Clock and sleep without SDL (the Android-native backend does not link it
// for these).
static inline uint64_t ttime_ns(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static inline void tdelay_ns(uint64_t ns) {
  struct timespec ts = {.tv_sec = (time_t)(ns / 1000000000ULL),
                        .tv_nsec = (long)(ns % 1000000000ULL)};
  nanosleep(&ts, NULL);
}

// Sleeps until an absolute CLOCK_MONOTONIC deadline (no accumulated drift).
static inline void tdelay_until_ns(uint64_t deadline_ns) {
#ifdef _WIN32
  for (;;) {
    uint64_t now = ttime_ns();
    if (now >= deadline_ns) break;
    uint64_t left = deadline_ns - now;
    if (left <= 2000000ULL) break;
    tdelay_ns(left - 1000000ULL);
  }
#else
  struct timespec ts = {.tv_sec = (time_t)(deadline_ns / 1000000000ULL),
                        .tv_nsec = (long)(deadline_ns % 1000000000ULL)};
  while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, NULL) == EINTR) {
  }
#endif
}

#endif
