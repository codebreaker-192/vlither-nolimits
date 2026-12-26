#ifndef TWINDOW_H
#define TWINDOW_H

#include "tscancode.h"
#include <cglm/struct.h>
#include <stdbool.h>
#include <stdint.h>

// Compatibility aliases for app/src


















#define GLFW_KEY_F11 TSCANCODE_F11
#define GLFW_KEY_M TSCANCODE_M
#define GLFW_KEY_N TSCANCODE_N
#define GLFW_KEY_H TSCANCODE_H
#define GLFW_KEY_P TSCANCODE_P
#define GLFW_KEY_F TSCANCODE_F
#define GLFW_KEY_K TSCANCODE_K
#define GLFW_KEY_T TSCANCODE_T
#define GLFW_KEY_Z TSCANCODE_Z
#define GLFW_KEY_R TSCANCODE_R
#define GLFW_KEY_Q TSCANCODE_Q
#define GLFW_KEY_LEFT TSCANCODE_LEFT
#define GLFW_KEY_RIGHT TSCANCODE_RIGHT
#define GLFW_KEY_UP TSCANCODE_UP
#define GLFW_KEY_DOWN TSCANCODE_DOWN
#define GLFW_KEY_SPACE TSCANCODE_SPACE

#define GLFW_MOUSE_BUTTON_LEFT 0
#define GLFW_MOUSE_BUTTON_MIDDLE 1
#define GLFW_MOUSE_BUTTON_RIGHT 2

double ttime_get(void);
void ttime_set(double t);
#define glfwGetTime() ttime_get()
#define glfwSetTime(t) ttime_set(t)

typedef struct tkeyboard tkeyboard;
typedef struct tmouse tmouse;
typedef struct twindow twindow;
typedef struct tenv tenv;

typedef void (*trender_func)(tenv* env);
typedef void (*tresize_func)(tenv* env);

#ifndef VLITHER_DEBUG_LOGS
#define VLITHER_DEBUG_LOGS 0
#endif

// Diagnostic: input age / touch-to-present logging.
#ifndef TOUCH_LATENCY_LOG
#define TOUCH_LATENCY_LOG VLITHER_DEBUG_LOGS
#endif

typedef struct twindow {
#ifdef __ANDROID__
  // Android platform fields (see thermite/src/platform).
  void* native_window;
#endif
  ivec2 size;
  ivec2 lsize;
  ivec2 lpos;
  float refresh_rate;
  float max_refresh_rate;
  float requested_frame_rate;
  uint64_t _last_rate_refresh_ns;
  trender_func _render_func;
  tresize_func _resize_func;
  tenv* env;
  bool _recreate_surface;
  bool _closed;
} twindow;

// Writable app data directory (the Android app data dir on GameActivity).
// Free with tfree_file.
char* tget_pref_path(const char* org, const char* app);
// File helpers that also work on the native Android path (assets and data
// dir). Free loaded data with tfree_file.
void* tload_file(const char* path, size_t* size);
bool tsave_file(const char* path, const void* data, size_t size);
void tfree_file(void* data);
float twindow_get_refresh_rate(twindow* window);
float twindow_get_max_refresh_rate(twindow* window);
void twindow_request_frame_rate(twindow* window, float frame_rate);
// Supported refresh modes of the display, ascending. Returns the count.
int twindow_get_supported_refresh_rates(twindow* window, float* out, int max);
twindow* twindow_create(tenv* env, trender_func render_func,
                        tresize_func resize_func);
void twindow_poll_input(twindow* window);
// Processes pending app/lifecycle commands only (window, focus, destroy).
void twindow_poll_events(twindow* window);
// Blocks until the platform delivers an event (Android: ALooper_pollOnce(-1)).
// Used in background so the loop does not spin at 60 Hz with no surface.
void twindow_wait_events(twindow* window);
void twindow_toggle_fullscreen(twindow* window);
bool twindow_key_down(twindow* window, int key);
bool twindow_button_down(twindow* window, int button);
bool twindow_closed(twindow* window);
void twindow_destroy(twindow* window);

#endif
