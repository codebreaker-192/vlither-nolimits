#ifdef __ANDROID__
#include <android/log.h>
#endif
#include <stdlib.h>
#include <string.h>
#include "tentry.h"

#include "tclock.h"
#include "tprof.h"

#if defined(__ANDROID__) && TOUCH_LATENCY_LOG
static int compare_age_u64(const void* a, const void* b) {  uint64_t va = *(const uint64_t*)a;
  uint64_t vb = *(const uint64_t*)b;
  return va < vb ? -1 : (va > vb ? 1 : 0);
}

// One age sample per frame, aggregated every 240 frames: a per-frame
// __android_log_print would itself perturb the measurement.
static void age_stats(const uint64_t* values, double* p50, double* p95,
                      double* max) {
  uint64_t sorted[240];
  memcpy(sorted, values, sizeof(sorted));
  qsort(sorted, 240, sizeof(uint64_t), compare_age_u64);
  *p50 = (double)sorted[120] / 1e6;
  *p95 = (double)sorted[228] / 1e6;
  *max = (double)sorted[239] / 1e6;
}

// Per-frame sample, aggregated every 240 frames to avoid perturbing it.
static void input_age_sample(uint64_t age_ns, uint64_t system_ns,
                             uint64_t loop_ns) {
  static uint64_t ages[240];
  static uint64_t systems[240];
  static uint64_t loops[240];
  static int count;
  ages[count] = age_ns;
  systems[count] = system_ns;
  loops[count] = loop_ns;
  count++;
  if (count < 240) return;
  double age50, age95, age_max, sys50, sys95, sys_max, loop50, loop95, loop_max;
  age_stats(ages, &age50, &age95, &age_max);
  age_stats(systems, &sys50, &sys95, &sys_max);
  age_stats(loops, &loop50, &loop95, &loop_max);
  __android_log_print(
      ANDROID_LOG_INFO, "VlitherAge",
      "age p50 %.2f p95 %.2f max %.2f | sys p50 %.2f p95 %.2f max %.2f | "
      "loop p50 %.2f p95 %.2f max %.2f",
      age50, age95, age_max, sys50, sys95, sys_max, loop50, loop95, loop_max);
  count = 0;
}
#endif


int tentry(int argc, char** argv, size_t usr_size) {
  tenv env;

  env.config.argc = argc;
  env.config.argv = argv;
  env.config.vsync = false;
  env.config.running = true;
  #ifdef __ANDROID__
  env.config.fullscreen = true;
#else
  env.config.fullscreen = false;
#endif
  env.config.resizable = true;
  env.config.aspect_ratio = 16 / 9.0f;
  env.config.fif = 2;
  env.config.title = "app";
  env.usr = malloc(usr_size);

  tlaunch(&env);

  env.wnd = twindow_create(&env, trender, tresize);
  if (!env.wnd) {
    exit(1);
  }
  // Request the needed rate below, not the panel maximum.
  float requested_hz = 0.0f;
  env.kb = tkeyboard_create(env.wnd);
  env.ms = tmouse_create(env.wnd);
  if ((env.ctx = tcontext_create(env.wnd, env.config.vsync, env.config.fif)) == NULL) {
    exit(1);
  }
  tinit(&env);

  while (env.config.running) {
    tprof_frame_begin();
    tprof_begin(TPROF_POLL_EVENTS);
#ifdef __ANDROID__
    // Lifecycle commands early; input is polled later in the frame.
    twindow_poll_events(env.wnd);
#else
    twindow_poll_input(env.wnd);
#endif
    tprof_end(TPROF_POLL_EVENTS);
#ifdef __ANDROID__
    // Rebuild the surface or swapchain after a window/surface change.
    if (env.wnd->native_window && env.wnd->_recreate_surface) {
      // Keep the flag on failure so the next frame retries.
      if (tcontext_recreate_surface(env.ctx, env.wnd, env.config.vsync)) {
        env.wnd->_recreate_surface = false;
      }
    } else if (env.wnd->native_window && !env.ctx->swapchain_ok &&
               env.ctx->surface != VK_NULL_HANDLE) {
      tcontext_resize(env.ctx, env.wnd->size, env.config.vsync);
    }
#endif
    if (!env.ctx->swapchain_ok) {
      tkeyboard_update(env.kb);
      tmouse_update(env.ms);
#ifdef __ANDROID__
      // No surface: block on the looper instead of waking up every 16 ms.
      if (twindow_closed(env.wnd)) {
        env.config.running = false;
      } else {
        twindow_wait_events(env.wnd);
      }
#else
      tdelay_ns(16000000ULL);
#endif
      tprof_frame_cancel();
      continue;
    }
    tprof_begin(TPROF_POLL_INPUT);
    // Wait for the slot before sampling input: the fence wait no longer ages
    // the touch. tcontext_begin() reuses this wait.
    tcontext_wait_frame(env.ctx);
    if (!tcontext_acquire_image(env.ctx)) {
      tprof_end(TPROF_POLL_INPUT);
      tprof_frame_cancel();
      continue;
    }
    twindow_poll_input(env.wnd);
#if TOUCH_LATENCY_LOG
    if (env.ms->finger_count > 0 && env.ms->last_touch_hw_ns) {
      uint64_t now = ttime_ns();
      uint64_t hw = env.ms->last_touch_hw_ns;
      uint64_t delivery = env.ms->last_touch_delivery_ns;
      if (now >= hw) {
        uint64_t age = now - hw;
        uint64_t system = delivery > hw ? delivery - hw : 0;
        uint64_t loop = now > delivery ? now - delivery : 0;
        input_age_sample(age, system, loop);
      }
    }
#endif
    tprof_end(TPROF_POLL_INPUT);


    tprof_begin(TPROF_INPUT);
    tinput(&env);
    tprof_end(TPROF_INPUT);
    tprof_begin(TPROF_RENDER);
    trender(&env);
    tcontext_discard_image(env.ctx);
    tprof_end(TPROF_RENDER);
    tkeyboard_update(env.kb);
    tmouse_update(env.ms);

    // In Fifo the compositor paces the loop, so only sleep there when the
    // chosen Hz is below the panel (battery saving); at max it is a no-op.
    float panel_hz = twindow_get_refresh_rate(env.wnd);
    // Keep the display rate hint in sync with the effective cap: menus cap
    // themselves to 60 Hz inside trender, applied on the next iteration.
    float target_hz = panel_hz;
    if (env.config.frame_limit && env.config.frame_limit_hz > 0)
      target_hz = (float)env.config.frame_limit_hz;
    if (target_hz > 0.0f && target_hz != requested_hz) {
      twindow_request_frame_rate(env.wnd, target_hz);
      requested_hz = target_hz;
    }
    tprof_frame_end();
  }
  tcontext_discard_image(env.ctx);
  tcontext_wait_idle(env.ctx);

  tdestroy(&env);
  tcontext_destroy(env.ctx);
  tmouse_destroy(env.ms);
  tkeyboard_destroy(env.kb);
  twindow_destroy(env.wnd);
  free(env.usr);

  return 0;
}