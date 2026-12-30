#include "../core/tenv.h"
#include "../core/tentry.h"

#ifdef VLITHER_GAMEACTIVITY
#include <game-activity/GameActivity.h>
#include <game-activity/native_app_glue/android_native_app_glue.h>

struct android_app* g_android_app = NULL;

static bool _attach_jni(JavaVM* vm) {
  if (!vm) return false;
  JNIEnv* env = NULL;
  jint status = (*vm)->GetEnv(vm, (void**)&env, JNI_VERSION_1_6);
  if (status == JNI_EDETACHED) {
    if ((*vm)->AttachCurrentThread(vm, &env, NULL) != JNI_OK) return false;
    return true;
  }
  return false;
}

void tentry_android(struct android_app* app, size_t usr_size) {
  g_android_app = app;
  JavaVM* vm = (app && app->activity) ? app->activity->vm : NULL;
  bool render_attached = _attach_jni(vm);
  tentry(0, NULL, usr_size);
  if (render_attached && vm) (*vm)->DetachCurrentThread(vm);
}

void tentry_android_finish(void) {
  if (!g_android_app) return;
  if (g_android_app->activity && !g_android_app->destroyRequested)
    GameActivity_finish(g_android_app->activity);
  twindow* wnd = (twindow*)g_android_app->userData;
  while (wnd && !g_android_app->destroyRequested) twindow_wait_events(wnd);
}
#endif
