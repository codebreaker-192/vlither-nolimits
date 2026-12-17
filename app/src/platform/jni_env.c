#include "platform/jni_env.h"

#include <stddef.h>

#if defined(__ANDROID__) || defined(TJNI_HOST_TEST)

JNIEnv* jni_env_acquire(JavaVM* vm, bool* attached_by_us) {
  if (attached_by_us) *attached_by_us = false;
  if (!vm) return NULL;
  JNIEnv* env = NULL;
  jint status = (*vm)->GetEnv(vm, (void**)&env, JNI_VERSION_1_6);
  if (status == JNI_EDETACHED) {
    if ((*vm)->AttachCurrentThread(vm, &env, NULL) != JNI_OK) return NULL;
    if (attached_by_us) *attached_by_us = true;
  } else if (status != JNI_OK) {
    return NULL;
  }
  return env;
}

void jni_env_release(JavaVM* vm, bool* attached_by_us) {
  if (!attached_by_us || !*attached_by_us) return;
  *attached_by_us = false;
  if (vm) (*vm)->DetachCurrentThread(vm);
}

#else

JNIEnv* jni_env_acquire(JavaVM* vm, bool* attached_by_us) {
  (void)vm;
  if (attached_by_us) *attached_by_us = false;
  return NULL;
}

void jni_env_release(JavaVM* vm, bool* attached_by_us) {
  (void)vm;
  if (attached_by_us) *attached_by_us = false;
}

#endif
