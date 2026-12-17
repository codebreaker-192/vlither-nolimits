#include "fake_jni.h"

#include <stdarg.h>
#include <string.h>

fake_jni_state fake;

static fake_array array_pool[FAKE_ARRAY_POOL];
static JNIEnv fake_env_value;

static fake_array* _pool_find(jobject ref) {
  for (int i = 0; i < FAKE_ARRAY_POOL; i++)
    if ((jobject)&array_pool[i] == ref) return &array_pool[i];
  return NULL;
}

static fake_array* _pool_alloc(bool is_float, jsize size) {
  for (int i = 0; i < FAKE_ARRAY_POOL; i++) {
    if (!array_pool[i].used) {
      fake_array* a = &array_pool[i];
      memset(a, 0, sizeof(*a));
      a->used = true;
      a->is_float = is_float;
      a->size = size;
      return a;
    }
  }
  return NULL;
}

static jclass mock_get_object_class(JNIEnv* env, jobject obj) {
  (void)env;
  (void)obj;
  fake.get_object_class_calls++;
  return fake.get_object_class_return;
}

static jmethodID mock_get_method_id(JNIEnv* env, jclass cls, const char* name,
                                    const char* signature) {
  (void)env;
  (void)cls;
  fake.get_method_id_calls++;
  fake.signature_ok = name && signature &&
                      strcmp(name, "saveKillPhoto") == 0 &&
                      strcmp(signature, "([BIIIII[B[F[F[B[FFF)V") == 0;
  if (!fake.signature_ok) fake.pending_exception = true;
  return fake.get_method_id_return;
}

static jbyteArray mock_new_byte_array(JNIEnv* env, jsize len) {
  (void)env;
  fake.new_byte_array_calls++;
  if (fake.new_byte_array_fail_at == fake.new_byte_array_calls) {
    fake.pending_exception = true;
    return NULL;
  }
  if (len < 0 || (size_t)len > FAKE_BYTE_CAPACITY) {
    fake.bounds_error = true;
    return NULL;
  }
  return (jbyteArray)_pool_alloc(false, len);
}

static jfloatArray mock_new_float_array(JNIEnv* env, jsize len) {
  (void)env;
  fake.new_float_array_calls++;
  if (fake.new_float_array_fail_at == fake.new_float_array_calls) {
    fake.pending_exception = true;
    return NULL;
  }
  if (len < 0 || (size_t)len > FAKE_FLOAT_CAPACITY) {
    fake.bounds_error = true;
    return NULL;
  }
  return (jfloatArray)_pool_alloc(true, len);
}

static void mock_set_byte_array_region(JNIEnv* env, jbyteArray array,
                                       jsize start, jsize len,
                                       const jbyte* buf) {
  (void)env;
  fake.set_byte_array_region_calls++;
  fake_array* a = _pool_find((jobject)array);
  if (!a || a->is_float || start < 0 || len < 0 || start > a->size ||
      len > a->size - start) {
    fake.bounds_error = true;
    return;
  }
  memcpy(a->bytes + start, buf, (size_t)len);
}

static void mock_set_float_array_region(JNIEnv* env, jfloatArray array,
                                        jsize start, jsize len,
                                        const jfloat* buf) {
  (void)env;
  fake.set_float_array_region_calls++;
  fake_array* a = _pool_find((jobject)array);
  if (!a || !a->is_float || start < 0 || len < 0 || start > a->size ||
      len > a->size - start) {
    fake.bounds_error = true;
    return;
  }
  memcpy(a->floats + start, buf, (size_t)len * sizeof(float));
}

static void mock_call_void_method(JNIEnv* env, jobject obj, jmethodID method,
                                  ...) {
  (void)env;
  (void)obj;
  (void)method;
  fake.call_void_method_calls++;
  va_list ap;
  va_start(ap, method);
  fake.call_image = va_arg(ap, jbyteArray);
  fake.call_format = va_arg(ap, jint);
  fake.call_kill_count = va_arg(ap, jint);
  fake.call_rank = va_arg(ap, jint);
  fake.call_total = va_arg(ap, jint);
  fake.call_score = va_arg(ap, jint);
  fake.call_nickname = va_arg(ap, jbyteArray);
  fake.call_name_xy = va_arg(ap, jfloatArray);
  fake.call_name_rgb = va_arg(ap, jfloatArray);
  fake.call_name_text = va_arg(ap, jbyteArray);
  fake.call_assist = va_arg(ap, jfloatArray);
  // Default argument promotions: float travels as double.
  fake.call_assist_thickness = (jfloat)va_arg(ap, double);
  fake.call_name_px = (jfloat)va_arg(ap, double);
  va_end(ap);
  if (fake.throw_from_call_void_method) fake.pending_exception = true;
}

static jboolean mock_exception_check(JNIEnv* env) {
  (void)env;
  return fake.pending_exception ? JNI_TRUE : JNI_FALSE;
}

static void mock_exception_describe(JNIEnv* env) {
  (void)env;
  fake.exception_describe_calls++;
}

static void mock_exception_clear(JNIEnv* env) {
  (void)env;
  fake.pending_exception = false;
  fake.exception_clear_calls++;
}

static void mock_delete_local_ref(JNIEnv* env, jobject ref) {
  (void)env;
  fake.delete_local_ref_calls++;
  fake_array* a = _pool_find(ref);
  // Content is kept on purpose so tests can still inspect it afterwards.
  if (a) a->used = false;
}

static struct JNINativeInterface fake_table;
static bool table_ready = false;

static void _ensure_table(void) {
  if (table_ready) return;
  table_ready = true;
  fake_table.GetObjectClass = mock_get_object_class;
  fake_table.GetMethodID = mock_get_method_id;
  fake_table.NewByteArray = mock_new_byte_array;
  fake_table.NewFloatArray = mock_new_float_array;
  fake_table.SetByteArrayRegion = mock_set_byte_array_region;
  fake_table.SetFloatArrayRegion = mock_set_float_array_region;
  fake_table.CallVoidMethod = mock_call_void_method;
  fake_table.ExceptionCheck = mock_exception_check;
  fake_table.ExceptionDescribe = mock_exception_describe;
  fake_table.ExceptionClear = mock_exception_clear;
  fake_table.DeleteLocalRef = mock_delete_local_ref;
}

void fake_jni_reset(void) {
  _ensure_table();
  memset(&fake, 0, sizeof(fake));
  memset(array_pool, 0, sizeof(array_pool));
  fake.get_object_class_return = (jclass)0x1;
  fake.get_method_id_return = (jmethodID)0x2;
}

JNIEnv* fake_jni_env(void) {
  _ensure_table();
  fake_env_value = &fake_table;
  return &fake_env_value;
}

// ---------------------------------------------------------------------------
// Fake JavaVM for the AttachCurrentThread / DetachCurrentThread tests.
// ---------------------------------------------------------------------------

atomic_int fake_vm_attach_calls;
atomic_int fake_vm_detach_calls;

static atomic_int vm_get_env_status;
static atomic_int vm_attach_status;

static JNIEnv attached_env_value = &fake_table;

JNIEnv* fake_attached_env(void) { return &attached_env_value; }

static jint mock_get_env(JavaVM* vm, void** penv, jint version) {
  (void)vm;
  (void)version;
  if (penv) *penv = (void*)*fake_attached_env();
  return atomic_load(&vm_get_env_status);
}

static jint mock_attach_impl(JavaVM* vm, JNIEnv** penv, void* args) {
  (void)vm;
  (void)args;
  atomic_fetch_add(&fake_vm_attach_calls, 1);
  jint status = atomic_load(&vm_attach_status);
  if (status == JNI_OK && penv) *penv = fake_attached_env();
  return status;
}

static jint mock_detach(JavaVM* vm) {
  (void)vm;
  atomic_fetch_add(&fake_vm_detach_calls, 1);
  return JNI_OK;
}

// Fully initialized so -Wextra stays quiet about missing field initializers.
static struct JNIInvokeInterface vm_table = {
    .reserved0 = NULL,
    .reserved1 = NULL,
    .reserved2 = NULL,
    .DestroyJavaVM = NULL,
    .AttachCurrentThread = mock_attach_impl,
    .DetachCurrentThread = mock_detach,
    .GetEnv = mock_get_env,
    .AttachCurrentThreadAsDaemon = NULL,
};

static JavaVM vm_value = &vm_table;

JavaVM* fake_java_vm(void) { return &vm_value; }

void fake_vm_reset(void) {
  atomic_store(&fake_vm_attach_calls, 0);
  atomic_store(&fake_vm_detach_calls, 0);
  atomic_store(&vm_get_env_status, JNI_OK);
  atomic_store(&vm_attach_status, JNI_OK);
}

void fake_vm_set_get_env_status(jint status) {
  atomic_store(&vm_get_env_status, status);
}

void fake_vm_set_attach_status(jint status) {
  atomic_store(&vm_attach_status, status);
}
