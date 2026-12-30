
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "game/kill_screenshots.h"
#include "network/ntl_team.h"
#include "network/server.h"
#include "game/loop.h"

#ifdef __ANDROID__
#include <game-activity/native_app_glue/android_native_app_glue.h>
#include <jni.h>
#endif
#include "ui/skin_editor.h"
#include "ui/title_screen.h"
#include "ui/settings.h"
#include "ui/server_list.h"
#include "ui/viewport.h"
#include "game/text_submit.h"
#include "game/saved_skins.h"
#include "platform/jni_env.h"
#include "util/mutf8.h"
#include "user.h"

#include <core/tprof.h>

static tuser_data* text_usr = NULL;

#ifdef __ANDROID__
// GameActivity owns the Java side: take the JNI env and activity from the
// app glue.
extern struct android_app* g_android_app;

static _Thread_local bool tjni_attached_by_us = false;

JNIEnv* tandroid_jni_env(void) {
  if (!g_android_app || !g_android_app->activity) return NULL;
  JavaVM* vm = g_android_app->activity->vm;
  JNIEnv* env = jni_env_acquire(vm, &tjni_attached_by_us);
  if (env && (*env)->PushLocalFrame(env, 32) != 0) {
    (*env)->ExceptionClear(env);
    jni_env_release(vm, &tjni_attached_by_us);
    return NULL;
  }
  return env;
}

void tandroid_jni_env_release(JNIEnv* env) {
  if (env) (*env)->PopLocalFrame(env, NULL);
  JavaVM* vm = (g_android_app && g_android_app->activity)
                   ? g_android_app->activity->vm
                   : NULL;
  jni_env_release(vm, &tjni_attached_by_us);
}

jobject tandroid_activity(void) {
  if (!g_android_app || !g_android_app->activity) return NULL;
  return g_android_app->activity->javaGameActivity;
}

static void _apply_pending_text_submit(void) {
  if (!text_usr) return;
  int field = 0;
  char text[TEXT_SUBMIT_MAX];
  if (!text_submit_drain(&field, text, sizeof(text))) return;
  if (field == 0) {
    strncpy(text_usr->usrs.nickname, text, MAX_NICKNAME_LEN);
    text_usr->usrs.nickname[MAX_NICKNAME_LEN] = 0;
  } else if (field == 1) {
    strncpy(text_usr->usrs.ipv4, text, MAX_IPV4_LEN);
    text_usr->usrs.ipv4[MAX_IPV4_LEN] = 0;
    // A hand-written address is no longer the card picked from the list.
    server_list_clear_selection();
  } else if (field == 2) {
    strncpy(text_usr->usrs.skin_code, text, MAX_SKIN_CODE_LEN);
    text_usr->usrs.skin_code[MAX_SKIN_CODE_LEN] = 0;
  } else if (field == 3) {
    strncpy(text_usr->usrs.ntl_team_id, text,
            sizeof(text_usr->usrs.ntl_team_id) - 1);
    text_usr->usrs.ntl_team_id[sizeof(text_usr->usrs.ntl_team_id) - 1] = 0;
  } else if (field == 4) {
    strncpy(text_usr->usrs.ntl_auth_key, text,
            sizeof(text_usr->usrs.ntl_auth_key) - 1);
    text_usr->usrs.ntl_auth_key[sizeof(text_usr->usrs.ntl_auth_key) - 1] = 0;
  } else if (field == 5) {
    ntl_team_send_chat(text);
  }
}

static jstring _new_mutf8_string(JNIEnv* jni, const char* text) {
  if (!text) text = "";
  size_t needed = mutf8_encode(text, NULL, 0);
  char* out = malloc(needed + 1);
  if (!out) return NULL;
  mutf8_encode(text, out, needed + 1);
  jstring result = (*jni)->NewStringUTF(jni, out);
  free(out);
  return result;
}
#else
JNIEnv* tandroid_jni_env(void) { return NULL; }
void tandroid_jni_env_release(JNIEnv* env) { (void)env; }
jobject tandroid_activity(void) { return NULL; }
#endif



void app_open_text_dialog(int field, const char* title, const char* value) {
#ifdef __ANDROID__
  JNIEnv* jni = tandroid_jni_env();
  jobject activity = tandroid_activity();
  if (!jni || !activity) {
    tandroid_jni_env_release(jni);
    return;
  }
  jclass cls = (*jni)->GetObjectClass(jni, activity);
  if (!cls || (*jni)->ExceptionCheck(jni)) {
    if (cls) (*jni)->DeleteLocalRef(jni, cls);
    if ((*jni)->ExceptionCheck(jni)) (*jni)->ExceptionClear(jni);
    tandroid_jni_env_release(jni);
    return;
  }
  jmethodID method =
      (*jni)->GetMethodID(jni, cls, "openTextDialog",
                          "(Ljava/lang/String;Ljava/lang/String;I)V");
  if (method && !(*jni)->ExceptionCheck(jni)) {
    jstring jtitle = _new_mutf8_string(jni, title);
    jstring jvalue = _new_mutf8_string(jni, value);
    if (jtitle && jvalue && !(*jni)->ExceptionCheck(jni))
      (*jni)->CallVoidMethod(jni, activity, method, jtitle, jvalue, field);
    if (jtitle) (*jni)->DeleteLocalRef(jni, jtitle);
    if (jvalue) (*jni)->DeleteLocalRef(jni, jvalue);
  }
  if ((*jni)->ExceptionCheck(jni)) {
    (*jni)->ExceptionDescribe(jni);
    (*jni)->ExceptionClear(jni);
  }
  (*jni)->DeleteLocalRef(jni, cls);
  tandroid_jni_env_release(jni);
#else
  (void)field;
  (void)title;
  (void)value;
#endif
}

#ifdef __ANDROID__
#include <pthread.h>
static pthread_mutex_t g_import_lock = PTHREAD_MUTEX_INITIALIZER;
static char* g_import_buf = NULL;
static size_t g_import_len = 0;

static void _apply_pending_skin_import(void) {
  char* buf = NULL;
  size_t len = 0;
  pthread_mutex_lock(&g_import_lock);
  buf = g_import_buf;
  len = g_import_len;
  g_import_buf = NULL;
  g_import_len = 0;
  pthread_mutex_unlock(&g_import_lock);
  if (buf && len > 0) {
    saved_skins_import_bytes(buf, len);
  }
  free(buf);
}
#endif

void app_open_skin_import(void) {
#ifdef __ANDROID__
  JNIEnv* jni = tandroid_jni_env();
  jobject activity = tandroid_activity();
  if (!jni || !activity) {
    tandroid_jni_env_release(jni);
    return;
  }
  jclass cls = (*jni)->GetObjectClass(jni, activity);
  if (!cls || (*jni)->ExceptionCheck(jni)) {
    if (cls) (*jni)->DeleteLocalRef(jni, cls);
    if ((*jni)->ExceptionCheck(jni)) (*jni)->ExceptionClear(jni);
    tandroid_jni_env_release(jni);
    return;
  }
  jmethodID method =
      (*jni)->GetMethodID(jni, cls, "openSkinImportPicker", "()V");
  if (method && !(*jni)->ExceptionCheck(jni))
    (*jni)->CallVoidMethod(jni, activity, method);
  if ((*jni)->ExceptionCheck(jni)) {
    (*jni)->ExceptionDescribe(jni);
    (*jni)->ExceptionClear(jni);
  }
  (*jni)->DeleteLocalRef(jni, cls);
  tandroid_jni_env_release(jni);
#endif
}

#ifdef __ANDROID__
JNIEXPORT void JNICALL
Java_com_vlither_nolimits_GameMainActivity_nativeSkinImport(
    JNIEnv* jni, jclass cls, jbyteArray data) {
  (void)cls;
  if (!data) return;
  jsize len = (*jni)->GetArrayLength(jni, data);
  if (len <= 0 || len > 2097152) return;
  char* buf = malloc((size_t)len);
  if (!buf) return;
  (*jni)->GetByteArrayRegion(jni, data, 0, len, (jbyte*)buf);
  if ((*jni)->ExceptionCheck(jni)) {
    free(buf);
    return;
  }
  pthread_mutex_lock(&g_import_lock);
  free(g_import_buf);
  g_import_buf = buf;
  g_import_len = (size_t)len;
  pthread_mutex_unlock(&g_import_lock);
}

JNIEXPORT void JNICALL
Java_com_vlither_nolimits_GameMainActivity_nativeTextSubmit(
    JNIEnv* jni, jclass cls, jint field, jbyteArray text) {
  (void)cls;
  if (!text) return;
  char buf[512];
  jsize len = (*jni)->GetArrayLength(jni, text);
  if (len < 0) return;
  if (len > (jsize)sizeof(buf) - 1) len = (jsize)sizeof(buf) - 1;
  (*jni)->GetByteArrayRegion(jni, text, 0, len, (jbyte*)buf);
  if ((*jni)->ExceptionCheck(jni)) return;
  buf[len] = 0;
  text_submit_queue((int)field, buf);
}
#endif



void tinput(tenv* env) {
  tuser_data* usr = env->usr;
  user_settings* usrs = &usr->usrs;

  if (twindow_closed(env->wnd)) {
    env->config.running = false;
    save_user_settings(usrs);
  }
  if (tkeyboard_key_pressed(env->kb, GLFW_KEY_F11)) {
    twindow_toggle_fullscreen(env->wnd);
  }
}

void tlaunch(tenv* env) {
  tuser_data* usr = env->usr;
  user_settings* usrs = &usr->usrs;
  srand(time(NULL));

  // tentry() hands us malloc'd memory: clear the pending flags (and anything
  // else not explicitly initialized below) before first use.
  memset(usr, 0, sizeof(*usr));
  memset(usrs, 0, sizeof(user_settings));
  strcpy(usrs->ipv4, "15.204.212.200:444");
  strcpy(usrs->nickname, "");

  usrs->custom_skin = false;
  usrs->default_skin = rand() % 9;
  usrs->accessory = NO_ACCESSORY;

  read_user_settings(usrs);
  // Frame limit is user-controlled: FIFO can be compositor-paced when off.

  #ifdef __ANDROID__
  env->config.fullscreen = true;
#else
  env->config.fullscreen = false;
#endif
  env->config.frame_limit = usrs->frame_limit;
  env->config.frame_limit_hz = usrs->frame_limit_hz;
  env->config.fif = usrs->frames_in_flight;
  env->config.title = "Vlither";
}

static void _renderpass_changed(void* data) {
  tenv* env = data;
  imgui_recreate_pipeline(env);
  renderer_recreate_cursor_pipeline(env->usr->r, env->ctx);
}

void tinit(tenv* env) {
  tuser_data* usr = env->usr;
  text_usr = usr;

  // The panel is only known once the window exists: validate the saved
  // frame limiter target against it.
  int max_hz = (int)(twindow_get_max_refresh_rate(env->wnd) + 0.5f);
  if (usr->usrs.frame_limit_hz < 30 || usr->usrs.frame_limit_hz > max_hz)
    usr->usrs.frame_limit_hz = max_hz;
  env->config.frame_limit_hz = usr->usrs.frame_limit_hz;

  // Same apparent size on every resolution: scale the UI with the screen
  // height (1080p tall is the reference).
  usr->ui_scale = env->ctx->size[1] / 1080.0f;
  if (usr->ui_scale < 0.5f) usr->ui_scale = 0.5f;
  if (usr->ui_scale > 2.5f) usr->ui_scale = 2.5f;

  imgui_init(env);
  ImGuiStyle* ui_style = igGetStyle();
  ui_style->FramePadding.x *= usr->ui_scale;
  ui_style->FramePadding.y *= usr->ui_scale;
  ui_style->ItemSpacing.x *= usr->ui_scale;
  ui_style->ItemSpacing.y *= usr->ui_scale;
  ui_style->WindowPadding.x *= usr->ui_scale;
  ui_style->WindowPadding.y *= usr->ui_scale;
  env->usr->r = renderer_create(env);
  env->ctx->renderpass_changed_hook = _renderpass_changed;
  env->ctx->renderpass_changed_userdata = env;

  ui_viewport_init(env);
  ui_title_screen_init(env);
  ui_skin_editor_init(env);
  ui_settings_init(env);
  ui_server_list_init(env);
  game_data_init(env);
  texture_uploads_flush(env->ctx);
  touch_controls_init(&usr->tcontrols);
}

void tdestroy(tenv* env) {
  kill_photos_destroy(env);
  game_data_destroy(env);
  ui_settings_destroy(env);
  ui_server_list_destroy(env);
  ui_skin_editor_destroy(env);
  ui_title_screen_destroy(env);
  ui_viewport_destroy(env);
  renderer_destroy(env->usr->r, env->ctx);
  imgui_destroy();
}

void trender(tenv* env) {
  tuser_data* usr = env->usr;
  tcontext* ctx = env->ctx;
  game_data* gdata = &usr->gdata;

#ifdef __ANDROID__
  _apply_pending_text_submit();
  _apply_pending_skin_import();
  ntl_team_tick(env);
#endif

  // Apply a pending Render Scale change before anything draws this frame.
  if (usr->pending_viewport_resize) {
    usr->pending_viewport_resize = false;
    ui_viewport_resize(env);
  }

  // Menus cap to 60 Hz; the match keeps the user's rate.
  {
    user_settings* usrs = &usr->usrs;
    int cap = usrs->frame_limit_hz;
    bool limit = usrs->frame_limit;
    if (gdata->curr_screen != PLAYING) {
      limit = true;
      if (cap <= 0 || cap > 60) cap = 60;
    }
    env->config.frame_limit = limit;
    env->config.frame_limit_hz = cap;
  }

#ifdef __ANDROID__
  // Bigger text (and popup items) while in Settings, scaled to the screen.
  igGetStyle()->FontScaleMain =
      (gdata->curr_screen == SETTINGS ? 1.5f : 1.0f) * usr->ui_scale;
#endif

  tprof_begin(TPROF_IMGUI_NEW);
  imgui_prerender(env);
  tprof_end(TPROF_IMGUI_NEW);
  tprof_begin(TPROF_VIEWPORT);
  ui_viewport(env);
  tprof_end(TPROF_VIEWPORT);

  igSetNextWindowPos(igGetMainViewport()->Pos, ImGuiCond_None, (ImVec2){});
  igSetNextWindowSize(igGetMainViewport()->Size, ImGuiCond_None);
  igPushStyleVar_Float(ImGuiStyleVar_WindowBorderSize, 0);
  igBegin("##fullscreen_holder", NULL,
          ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoTitleBar |
              ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking |
              ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
  igPopStyleVar(1);
  tprof_begin(TPROF_SCREEN);
  switch (usr->gdata.curr_screen) {
    case TITLE_SCREEN:
      ui_title_screen(env);
      break;
    case SKIN_EDITOR:
      ui_skin_editor(env);
      break;
    case PLAYING:
      game_loop(env);
      break;
    case SETTINGS:
      ui_settings(env);
      break;
    case SERVER_LIST:
      ui_server_list(env);
      break;
  }
  tprof_end(TPROF_SCREEN);
  igEnd();



  tprof_begin(TPROF_IMGUI_RENDER);
  igRender();
  tprof_end(TPROF_IMGUI_RENDER);
  if (tcontext_begin(ctx)) {
    renderer_render(usr->r, ctx, (vec4){0.086f, 0.109f, 0.133f, 1});
    tcontext_clear(ctx, (vec4){0.086f, 0.109f, 0.133f, 1.0f});
    imgui_render(env, ctx->frames[ctx->current_frame].cmd);
#ifndef __ANDROID__
    renderer_render_cursor(usr->r, ctx);
#endif
    kill_photos_capture_ui(env);
    tcontext_end(ctx);
    kill_photos_submit(env);
    kill_photos_finish(env);
  }
  renderer_clear_instances(usr->r);
  if (usr->pending_fif) {
    usr->pending_fif = false;
    tcontext_set_fif(ctx, usr->usrs.frames_in_flight);
    env->config.fif = usr->usrs.frames_in_flight;
  }
}

void tresize(tenv* env) { ui_viewport_resize(env); }

TDEF_ENTRY();