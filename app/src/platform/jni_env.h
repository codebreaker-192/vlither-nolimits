#ifndef PLATFORM_JNI_ENV_H
#define PLATFORM_JNI_ENV_H

#include <stdbool.h>

#if defined(__ANDROID__) || defined(TJNI_HOST_TEST)
#include <jni.h>
#else
typedef void JNIEnv;
typedef void JavaVM;
#endif

JNIEnv* jni_env_acquire(JavaVM* vm, bool* attached_by_us);

void jni_env_release(JavaVM* vm, bool* attached_by_us);

#endif
