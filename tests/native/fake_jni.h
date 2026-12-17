#ifndef FAKE_JNI_H
#define FAKE_JNI_H

#include <jni.h>
#include <stdatomic.h>
#include <stdbool.h>

#define FAKE_ARRAY_POOL 8
#define FAKE_BYTE_CAPACITY 4096
#define FAKE_FLOAT_CAPACITY 64

// One fake Java array: byte and float payloads share the slot.
typedef struct fake_array {
  bool used;
  bool is_float;
  jsize size;
  unsigned char bytes[FAKE_BYTE_CAPACITY];
  float floats[FAKE_FLOAT_CAPACITY];
} fake_array;

typedef struct fake_jni_state {
  bool pending_exception;
  bool bounds_error;
  bool signature_ok;
  bool throw_from_call_void_method;

  jclass get_object_class_return;
  jmethodID get_method_id_return;
  int new_byte_array_fail_at;   // 1-based call index, 0 = never fail
  int new_float_array_fail_at;  // 1-based call index, 0 = never fail

  int get_object_class_calls;
  int get_method_id_calls;
  int new_byte_array_calls;
  int new_float_array_calls;
  int set_byte_array_region_calls;
  int set_float_array_region_calls;
  int call_void_method_calls;
  int delete_local_ref_calls;
  int exception_describe_calls;
  int exception_clear_calls;

  // Arguments captured from the CallVoidMethod under test.
  jbyteArray call_image;
  jint call_format;
  jint call_kill_count;
  jint call_rank;
  jint call_total;
  jint call_score;
  jbyteArray call_nickname;
  jfloatArray call_name_xy;
  jfloatArray call_name_rgb;
  jbyteArray call_name_text;
  jfloatArray call_assist;
  jfloat call_assist_thickness;
  jfloat call_name_px;
} fake_jni_state;

extern fake_jni_state fake;

void fake_jni_reset(void);
JNIEnv* fake_jni_env(void);

// JavaVM used by the attach/detach tests.
extern atomic_int fake_vm_attach_calls;
extern atomic_int fake_vm_detach_calls;

void fake_vm_reset(void);
void fake_vm_set_get_env_status(jint status);
void fake_vm_set_attach_status(jint status);
JavaVM* fake_java_vm(void);
JNIEnv* fake_attached_env(void);

#endif
