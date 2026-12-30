#ifndef USER_SETTINGS_H
#define USER_SETTINGS_H

#include <cglm/cglm.h>
#include <stdbool.h>
#include <stdint.h>

#include "../constants.h"

typedef struct hotkey {
  int key;
  bool active;
  int mode;
  char description[MAX_HOTKEY_DESC_LENGTH + 1];
} hotkey;

typedef struct gameplay_mode {
  bool food_flicker;
  bool food_float;
  bool uniform_food_color;
  bool show_boost;
  bool show_shadows;
  bool show_background;
  bool show_accessories;
  bool death_effect;
  bool player_names_outline;
  bool const_food_scale;
  int food_type;
  int boost_type;
  int render_mode;
  float food_scale;
  float qsm;
  float bg_scale;
  float boost_strength;
  vec3 food_color;
} gameplay_mode;

typedef struct hud_layout {
  vec2 joystick_pos;  // normalized 0..1
  vec2 boost_pos;
  vec2 zoom_pos;
  float zoom_angle;   // radians
  vec2 hotkey_pos[NUM_HOTKEYS];
  bool hotkey_shown[NUM_HOTKEYS];
  // Per-widget size multipliers (appended for file compatibility).
  float joystick_scale;
  float boost_scale;
  float zoom_scale;
  float hotkey_scale[NUM_HOTKEYS];
  // Movable HUD blocks (normalized) and opacities.
  vec2 minimap_pos;
  vec2 lb_pos;
  vec2 stats_pos;
  vec2 krs_pos;
  float joystick_opacity;
  float boost_opacity;
  float zoom_opacity;
  float hotkey_opacity[NUM_HOTKEYS];
  float minimap_opacity;
  float lb_opacity;
  float stats_opacity;
  float krs_opacity;
  float minimap_scale;
  float lb_scale;
  float stats_scale;
  float krs_scale;
  vec2 zoom_minus_pos;  // independent from zoom_pos (the + button)
} hud_layout;

typedef struct user_settings {
  char version[4];
  char nickname[MAX_NICKNAME_LEN + 1];
  char ipv4[MAX_IPV4_LEN + 1];
  char skin_code[MAX_SKIN_CODE_LEN + 1];
  uint8_t accessory;
  bool custom_skin;
  uint8_t default_skin;
  int score;
  double play_time;
  int kills;
  font_size ui_font_size;
  font_size lb_font_size;
  font_size snake_names_font_size;
  font_size stats_font_size;

  vec3 bd_color;
  vec4 laser_color;
  int laser_thickness;
  int cursor_size;
  int minimap_size;
  bool restart_rc;
  bool quit_mc;
  bool vsync;  // legacy, ignored: FIFO is the only present mode
  int control_mode;  // Android: 0 classic, 1 joystick, 2 arrow
  int zoom_mode;     // Android: 0 slider, 1 buttons, 2 pinch
  bool frame_limit;
  bool smooth_zoom;
  bool snake_scores;
  bool instant_restart;
  float zoom_step;
  int bot_radius_mult;
  int bot_follow_circle_score;

  gameplay_mode modes[2];

  hotkey hotkeys[NUM_HOTKEYS];
  float render_scale;

  // On-screen control layout (must stay at the end: append-only file format).
  hud_layout hud;

  // Appended in 2.6.2: save a cropped game-only photo on each kill.
  bool save_kill_photos;
  int kill_photo_format;  // 0 PNG, 1 JPEG
  int frames_in_flight;   // 2..3, applied immediately
  int extra_swapchain_images;  // legacy, ignored
  int frame_limit_hz;         // frame limiter target, 0 = panel max
  int kill_photo_aspect;      // 0 1:1, 1 16:9, 2 20:9, 3 19.5:9, 4 16:10, 5 4:3, 6 3:2
  bool show_antennas[2];
  bool show_special_eyes[2];
  int ntl_tag_id;
  char ntl_tag_pass[40];
  bool show_ntl_tags;
  int ntl_tag_visibility;
  bool ntl_team_enabled;
  char ntl_team_id[64];
  char ntl_auth_key[64];
  char ntl_client_id[16];
  vec2 team_list_pos;
  float team_list_scale;
  float team_list_opacity;
  vec2 team_chat_pos;
  float team_chat_scale;
  float team_chat_opacity;
} user_settings;

// Settings file layout: a small header followed by the struct. The size lets
// newer builds read older files without throwing everything away. Fields must
// be appended at the end of user_settings to stay migration-friendly.
#define USER_SETTINGS_MAGIC 0x31534C56u  // "VLS1"

typedef struct user_settings_file_header {
  uint32_t magic;
  uint32_t size;
} user_settings_file_header;

void user_settings_default(user_settings* usr_settings);
void hud_layout_default(hud_layout* hud);
void read_user_settings(user_settings* usr_settings);
void save_user_settings(user_settings* usr_settings);

#endif