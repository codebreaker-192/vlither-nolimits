#include "../core/tenv.h"
#include "../core/tentry.h"

#ifdef VLITHER_GAMEACTIVITY
#include <game-activity/GameActivity.h>
#include <game-activity/native_app_glue/android_native_app_glue.h>

struct android_app* g_android_app = NULL;

void tentry_android(struct android_app* app, size_t usr_size) {
  g_android_app = app;
  tentry(0, NULL, usr_size);
}

void tentry_android_finish(void) {
  if (!g_android_app) return;
  if (g_android_app->activity && !g_android_app->destroyRequested)
    GameActivity_finish(g_android_app->activity);
  twindow* wnd = (twindow*)g_android_app->userData;
  while (wnd && !g_android_app->destroyRequested) twindow_wait_events(wnd);
}
#endif
