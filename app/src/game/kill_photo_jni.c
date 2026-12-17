#include "game/kill_photo_jni.h"

#if defined(__ANDROID__) || defined(TJNI_HOST_TEST)

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define KILL_PHOTO_METHOD "saveKillPhoto"
#define KILL_PHOTO_SIGNATURE "([BIIIII[B[F[F[B[FFF)V"

static char* _build_name_text(const kill_photo_hud* hud, int name_count,
                              int* out_len) {
  int text_len = 0;
  for (int i = 0; i < name_count; i++) {
    const char* name = hud->names[i] ? hud->names[i] : "";
    size_t len = strlen(name);
    if (len > (size_t)(INT_MAX - text_len - 1)) return NULL;
    text_len += (int)len + 1;
  }
  char* buffer = malloc(text_len > 0 ? (size_t)text_len : 1);
  if (!buffer) return NULL;
  int pos = 0;
  for (int i = 0; i < name_count; i++) {
    const char* name = hud->names[i] ? hud->names[i] : "";
    int len = (int)strlen(name);
    memcpy(buffer + pos, name, (size_t)len);
    pos += len;
    buffer[pos++] = 0;
  }
  *out_len = text_len;
  return buffer;
}

bool kill_photo_save(JNIEnv* jni, jobject activity, const unsigned char* image,
                     int image_size, int format, int kill_count, int rank,
                     int total, int score, const char* nickname,
                     const kill_photo_hud* hud) {
  if (!jni || !activity || !image || image_size <= 0) return false;
  if (!nickname) nickname = "";

  int name_count = 0;
  if (hud && hud->name_count > 0 && hud->names && hud->name_xy &&
      hud->name_rgb) {
    name_count = hud->name_count;
    if (name_count > KILL_PHOTO_MAX_NAMES) name_count = KILL_PHOTO_MAX_NAMES;
  }

  bool called = false;
  jclass cls = NULL;
  jmethodID method = NULL;
  jbyteArray image_bytes = NULL;
  jbyteArray nick_bytes = NULL;
  jfloatArray name_xy = NULL;
  jfloatArray name_rgb = NULL;
  jbyteArray name_text = NULL;
  jfloatArray assist = NULL;
  char* text_buffer = NULL;
  int text_len = 0;

  cls = (*jni)->GetObjectClass(jni, activity);
  if (!cls || (*jni)->ExceptionCheck(jni)) goto cleanup;
  method = (*jni)->GetMethodID(jni, cls, KILL_PHOTO_METHOD,
                               KILL_PHOTO_SIGNATURE);
  if (!method || (*jni)->ExceptionCheck(jni)) goto cleanup;

  image_bytes = (*jni)->NewByteArray(jni, (jsize)image_size);
  if (!image_bytes || (*jni)->ExceptionCheck(jni)) goto cleanup;
  (*jni)->SetByteArrayRegion(jni, image_bytes, 0, (jsize)image_size,
                             (const jbyte*)image);
  if ((*jni)->ExceptionCheck(jni)) goto cleanup;

  jint nick_len = (jint)strlen(nickname);
  nick_bytes = (*jni)->NewByteArray(jni, nick_len);
  if (!nick_bytes || (*jni)->ExceptionCheck(jni)) goto cleanup;
  (*jni)->SetByteArrayRegion(jni, nick_bytes, 0, nick_len,
                             (const jbyte*)nickname);
  if ((*jni)->ExceptionCheck(jni)) goto cleanup;

  text_buffer = _build_name_text(hud, name_count, &text_len);
  if (!text_buffer) goto cleanup;
  name_text = (*jni)->NewByteArray(jni, text_len);
  if (!name_text || (*jni)->ExceptionCheck(jni)) goto cleanup;
  if (text_len > 0)
    (*jni)->SetByteArrayRegion(jni, name_text, 0, text_len,
                               (const jbyte*)text_buffer);

  name_xy = (*jni)->NewFloatArray(jni, name_count * 2);
  name_rgb = (*jni)->NewFloatArray(jni, name_count * 3);
  if (!name_xy || !name_rgb || (*jni)->ExceptionCheck(jni)) goto cleanup;
  for (int i = 0; i < name_count; i++) {
    (*jni)->SetFloatArrayRegion(jni, name_xy, i * 2, 2, hud->name_xy + i * 2);
    (*jni)->SetFloatArrayRegion(jni, name_rgb, i * 3, 3, hud->name_rgb + i * 3);
  }
  if ((*jni)->ExceptionCheck(jni)) goto cleanup;

  static const float zero_line[8] = {0};
  assist = (*jni)->NewFloatArray(jni, 8);
  if (!assist || (*jni)->ExceptionCheck(jni)) goto cleanup;
  (*jni)->SetFloatArrayRegion(jni, assist, 0, 8,
                              hud && hud->assist_line ? hud->assist_line
                                                      : zero_line);
  if ((*jni)->ExceptionCheck(jni)) goto cleanup;

  (*jni)->CallVoidMethod(jni, activity, method, image_bytes, format,
                        kill_count, rank, total, score, nick_bytes, name_xy,
                        name_rgb, name_text, assist,
                        hud ? hud->assist_thickness : 0.0f,
                        hud ? hud->name_px : 0.0f);
  called = true;

cleanup:
  if ((*jni)->ExceptionCheck(jni)) {
    (*jni)->ExceptionDescribe(jni);
    (*jni)->ExceptionClear(jni);
  }
  if (assist) (*jni)->DeleteLocalRef(jni, assist);
  if (name_text) (*jni)->DeleteLocalRef(jni, name_text);
  if (name_rgb) (*jni)->DeleteLocalRef(jni, name_rgb);
  if (name_xy) (*jni)->DeleteLocalRef(jni, name_xy);
  if (nick_bytes) (*jni)->DeleteLocalRef(jni, nick_bytes);
  if (image_bytes) (*jni)->DeleteLocalRef(jni, image_bytes);
  if (cls) (*jni)->DeleteLocalRef(jni, cls);
  free(text_buffer);
  return called;
}

#endif
