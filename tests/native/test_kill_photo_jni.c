#include <math.h>
#include <string.h>

#include "fake_jni.h"
#include "game/kill_photo_jni.h"
#include "test_framework.h"

static const unsigned char test_image[] = {0x89, 'P', 'N', 'G', 1, 2, 3, 4};

typedef struct hud_inputs {
  const char* names[KILL_PHOTO_MAX_NAMES];
  float xy[KILL_PHOTO_MAX_NAMES * 2];
  float rgb[KILL_PHOTO_MAX_NAMES * 3];
  float assist[8];
} hud_inputs;

static hud_inputs make_inputs(int name_count) {
  hud_inputs in;
  memset(&in, 0, sizeof(in));
  for (int i = 0; i < name_count && i < KILL_PHOTO_MAX_NAMES; i++) {
    in.names[i] = i == 0 ? "Ana" : "B\xC3\xB6" "b";
    in.xy[i * 2] = 10.0f + (float)i;
    in.xy[i * 2 + 1] = 20.0f + (float)i;
    in.rgb[i * 3] = 0.1f * (float)i;
    in.rgb[i * 3 + 1] = 0.2f;
    in.rgb[i * 3 + 2] = 0.3f;
  }
  for (int i = 0; i < 8; i++) in.assist[i] = (float)i / 8.0f;
  return in;
}

static kill_photo_hud make_hud(hud_inputs* in, int name_count) {
  return (kill_photo_hud){
      .name_count = name_count,
      .names = in->names,
      .name_xy = in->xy,
      .name_rgb = in->rgb,
      .assist_line = in->assist,
      .assist_thickness = 2.5f,
      .name_px = 12.0f,
  };
}

static bool save(hud_inputs* in, int name_count) {
  kill_photo_hud hud = make_hud(in, name_count);
  return kill_photo_save(fake_jni_env(), (jobject)0x10, test_image,
                         (int)sizeof(test_image), 1, 3, 7, 9, 1234, "jugador",
                         &hud);
}

static void reset_success(void) {
  fake_jni_reset();
  fake.get_object_class_return = (jclass)0x1;
  fake.get_method_id_return = (jmethodID)0x2;
}

TEST(kill_photo_rejects_null_env) {
  hud_inputs in = make_inputs(1);
  kill_photo_hud hud = make_hud(&in, 1);
  ASSERT_FALSE(kill_photo_save(NULL, (jobject)0x10, test_image,
                               (int)sizeof(test_image), 0, 0, 0, 0, 0, "n",
                               &hud));
}

TEST(kill_photo_rejects_null_activity) {
  hud_inputs in = make_inputs(1);
  kill_photo_hud hud = make_hud(&in, 1);
  ASSERT_FALSE(kill_photo_save(fake_jni_env(), NULL, test_image,
                               (int)sizeof(test_image), 0, 0, 0, 0, 0, "n",
                               &hud));
}

TEST(kill_photo_rejects_null_image) {
  reset_success();
  hud_inputs in = make_inputs(1);
  kill_photo_hud hud = make_hud(&in, 1);
  ASSERT_FALSE(
      kill_photo_save(fake_jni_env(), (jobject)0x10, NULL, 8, 0, 0, 0, 0, 0,
                      "n", &hud));
  ASSERT_EQ_INT(0, fake.call_void_method_calls);
}

TEST(kill_photo_rejects_nonpositive_size) {
  reset_success();
  hud_inputs in = make_inputs(1);
  kill_photo_hud hud = make_hud(&in, 1);
  ASSERT_FALSE(kill_photo_save(fake_jni_env(), (jobject)0x10, test_image, 0,
                               0, 0, 0, 0, 0, "n", &hud));
}

TEST(kill_photo_stops_when_get_object_class_fails) {
  reset_success();
  hud_inputs in = make_inputs(1);
  fake.get_object_class_return = NULL;
  ASSERT_FALSE(save(&in, 1));
  ASSERT_EQ_INT(0, fake.get_method_id_calls);
  ASSERT_EQ_INT(0, fake.new_byte_array_calls);
  ASSERT_EQ_INT(0, fake.call_void_method_calls);
}

TEST(kill_photo_stops_when_get_method_id_fails) {
  reset_success();
  hud_inputs in = make_inputs(1);
  fake.get_method_id_return = NULL;
  fake.pending_exception = true;  // what the VM would leave behind
  ASSERT_FALSE(save(&in, 1));
  ASSERT_EQ_INT(0, fake.new_byte_array_calls);
  ASSERT_EQ_INT(0, fake.call_void_method_calls);
  ASSERT_EQ_INT(1, fake.exception_describe_calls);
  ASSERT_EQ_INT(1, fake.exception_clear_calls);
  ASSERT_FALSE(fake.pending_exception);
}

TEST(kill_photo_stops_when_image_array_fails) {
  reset_success();
  hud_inputs in = make_inputs(1);
  fake.new_byte_array_fail_at = 1;
  ASSERT_FALSE(save(&in, 1));
  ASSERT_EQ_INT(1, fake.new_byte_array_calls);
  ASSERT_EQ_INT(0, fake.set_byte_array_region_calls);
  ASSERT_EQ_INT(0, fake.call_void_method_calls);
  ASSERT_EQ_INT(1, fake.exception_clear_calls);
  ASSERT_FALSE(fake.pending_exception);
}

TEST(kill_photo_stops_when_nickname_array_fails) {
  reset_success();
  hud_inputs in = make_inputs(1);
  fake.new_byte_array_fail_at = 2;
  ASSERT_FALSE(save(&in, 1));
  ASSERT_EQ_INT(0, fake.call_void_method_calls);
  // Only the image array existed and must have been released, plus the class.
  ASSERT_EQ_INT(2, fake.delete_local_ref_calls);
}

TEST(kill_photo_stops_when_name_text_array_fails) {
  reset_success();
  hud_inputs in = make_inputs(1);
  fake.new_byte_array_fail_at = 3;
  ASSERT_FALSE(save(&in, 1));
  ASSERT_EQ_INT(0, fake.call_void_method_calls);
  ASSERT_EQ_INT(3, fake.delete_local_ref_calls);  // image, nickname, class
}

TEST(kill_photo_stops_when_name_xy_array_fails) {
  reset_success();
  hud_inputs in = make_inputs(1);
  fake.new_float_array_fail_at = 1;
  ASSERT_FALSE(save(&in, 1));
  ASSERT_EQ_INT(0, fake.call_void_method_calls);
  // name_rgb is still created after name_xy fails, so 4 arrays + class.
  ASSERT_EQ_INT(5, fake.delete_local_ref_calls);
}

TEST(kill_photo_stops_when_name_rgb_array_fails) {
  reset_success();
  hud_inputs in = make_inputs(1);
  fake.new_float_array_fail_at = 2;
  ASSERT_FALSE(save(&in, 1));
  ASSERT_EQ_INT(0, fake.call_void_method_calls);
  ASSERT_EQ_INT(5, fake.delete_local_ref_calls);
}

TEST(kill_photo_stops_when_assist_array_fails) {
  reset_success();
  hud_inputs in = make_inputs(1);
  fake.new_float_array_fail_at = 3;
  ASSERT_FALSE(save(&in, 1));
  ASSERT_EQ_INT(0, fake.call_void_method_calls);
  ASSERT_EQ_INT(6, fake.delete_local_ref_calls);
}

TEST(kill_photo_happy_path) {
  reset_success();
  hud_inputs in = make_inputs(2);
  ASSERT_TRUE(save(&in, 2));
  ASSERT_TRUE(fake.signature_ok);
  ASSERT_FALSE(fake.bounds_error);
  ASSERT_FALSE(fake.pending_exception);
  ASSERT_EQ_INT(1, fake.call_void_method_calls);

  ASSERT_EQ_INT(1, fake.call_format);
  ASSERT_EQ_INT(3, fake.call_kill_count);
  ASSERT_EQ_INT(7, fake.call_rank);
  ASSERT_EQ_INT(9, fake.call_total);
  ASSERT_EQ_INT(1234, fake.call_score);
  ASSERT_TRUE(fabsf(fake.call_assist_thickness - 2.5f) < 1e-6f);
  ASSERT_TRUE(fabsf(fake.call_name_px - 12.0f) < 1e-6f);

  fake_array* image = (fake_array*)(void*)fake.call_image;
  ASSERT_TRUE(image != NULL);
  ASSERT_EQ_INT((int)sizeof(test_image), image->size);
  ASSERT_TRUE(memcmp(image->bytes, test_image, sizeof(test_image)) == 0);

  fake_array* nick = (fake_array*)(void*)fake.call_nickname;
  ASSERT_EQ_INT(7, nick->size);
  ASSERT_TRUE(memcmp(nick->bytes, "jugador", 7) == 0);

  // "Ana\0Böb\0"
  static const char expected_names[] = "Ana\0B\xC3\xB6" "b";
  fake_array* names = (fake_array*)(void*)fake.call_name_text;
  ASSERT_EQ_INT(9, names->size);
  ASSERT_TRUE(memcmp(names->bytes, expected_names, 9) == 0);

  fake_array* xy = (fake_array*)(void*)fake.call_name_xy;
  ASSERT_EQ_INT(4, xy->size);
  ASSERT_TRUE(xy->floats[0] == 10.0f && xy->floats[1] == 20.0f);
  ASSERT_TRUE(xy->floats[2] == 11.0f && xy->floats[3] == 21.0f);

  fake_array* rgb = (fake_array*)(void*)fake.call_name_rgb;
  ASSERT_EQ_INT(6, rgb->size);
  ASSERT_TRUE(rgb->floats[0] == 0.0f && rgb->floats[1] == 0.2f);
  ASSERT_TRUE(rgb->floats[5] == 0.3f);

  fake_array* assist = (fake_array*)(void*)fake.call_assist;
  ASSERT_EQ_INT(8, assist->size);
  for (int i = 0; i < 8; i++)
    ASSERT_TRUE(assist->floats[i] == in.assist[i]);

  // Every local reference (class + 6 arrays) released.
  ASSERT_EQ_INT(7, fake.delete_local_ref_calls);
}

TEST(kill_photo_clamps_name_count) {
  reset_success();
  hud_inputs in = make_inputs(KILL_PHOTO_MAX_NAMES);
  ASSERT_TRUE(save(&in, KILL_PHOTO_MAX_NAMES + 4));
  ASSERT_FALSE(fake.bounds_error);
  fake_array* xy = (fake_array*)(void*)fake.call_name_xy;
  fake_array* rgb = (fake_array*)(void*)fake.call_name_rgb;
  ASSERT_EQ_INT(KILL_PHOTO_MAX_NAMES * 2, xy->size);
  ASSERT_EQ_INT(KILL_PHOTO_MAX_NAMES * 3, rgb->size);
}

TEST(kill_photo_null_hud) {
  reset_success();
  ASSERT_TRUE(kill_photo_save(fake_jni_env(), (jobject)0x10, test_image,
                              (int)sizeof(test_image), 0, 0, 0, 0, 0, "n",
                              NULL));
  ASSERT_EQ_INT(1, fake.call_void_method_calls);
  fake_array* assist = (fake_array*)(void*)fake.call_assist;
  for (int i = 0; i < 8; i++) ASSERT_TRUE(assist->floats[i] == 0.0f);
}

TEST(kill_photo_clears_exception_from_callback) {
  reset_success();
  hud_inputs in = make_inputs(1);
  fake.throw_from_call_void_method = true;
  ASSERT_TRUE(save(&in, 1));
  ASSERT_EQ_INT(1, fake.call_void_method_calls);
  ASSERT_EQ_INT(1, fake.exception_describe_calls);
  ASSERT_EQ_INT(1, fake.exception_clear_calls);
  ASSERT_FALSE(fake.pending_exception);
}
