// Android entry point for the GameActivity migration: the native glue calls
// android_main, and the shared tentry() loop does the rest.
#include "../core/tenv.h"
#include "../core/tentry.h"

#ifdef VLITHER_GAMEACTIVITY
#include <game-activity/native_app_glue/android_native_app_glue.h>
#include <stdlib.h>

struct android_app* g_android_app = NULL;

void tentry_android(struct android_app* app, size_t usr_size) {
  g_android_app = app;
  tentry(0, NULL, usr_size);
  // tentry() only returns when the game loop ends: close the app.
  exit(0);
}
#endif
