#ifndef GAME_KILL_PHOTO_JNI_H
#define GAME_KILL_PHOTO_JNI_H

#include <stdbool.h>

#if defined(__ANDROID__) || defined(TJNI_HOST_TEST)
#include <jni.h>
#endif

#define KILL_PHOTO_MAX_NAMES 16

typedef struct kill_photo_hud {
  int name_count;
  const char* const* names;
  const float* name_xy;
  const float* name_rgb;
  const float* assist_line;
  float assist_thickness;
  float name_px;
} kill_photo_hud;

#if defined(__ANDROID__) || defined(TJNI_HOST_TEST)
bool kill_photo_save(JNIEnv* jni, jobject activity, const unsigned char* image,
                     int image_size, int format, int kill_count, int rank,
                     int total, int score, const char* nickname,
                     const kill_photo_hud* hud);
#endif

#endif
