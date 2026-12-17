#ifndef USER_H
#define USER_H

#include "imgui_setup.h"
#include "rendering/renderer.h"

#define CIMGUI_DEFINE_ENUMS_AND_STRUCTS
#include "cimgui/cimgui.h"
#include "cimgui/cimgui_impl.h"
#include "constants.h"

#include "game/game_data.h"
#include "game/touch_controls.h"
#include "game/user_settings.h"

#ifdef __ANDROID__
#include <jni.h>
#endif



// JNI bridge from the native thread (GameActivity or SDL).
JNIEnv* tandroid_jni_env(void);
// Detaches the thread again if tandroid_jni_env had to attach it.
void tandroid_jni_env_release(JNIEnv* env);
jobject tandroid_activity(void);

// Opens the native Android text editor for a settings field (0 nickname,
// 1 ipv4, 2 skin code).
void app_open_text_dialog(int field, const char* title, const char* value);

// Battery temperature in Celsius (0 when unavailable).
float app_battery_temperature(void);

TDEF_USER_DATA({
  renderer* r;

  struct {
    ImFont* mono_font[NUM_FONT_SIZES];
    ImFont* regular_font[NUM_FONT_SIZES];
    ImFont* mono_font_bold[NUM_FONT_SIZES];
    ImFont* regular_font_bold[NUM_FONT_SIZES];
  } imgui_data;

  struct {
    VkDescriptorSet* scene;
    VkDescriptorSet arrow;
    VkDescriptorSet joy_base;
    VkDescriptorSet joy_knob;
    VkDescriptorSet boost_btn;
    VkDescriptorSet hotkey_bg;
    VkDescriptorSet icon_assist;
    VkDescriptorSet icon_bot;
    VkDescriptorSet icon_restart;
    VkDescriptorSet icon_quit;
    VkDescriptorSet zoom_in;
    VkDescriptorSet zoom_out;
    VkDescriptorSet zoom_track;
    VkDescriptorSet zoom_knob;
    VkDescriptorSet zoom_bg;
    VkDescriptorSet globe;
  } viewport_widget;

  game_data gdata;
  user_settings usrs;
  touch_controls tcontrols;
  // UI scale for the current screen resolution (1.0 = 1080p tall).
  float ui_scale;
  // Recreate the game viewport after the current frame (safe point).
  bool pending_viewport_resize;
  bool pending_fif;
});

#endif