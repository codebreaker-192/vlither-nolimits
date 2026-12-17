#include "../core/tenv.h"
#include "../util/tdarray.h"
#include "twindow.h"


tmouse* tmouse_create(twindow* window) {
  (void)window;
  tmouse* r = malloc(sizeof(tmouse));
  r->buttons_pressed = tdarray_create(int);
  r->buttons_released = tdarray_create(int);
  glm_vec2_zero(r->pos);
  glm_vec2_zero(r->prev_pos);
  glm_vec2_zero(r->delta);
  r->dwheel = 0;
  r->finger_count = 0;
  r->input_latency_sum_ns = 0;
  r->input_latency_max_ns = 0;
  r->input_latency_window_ns = 0;
  r->input_latency_count = 0;
  r->last_touch_hw_ns = 0;
  r->last_touch_poll_ns = 0;
  r->last_touch_pos[0] = 0;
  r->last_touch_pos[1] = 0;
  r->last_touch_type = NULL;
  r->touch_updated_this_frame = false;
  return r;
}

void tmouse_update(tmouse* mouse) {
  tdarray_clear(mouse->buttons_pressed);
  tdarray_clear(mouse->buttons_released);
  mouse->touch_updated_this_frame = false;

  glm_vec2_sub(mouse->pos, mouse->prev_pos, mouse->delta);
  glm_vec2_copy(mouse->pos, mouse->prev_pos);
  mouse->dwheel = 0;

  uint64_t now = ttime_ns();
  if (mouse->input_latency_window_ns == 0) {
    mouse->input_latency_window_ns = now;
  }
  if (mouse->input_latency_count > 0 &&
      now - mouse->input_latency_window_ns >= 1000000000ULL) {
    mouse->input_latency_sum_ns = 0;
    mouse->input_latency_max_ns = 0;
    mouse->input_latency_count = 0;
    mouse->input_latency_window_ns = now;
  }
}

int tmouse_button_pressed(tmouse* mouse, int button) {
  return tdarray_find(mouse->buttons_pressed, &button) != -1;
}

void tmouse_destroy(tmouse* mouse) {
  tdarray_destroy(mouse->buttons_released);
  tdarray_destroy(mouse->buttons_pressed);
  free(mouse);
}
