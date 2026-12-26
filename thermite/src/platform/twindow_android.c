// Android platform backend (GameActivity).
// Compiled only when VLITHER_GAMEACTIVITY is ON (see android/app/jni/CMakeLists.txt).
#include "../framework/twindow.h"
#include "../core/tenv.h"
#include "../util/tdarray.h"

#ifdef __ANDROID__
#include <game-activity/native_app_glue/android_native_app_glue.h>

#include <android/input.h>
#include <android/asset_manager.h>
#include <android/api-level.h>
#include <android/keycodes.h>
#include <android/log.h>
#include <dlfcn.h>
#include <jni.h>

#if VLITHER_DEBUG_LOGS
#define VLOG(...) \
  __android_log_print(ANDROID_LOG_INFO, "Vlither", __VA_ARGS__)
#else
#define VLOG(...) ((void)0)
#endif
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../framework/tkeyboard.h"
#include "../framework/tmouse.h"

// Owned by tentry_android.c (android_main).
extern struct android_app* g_android_app;

static bool _key_down[TSCANCODE_COUNT];

static float _activity_float_method(const char* name, float fallback);
static void _activity_void_float_method(const char* name, float arg);
static void _refresh_display_rates(twindow* wnd);
static void _apply_frame_rate(twindow* wnd, float frame_rate);

static void _set_size(twindow* wnd, struct android_app* app) {
  if (!app->window) return;
  int w = ANativeWindow_getWidth(app->window);
  int h = ANativeWindow_getHeight(app->window);
  if (w > 0 && h > 0) {
    wnd->size[0] = w;
    wnd->size[1] = h;
    wnd->lsize[0] = w;
    wnd->lsize[1] = h;
  }
}

static void _app_cmd(struct android_app* app, int32_t cmd) {
  twindow* wnd = (twindow*)app->userData;
  if (!wnd) return;
  switch (cmd) {
    case APP_CMD_INIT_WINDOW:
      if (app->window) {
        wnd->native_window = app->window;
        _set_size(wnd, app);
        _refresh_display_rates(wnd);
        if (wnd->requested_frame_rate > 0.0f)
          _apply_frame_rate(wnd, wnd->requested_frame_rate);
        wnd->_recreate_surface = true;
        VLOG("INIT_WINDOW window=%p size=%dx%d", app->window, wnd->size[0],
             wnd->size[1]);
      }
      break;
    case APP_CMD_TERM_WINDOW:
      VLOG("TERM_WINDOW window=%p", wnd->native_window);
      wnd->native_window = NULL;
      // The surface dies with the window: force a full surface rebuild when
      // the next INIT_WINDOW arrives.
      wnd->_recreate_surface = true;
      if (wnd->env->ctx) wnd->env->ctx->swapchain_ok = false;
      if (wnd->env->ms) wnd->env->ms->finger_count = 0;
      memset(_key_down, 0, sizeof(_key_down));
      break;
    case APP_CMD_WINDOW_RESIZED:
    case APP_CMD_CONFIG_CHANGED:
      if (app->window) {
        int ow = wnd->size[0], oh = wnd->size[1];
        _set_size(wnd, app);
        _refresh_display_rates(wnd);
        VLOG("WINDOW_RESIZED/CONFIG %dx%d -> %dx%d", ow, oh, wnd->size[0],
             wnd->size[1]);
      }
      break;
    case APP_CMD_GAINED_FOCUS:
      _refresh_display_rates(wnd);
      if (wnd->native_window && wnd->requested_frame_rate > 0.0f)
        _apply_frame_rate(wnd, wnd->requested_frame_rate);
      VLOG("GAINED_FOCUS");
      break;
    case APP_CMD_LOST_FOCUS:
      VLOG("LOST_FOCUS");
      break;
    case APP_CMD_DESTROY:
      VLOG("DESTROY");
      wnd->_closed = true;
      break;
    default:
      break;
  }
}

// Every pointer is a tFinger with its id.
static void _finger_event(twindow* wnd, int64_t id, bool down, float x,
                          float y) {
  tmouse* ms = wnd->env->ms;
  if (!ms) return;
  int slot = -1;
  for (int i = 0; i < ms->finger_count; i++) {
    if (ms->fingers[i].id == id) {
      slot = i;
      break;
    }
  }
  if (slot < 0 && down && ms->finger_count < TMAX_FINGERS) {
    slot = ms->finger_count++;
    ms->fingers[slot].id = id;
  }
  if (slot >= 0) {
    if (down) {
      ms->fingers[slot].pos[0] = x;
      ms->fingers[slot].pos[1] = y;
      ms->fingers[slot].down = true;
    } else {
      ms->fingers[slot] = ms->fingers[--ms->finger_count];
    }
  }
  ms->pos[0] = x;
  ms->pos[1] = y;
  ms->touch_updated_this_frame = true;
  ms->last_touch_pos[0] = x;
  ms->last_touch_pos[1] = y;
  ms->last_touch_poll_ns = ttime_ns();
}

static int _key_to_scancode(int32_t keycode) {
  if (keycode >= AKEYCODE_A && keycode <= AKEYCODE_Z)
    return TSCANCODE_A + (keycode - AKEYCODE_A);
  if (keycode >= AKEYCODE_1 && keycode <= AKEYCODE_9)
    return TSCANCODE_1 + (keycode - AKEYCODE_1);
  if (keycode == AKEYCODE_0) return TSCANCODE_0;
  switch (keycode) {
    case AKEYCODE_SPACE: return TSCANCODE_SPACE;
    case AKEYCODE_ENTER: return TSCANCODE_RETURN;
    case AKEYCODE_ESCAPE: return TSCANCODE_ESCAPE;
    case AKEYCODE_DPAD_UP: return TSCANCODE_UP;
    case AKEYCODE_DPAD_DOWN: return TSCANCODE_DOWN;
    case AKEYCODE_DPAD_LEFT: return TSCANCODE_LEFT;
    case AKEYCODE_DPAD_RIGHT: return TSCANCODE_RIGHT;
    default: return -1;
  }
}





static void _process_input(twindow* wnd, struct android_input_buffer* buf) {
  for (uint64_t i = 0; i < buf->motionEventsCount; i++) {
    GameActivityMotionEvent* ev = &buf->motionEvents[i];
    int32_t masked = ev->action & AMOTION_EVENT_ACTION_MASK;
    if (wnd->env->ms)
      wnd->env->ms->last_touch_hw_ns = (uint64_t)ev->eventTime * 1000000ULL;
    size_t index =
        (size_t)((ev->action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >>
                 AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
    switch (masked) {
      case AMOTION_EVENT_ACTION_DOWN:
      case AMOTION_EVENT_ACTION_POINTER_DOWN:
        if (index < ev->pointerCount)
          _finger_event(wnd, ev->pointers[index].id, true,
                        GameActivityPointerAxes_getX(&ev->pointers[index]),
                        GameActivityPointerAxes_getY(&ev->pointers[index]));
        break;
      case AMOTION_EVENT_ACTION_MOVE:
        for (uint32_t k = 0; k < ev->pointerCount; k++)
          _finger_event(wnd, ev->pointers[k].id, true,
                        GameActivityPointerAxes_getX(&ev->pointers[k]),
                        GameActivityPointerAxes_getY(&ev->pointers[k]));
        break;
      case AMOTION_EVENT_ACTION_CANCEL:
        // The gesture was cancelled (e.g. the app went to the background):
        // drop every finger instead of removing them one by one, which could
        // leave a stale pointer "down" after the swap-remove.
        if (wnd->env->ms) wnd->env->ms->finger_count = 0;
        break;
      case AMOTION_EVENT_ACTION_UP:
      case AMOTION_EVENT_ACTION_POINTER_UP:
        if (index < ev->pointerCount)
          _finger_event(wnd, ev->pointers[index].id, false,
                        GameActivityPointerAxes_getX(&ev->pointers[index]),
                        GameActivityPointerAxes_getY(&ev->pointers[index]));
        break;
      default: break;
    }
  }
  for (uint64_t i = 0; i < buf->keyEventsCount; i++) {
    GameActivityKeyEvent* ke = &buf->keyEvents[i];
    int sc = _key_to_scancode(ke->keyCode);
    if (sc < 0 || sc >= TSCANCODE_COUNT) continue;
    tkeyboard* kb = wnd->env->kb;
    if (ke->action == AKEY_EVENT_ACTION_DOWN) {
      if (!_key_down[sc] && kb) tdarray_push(&kb->keys_pressed, &sc);
      _key_down[sc] = true;
    } else if (ke->action == AKEY_EVENT_ACTION_UP) {
      if (kb) tdarray_push(&kb->keys_released, &sc);
      _key_down[sc] = false;
    }
  }
  android_app_clear_motion_events(buf);
  android_app_clear_key_events(buf);
}

// glfwGetTime/glfwSetTime shims on top of the monotonic clock.
static double g_time_offset = 0.0;
double ttime_get(void) {
  return (double)ttime_ns() / 1e9 - g_time_offset;
}
void ttime_set(double t) { g_time_offset = (double)ttime_ns() / 1e9 - t; }

void* tload_file(const char* path, size_t* size) {
  if (size) *size = 0;
  if (strncmp(path, "app/", 4) == 0 && g_android_app &&
      g_android_app->activity) {
    AAsset* asset = AAssetManager_open(g_android_app->activity->assetManager,
                                      path, AASSET_MODE_BUFFER);
    if (!asset) return NULL;
    off_t len = AAsset_getLength(asset);
    if (len < 0) len = 0;
    void* data = malloc(len > 0 ? (size_t)len : 1);
    if (data && len > 0) {
      size_t got = 0;
      while (got < (size_t)len) {
        int n = AAsset_read(asset, (char*)data + got, (size_t)len - got);
        if (n <= 0) break;
        got += (size_t)n;
      }
      if (got < (size_t)len) memset((char*)data + got, 0, (size_t)len - got);
    }
    AAsset_close(asset);
    if (size) *size = (size_t)len;
    return data;
  }
  FILE* f = fopen(path, "rb");
  if (!f) return NULL;
  fseek(f, 0, SEEK_END);
  long len = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (len < 0) len = 0;
  void* data = malloc(len > 0 ? (size_t)len : 1);
  if (data && len > 0) {
    size_t got = fread(data, 1, (size_t)len, f);
    if (got < (size_t)len) memset((char*)data + got, 0, (size_t)len - got);
  }
  fclose(f);
  if (size) *size = (size_t)len;
  return data;
}

bool tsave_file(const char* path, const void* data, size_t size) {
  FILE* f = fopen(path, "wb");
  if (!f) return false;
  bool ok = fwrite(data, 1, size, f) == size;
  fclose(f);
  return ok;
}

void tfree_file(void* data) { free(data); }

char* tget_pref_path(const char* org, const char* app) {
  (void)org;
  (void)app;
  if (!g_android_app || !g_android_app->activity) return NULL;
  const char* dir = g_android_app->activity->internalDataPath;
  if (!dir) return NULL;
  size_t n = strlen(dir);
  char* path = malloc(n + 2);
  if (!path) return NULL;
  memcpy(path, dir, n);
  path[n] = '/';
  path[n + 1] = 0;
  return path;
}

static JNIEnv* _activity_jni_env(JavaVM* vm, bool* attached) {
  *attached = false;
  if (!vm) return NULL;
  JNIEnv* jni = NULL;
  jint status = (*vm)->GetEnv(vm, (void**)&jni, JNI_VERSION_1_6);
  if (status == JNI_EDETACHED) {
    if ((*vm)->AttachCurrentThread(vm, &jni, NULL) != JNI_OK) return NULL;
    *attached = true;
  } else if (status != JNI_OK) {
    return NULL;
  }
  return jni;
}

static void _activity_jni_release(JavaVM* vm, bool attached) {
  if (attached && vm) (*vm)->DetachCurrentThread(vm);
}

// Calls a no-arg float method on the GameActivity. Falls back when JNI or
// the method is unavailable.
static float _activity_float_method(const char* name, float fallback) {
  if (!g_android_app || !g_android_app->activity) return fallback;
  JavaVM* vm = g_android_app->activity->vm;
  jobject activity = g_android_app->activity->javaGameActivity;
  if (!vm || !activity) return fallback;
  bool attached = false;
  JNIEnv* jni = _activity_jni_env(vm, &attached);
  if (!jni) return fallback;
  float value = fallback;
  jclass cls = (*jni)->GetObjectClass(jni, activity);
  if (cls && !(*jni)->ExceptionCheck(jni)) {
    jmethodID method = (*jni)->GetMethodID(jni, cls, name, "()F");
    if (method && !(*jni)->ExceptionCheck(jni))
      value = (*jni)->CallFloatMethod(jni, activity, method);
  }
  if ((*jni)->ExceptionCheck(jni)) (*jni)->ExceptionClear(jni);
  if (cls) (*jni)->DeleteLocalRef(jni, cls);
  _activity_jni_release(vm, attached);
  return value > 1.0f ? value : fallback;
}

// Calls a float-arg void method on the GameActivity.
static void _activity_void_float_method(const char* name, float arg) {
  if (!g_android_app || !g_android_app->activity) return;
  JavaVM* vm = g_android_app->activity->vm;
  jobject activity = g_android_app->activity->javaGameActivity;
  if (!vm || !activity) return;
  bool attached = false;
  JNIEnv* jni = _activity_jni_env(vm, &attached);
  if (!jni) return;
  jclass cls = (*jni)->GetObjectClass(jni, activity);
  if (cls && !(*jni)->ExceptionCheck(jni)) {
    jmethodID method = (*jni)->GetMethodID(jni, cls, name, "(F)V");
    if (method && !(*jni)->ExceptionCheck(jni))
      (*jni)->CallVoidMethod(jni, activity, method, (jfloat)arg);
  }
  if ((*jni)->ExceptionCheck(jni)) (*jni)->ExceptionClear(jni);
  if (cls) (*jni)->DeleteLocalRef(jni, cls);
  _activity_jni_release(vm, attached);
}

twindow* twindow_create(tenv* env, trender_func render_func,
                        tresize_func resize_func) {
  twindow* wnd = calloc(1, sizeof(twindow));
  if (!wnd) return NULL;
  wnd->_render_func = render_func;
  wnd->_resize_func = resize_func;
  wnd->env = env;

  g_android_app->userData = wnd;
  g_android_app->onAppCmd = _app_cmd;

  // Block until the first window is ready.
  while (!g_android_app->window && !g_android_app->destroyRequested) {
    int events;
    struct android_poll_source* source;
    int id = ALooper_pollOnce(-1, NULL, &events, (void**)&source);
    if (id == ALOOPER_POLL_ERROR) break;
    if (source) source->process(g_android_app, source);
  }
  if (!g_android_app->window) {
    g_android_app->onAppCmd = NULL;
    g_android_app->userData = NULL;
    free(wnd);
    return NULL;
  }
  wnd->native_window = g_android_app->window;
  _set_size(wnd, g_android_app);
  _refresh_display_rates(wnd);
  VLOG("display refresh rate: %.1f Hz (max %.1f)", wnd->refresh_rate,
       wnd->max_refresh_rate);
  return wnd;
}

void twindow_poll_events(twindow* window) {
  if (window->_last_rate_refresh_ns == 0 ||
      ttime_ns() - window->_last_rate_refresh_ns >= 1000000000ULL)
    _refresh_display_rates(window);
  int events;
  struct android_poll_source* source;
  while (ALooper_pollOnce(0, NULL, &events, (void**)&source) >= 0) {
    if (source) source->process(g_android_app, source);
    if (g_android_app->destroyRequested) {
      window->_closed = true;
      break;
    }
  }
}

void twindow_poll_input(twindow* window) {
  struct android_input_buffer* buf =
      android_app_swap_input_buffers(g_android_app);
  if (!buf) return;
  // Native handoff time: closest point to arrival available in this glue.
  if (window->env->ms)
    window->env->ms->last_touch_delivery_ns = ttime_ns();
  _process_input(window, buf);
}

void twindow_toggle_fullscreen(twindow* window) { (void)window; }

void twindow_wait_events(twindow* window) {
  // Block until the platform delivers something (INIT_WINDOW, TERM_WINDOW,
  // DESTROY, input...). The glue wakes the looper for app commands, so the
  // main loop leaves this call as soon as the surface state changes.
  int events;
  struct android_poll_source* source;
  ALooper_pollOnce(-1, NULL, &events, (void**)&source);
  if (source) source->process(g_android_app, source);
  if (g_android_app->destroyRequested) window->_closed = true;
}

bool twindow_key_down(twindow* window, int key) {
  (void)window;
  if (key < 0 || key >= TSCANCODE_COUNT) return false;
  return _key_down[key];
}

bool twindow_button_down(twindow* window, int button) {
  (void)button;
  return window->env->ms && window->env->ms->finger_count > 0;
}

bool twindow_closed(twindow* window) { return window->_closed; }

float twindow_get_refresh_rate(twindow* window) {
  return window && window->refresh_rate > 1.0f ? window->refresh_rate : 60.0f;
}

float twindow_get_max_refresh_rate(twindow* window) {
  return window && window->max_refresh_rate > 1.0f ? window->max_refresh_rate
                                                   : twindow_get_refresh_rate(window);
}

typedef int32_t (*t_set_frame_rate)(ANativeWindow*, float, int8_t);

static void _refresh_display_rates(twindow* wnd) {
  if (!wnd) return;
  wnd->refresh_rate = _activity_float_method("getDisplayRefreshRate", 60.0f);
  wnd->max_refresh_rate =
      _activity_float_method("getDisplayMaxRefreshRate", wnd->refresh_rate);
  wnd->_last_rate_refresh_ns = ttime_ns();
}

static void _apply_frame_rate(twindow* wnd, float frame_rate) {
  if (!wnd || !wnd->native_window || frame_rate <= 0.0f) return;
  static t_set_frame_rate set_frame_rate = NULL;
  static bool resolved = false;
  if (!resolved) {
    resolved = true;
    if (android_get_device_api_level() >= 30) {
      void* lib = dlopen("libandroid.so", RTLD_NOW);
      if (lib)
        set_frame_rate =
            (t_set_frame_rate)dlsym(lib, "ANativeWindow_setFrameRate");
    }
  }
  if (set_frame_rate) {
    set_frame_rate((ANativeWindow*)wnd->native_window, frame_rate,
                   ANATIVEWINDOW_FRAME_RATE_COMPATIBILITY_DEFAULT);
  }
  _activity_void_float_method("setPreferredDisplayRate", frame_rate);
}

void twindow_request_frame_rate(twindow* window, float frame_rate) {
  if (!window || frame_rate <= 0.0f) return;
  window->requested_frame_rate = frame_rate;
  _apply_frame_rate(window, frame_rate);
}

// All distinct refresh modes the display supports, ascending.
int twindow_get_supported_refresh_rates(twindow* window, float* out,
                                        int max) {
  (void)window;
  if (!out || max <= 0) return 0;
  if (!g_android_app || !g_android_app->activity) return 0;
  JavaVM* vm = g_android_app->activity->vm;
  jobject activity = g_android_app->activity->javaGameActivity;
  if (!vm || !activity) return 0;
  bool attached = false;
  JNIEnv* jni = _activity_jni_env(vm, &attached);
  if (!jni) return 0;
  int count = 0;
  jclass cls = (*jni)->GetObjectClass(jni, activity);
  if (cls && !(*jni)->ExceptionCheck(jni)) {
    jmethodID method =
        (*jni)->GetMethodID(jni, cls, "getSupportedRefreshRates", "()[I");
    if (method && !(*jni)->ExceptionCheck(jni)) {
      jintArray array =
          (jintArray)(*jni)->CallObjectMethod(jni, activity, method);
      if (array && !(*jni)->ExceptionCheck(jni)) {
        jsize len = (*jni)->GetArrayLength(jni, array);
        if (len > max) len = max;
        jint* values = (*jni)->GetIntArrayElements(jni, array, NULL);
        if (values) {
          for (jsize i = 0; i < len; i++) out[i] = (float)values[i];
          (*jni)->ReleaseIntArrayElements(jni, array, values, JNI_ABORT);
          count = (int)len;
        }
      }
      if (array) (*jni)->DeleteLocalRef(jni, array);
    }
  }
  if ((*jni)->ExceptionCheck(jni)) (*jni)->ExceptionClear(jni);
  if (cls) (*jni)->DeleteLocalRef(jni, cls);
  _activity_jni_release(vm, attached);
  return count;
}


void twindow_destroy(twindow* window) {
  if (g_android_app) {
    g_android_app->onAppCmd = NULL;
    g_android_app->userData = NULL;
  }
  free(window);
}

#endif
