#ifndef TPROF_H
#define TPROF_H

#include <stdbool.h>
#include <stdint.h>

// Master switch for the profiling instrumentation. 0 keeps the API calls but
// makes them no-ops (no clocks, no getrusage, no histograms).
#define TPROF_ENABLED 0

typedef enum tprof_section {
  TPROF_POLL_EVENTS = 0,
  TPROF_POLL_INPUT,
  TPROF_INPUT,
  TPROF_IMGUI_NEW,
  TPROF_VIEWPORT,
  TPROF_SCREEN,
  TPROF_GAME_INPUT,
  TPROF_GAME_DRAW,
  TPROF_GAME_POLL,
  TPROF_GAME_OEF,
  TPROF_GAME_REDRAW,
  TPROF_GAME_HUD,
  TPROF_IMGUI_RENDER,
  TPROF_RENDER,
  TPROF_FOOD_UPDATE,
  TPROF_FOOD_CULL,
  TPROF_COUNT
} tprof_section;

// Cheap timers (~30 ns). All-frame stats use fixed histograms; slow frames are
// kept in a ring and flushed in blocks, never logged one by one.
void tprof_frame_begin(void);
void tprof_frame_end(void);
void tprof_frame_cancel(void);
void tprof_begin(tprof_section section);
void tprof_end(tprof_section section);

#endif
