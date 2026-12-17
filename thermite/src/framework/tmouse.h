#ifndef TMOUSE_H
#define TMOUSE_H

#include <cglm/struct.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct twindow twindow;

#define TMAX_FINGERS 10

typedef struct tfinger {
  int64_t id;
  vec2 pos;
  bool down;
} tfinger;

typedef struct tmouse {
  int* buttons_pressed;
  int* buttons_released;

  vec2 pos;
  vec2 prev_pos;
  vec2 delta;
  float dwheel;

  // Raw multitouch fingers (SDL finger events), tracked separately so
  // different touches can drive different controls.
  int finger_count;
  tfinger fingers[TMAX_FINGERS];

  // Touch event delivery latency (event timestamp -> processed).
  uint64_t input_latency_sum_ns;
  uint64_t input_latency_max_ns;
  uint64_t input_latency_window_ns;
  int input_latency_count;

  uint64_t last_touch_hw_ns;
  uint64_t last_touch_delivery_ns;
  uint64_t last_touch_poll_ns;
  float last_touch_pos[2];
  const char* last_touch_type;
  bool touch_updated_this_frame;
} tmouse;

tmouse* tmouse_create(twindow* window);
void tmouse_update(tmouse* mouse);
int tmouse_button_pressed(tmouse* mouse, int button);
void tmouse_destroy(tmouse* mouse);

#endif