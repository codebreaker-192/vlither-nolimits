#include <pthread.h>
#include <stdatomic.h>

#include "fake_jni.h"
#include "platform/jni_env.h"
#include "test_framework.h"

TEST(jni_env_attaches_when_detached) {
  fake_vm_reset();
  fake_vm_set_get_env_status(JNI_EDETACHED);
  bool attached = false;
  JNIEnv* env = jni_env_acquire(fake_java_vm(), &attached);
  ASSERT_TRUE(env != NULL);
  ASSERT_TRUE(attached);
  ASSERT_EQ_INT(1, atomic_load(&fake_vm_attach_calls));
  ASSERT_EQ_INT(0, atomic_load(&fake_vm_detach_calls));

  jni_env_release(fake_java_vm(), &attached);
  ASSERT_FALSE(attached);
  ASSERT_EQ_INT(1, atomic_load(&fake_vm_detach_calls));
}

TEST(jni_env_leaves_preexisting_thread_attached) {
  fake_vm_reset();
  fake_vm_set_get_env_status(JNI_OK);
  bool attached = true;  // stale value must be cleared
  JNIEnv* env = jni_env_acquire(fake_java_vm(), &attached);
  ASSERT_TRUE(env != NULL);
  ASSERT_FALSE(attached);
  ASSERT_EQ_INT(0, atomic_load(&fake_vm_attach_calls));

  jni_env_release(fake_java_vm(), &attached);
  ASSERT_EQ_INT(0, atomic_load(&fake_vm_detach_calls));
}

TEST(jni_env_attach_failure_reports_null) {
  fake_vm_reset();
  fake_vm_set_get_env_status(JNI_EDETACHED);
  fake_vm_set_attach_status(JNI_ERR);
  bool attached = false;
  ASSERT_TRUE(jni_env_acquire(fake_java_vm(), &attached) == NULL);
  ASSERT_FALSE(attached);
  ASSERT_EQ_INT(1, atomic_load(&fake_vm_attach_calls));
  ASSERT_EQ_INT(0, atomic_load(&fake_vm_detach_calls));
}

TEST(jni_env_get_env_error_reports_null) {
  fake_vm_reset();
  fake_vm_set_get_env_status(JNI_EVERSION);
  bool attached = false;
  ASSERT_TRUE(jni_env_acquire(fake_java_vm(), &attached) == NULL);
  ASSERT_FALSE(attached);
  ASSERT_EQ_INT(0, atomic_load(&fake_vm_attach_calls));
}

TEST(jni_env_null_vm) {
  bool attached = true;
  ASSERT_TRUE(jni_env_acquire(NULL, &attached) == NULL);
  ASSERT_FALSE(attached);
  jni_env_release(NULL, &attached);  // must not crash
  ASSERT_FALSE(attached);
}

TEST(jni_env_release_only_detaches_once) {
  fake_vm_reset();
  fake_vm_set_get_env_status(JNI_EDETACHED);
  bool attached = false;
  ASSERT_TRUE(jni_env_acquire(fake_java_vm(), &attached) != NULL);
  jni_env_release(fake_java_vm(), &attached);
  jni_env_release(fake_java_vm(), &attached);
  ASSERT_EQ_INT(1, atomic_load(&fake_vm_detach_calls));
}

// Each thread owns its own attached flag: every thread that had to attach
// must detach exactly once.
static atomic_int thread_errors;

static void* attach_detach_thread(void* unused) {
  (void)unused;
  bool attached = false;
  JNIEnv* env = jni_env_acquire(fake_java_vm(), &attached);
  if (!env || !attached) atomic_fetch_add(&thread_errors, 1);
  jni_env_release(fake_java_vm(), &attached);
  if (attached) atomic_fetch_add(&thread_errors, 1);
  return NULL;
}

TEST(jni_env_attach_detach_per_thread) {
  enum { THREADS = 8 };
  fake_vm_reset();
  fake_vm_set_get_env_status(JNI_EDETACHED);
  atomic_store(&thread_errors, 0);
  pthread_t threads[THREADS];
  for (int i = 0; i < THREADS; i++)
    ASSERT_EQ_INT(0, pthread_create(&threads[i], NULL, attach_detach_thread,
                                    NULL));
  for (int i = 0; i < THREADS; i++) pthread_join(threads[i], NULL);
  ASSERT_EQ_INT(0, atomic_load(&thread_errors));
  ASSERT_EQ_INT(THREADS, atomic_load(&fake_vm_attach_calls));
  ASSERT_EQ_INT(THREADS, atomic_load(&fake_vm_detach_calls));
}
