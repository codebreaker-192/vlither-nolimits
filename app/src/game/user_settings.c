#include "user_settings.h"

#include <stddef.h>
#include <string.h>
#include <thermite.h>

void hud_layout_default(hud_layout* hud) {
  hud->joystick_pos[0] = 0.18f;
  hud->joystick_pos[1] = 0.72f;
  hud->boost_pos[0] = 0.87f;
  hud->boost_pos[1] = 0.74f;
  hud->zoom_pos[0] = 0.03f;
  hud->zoom_pos[1] = 0.45f;
  hud->zoom_minus_pos[0] = 0.03f;
  hud->zoom_minus_pos[1] = 0.58f;
  hud->zoom_angle = 0.0f;
  hud->joystick_scale = 1.0f;
  hud->boost_scale = 1.0f;
  hud->zoom_scale = 1.0f;
  hud->minimap_pos[0] = 0.01f;
  hud->minimap_pos[1] = 0.01f;
  hud->lb_pos[0] = 0.75f;
  hud->lb_pos[1] = 0.02f;
  hud->stats_pos[0] = 0.5f;
  hud->stats_pos[1] = 0.97f;
  hud->krs_pos[0] = 0.5f;
  hud->krs_pos[1] = 0.015f;
  hud->joystick_opacity = 1.0f;
  hud->boost_opacity = 1.0f;
  hud->zoom_opacity = 1.0f;
  hud->minimap_opacity = 1.0f;
  hud->lb_opacity = 1.0f;
  hud->stats_opacity = 1.0f;
  hud->krs_opacity = 1.0f;
  hud->minimap_scale = 1.0f;
  hud->lb_scale = 1.0f;
  hud->stats_scale = 1.0f;
  hud->krs_scale = 1.0f;
  for (int i = 0; i < NUM_HOTKEYS; i++) {
    hud->hotkey_pos[i][0] = 0.5f;
    hud->hotkey_pos[i][1] = 0.55f + i * 0.03f;
    hud->hotkey_shown[i] = false;
    hud->hotkey_scale[i] = 1.0f;
    hud->hotkey_opacity[i] = 1.0f;
  }
}

void user_settings_default(user_settings* usr_settings) {
  usr_settings->ui_font_size = FONT_SIZE_SMALL;
  usr_settings->lb_font_size = FONT_SIZE_REGULAR;
  usr_settings->snake_names_font_size = FONT_SIZE_REGULAR;
  usr_settings->stats_font_size = FONT_SIZE_REGULAR;

  strcpy(usr_settings->version, SETTINGS_VERSION);

  usr_settings->bd_color[0] = 1;
  usr_settings->bd_color[1] = 0.25f;
  usr_settings->bd_color[2] = 0.25f;
  usr_settings->laser_color[0] = 0.5f;
  usr_settings->laser_color[1] = 1;
  usr_settings->laser_color[2] = 0.5f;
  usr_settings->laser_color[3] = 1;
  usr_settings->laser_thickness = 2;
  usr_settings->cursor_size = 48;
  usr_settings->minimap_size = 300;
  usr_settings->zoom_step = 0.1f;
  usr_settings->snake_scores = true;
  usr_settings->restart_rc = false;
  usr_settings->quit_mc = false;
  usr_settings->smooth_zoom = false;
  usr_settings->vsync = false;
  usr_settings->control_mode = 2;  // arrow
  usr_settings->zoom_mode = 1;
  usr_settings->frame_limit = true;
  usr_settings->render_scale = 0.50f;
  hud_layout_default(&usr_settings->hud);
  usr_settings->instant_restart = false;
  usr_settings->save_kill_photos = false;
  usr_settings->kill_photo_format = 0;  // PNG
  usr_settings->frames_in_flight = 3;
  usr_settings->extra_swapchain_images = 0;
  usr_settings->frame_limit_hz = 0;  // auto: panel max
  usr_settings->kill_photo_aspect = 0;  // 1:1
  usr_settings->bot_radius_mult = 20;
  usr_settings->bot_follow_circle_score = 2000;

  usr_settings->modes[0].food_flicker = false;
  usr_settings->modes[0].food_float = true;
  usr_settings->modes[0].uniform_food_color = false;
  usr_settings->modes[0].food_type = 0;
  usr_settings->modes[0].food_scale = 1.00f;
  usr_settings->modes[0].food_color[0] = 1;
  usr_settings->modes[0].food_color[1] = 1;
  usr_settings->modes[0].food_color[2] = 1;
  usr_settings->modes[0].boost_type = 0;
  usr_settings->modes[0].qsm = 1;
  usr_settings->modes[0].bg_scale = 599 / 4096.0f;
  usr_settings->modes[0].boost_strength = 1;
  usr_settings->modes[0].show_boost = true;
  usr_settings->modes[0].show_shadows = true;
  usr_settings->modes[0].show_background = true;
  usr_settings->modes[0].show_accessories = true;
  usr_settings->modes[0].death_effect = true;
  usr_settings->modes[0].player_names_outline = false;
  usr_settings->modes[0].render_mode = 0;
  usr_settings->modes[0].const_food_scale = false;

  usr_settings->modes[1].food_flicker = false;
  usr_settings->modes[1].food_float = false;
  usr_settings->modes[1].uniform_food_color = true;
  usr_settings->modes[1].food_type = 1;
  usr_settings->modes[1].food_scale = 1.00f;
  usr_settings->modes[1].food_color[0] = 0.7f;
  usr_settings->modes[1].food_color[1] = 0.7f;
  usr_settings->modes[1].food_color[2] = 0.7f;
  usr_settings->modes[1].boost_type = 1;
  usr_settings->modes[1].qsm = 1;
  usr_settings->modes[1].bg_scale = 599 / 4096.0f;
  usr_settings->modes[1].boost_strength = 1;
  usr_settings->modes[1].show_boost = false;
  usr_settings->modes[1].show_shadows = true;
  usr_settings->modes[1].show_background = false;
  usr_settings->modes[1].show_accessories = false;
  usr_settings->modes[1].death_effect = false;
  usr_settings->modes[1].player_names_outline = true;
  usr_settings->modes[1].render_mode = 1;
  usr_settings->modes[1].const_food_scale = false;

  usr_settings->show_antennas[0] = true;
  usr_settings->show_antennas[1] = false;
  usr_settings->show_special_eyes[0] = true;
  usr_settings->show_special_eyes[1] = false;
  usr_settings->ntl_tag_id = -1;
  usr_settings->ntl_tag_pass[0] = '\0';
  usr_settings->show_ntl_tags = false;
  usr_settings->ntl_tag_visibility = 0;
  usr_settings->ntl_team_enabled = false;
  usr_settings->ntl_team_id[0] = '\0';
  usr_settings->ntl_auth_key[0] = '\0';
  usr_settings->ntl_client_id[0] = '\0';
  usr_settings->team_list_pos[0] = 0.75f;
  usr_settings->team_list_pos[1] = 0.48f;
  usr_settings->team_list_scale = 1.0f;
  usr_settings->team_list_opacity = 1.0f;
  usr_settings->team_chat_pos[0] = 0.02f;
  usr_settings->team_chat_pos[1] = 0.50f;
  usr_settings->team_chat_scale = 1.0f;
  usr_settings->team_chat_opacity = 0.9f;

  usr_settings->hotkeys[HOTKEY_HUD] = (hotkey){GLFW_KEY_H, true, 0, "HUD"};
  usr_settings->hotkeys[HOTKEY_SHOW_NAMES] =
      (hotkey){GLFW_KEY_P, true, 0, "Show names"};
  usr_settings->hotkeys[HOTKEY_BIG_FOOD] =
      (hotkey){GLFW_KEY_F, false, 0, "Big food"};
  usr_settings->hotkeys[HOTKEY_ASSIST] =
      (hotkey){GLFW_KEY_K, false, 1, "Assist"};
  usr_settings->hotkeys[HOTKEY_BOT] =
      (hotkey){GLFW_KEY_T, false, 0, "Bot"};
  usr_settings->hotkeys[HOTKEY_MENU] =
      (hotkey){GLFW_KEY_Z, false, 0, "Hotkey menu"};
  usr_settings->hotkeys[HOTKEY_RESTART] =
      (hotkey){GLFW_KEY_R, false, 1, "Restart"};
  usr_settings->hotkeys[HOTKEY_QUIT] = (hotkey){GLFW_KEY_Q, false, 1, "Quit"};
}

static const char* get_settings_path(void) {
  static char path[512] = {0};
  if (path[0] == '\0') {
    char* pref = tget_pref_path("vlither", "nolimits");
    if (pref) {
      snprintf(path, sizeof(path), "%s%s", pref, USER_SETTINGS_FILE);
      free(pref);
    } else {
      snprintf(path, sizeof(path), "%s", USER_SETTINGS_FILE);
    }
  }
  return path;
}

static void backup_settings_file(const char* path) {
  char backup[520];
  snprintf(backup, sizeof(backup), "%s.bak", path);
  FILE* in = fopen(path, "rb");
  if (!in) return;
  FILE* out = fopen(backup, "wb");
  if (out) {
    char buffer[4096];
    size_t n;
    while ((n = fread(buffer, 1, sizeof(buffer), in)) > 0) {
      fwrite(buffer, 1, n, out);
    }
    fclose(out);
  }
  fclose(in);
}

void write_default_settings(user_settings* usr_settings) {
  user_settings_default(usr_settings);
  save_user_settings(usr_settings);
}

// Removes `remove` bytes at `split`, shifting the tail left.
// Removes `remove` bytes at `split`, shifting the tail left.
static void settings_shift_left(unsigned char* data, size_t size, size_t split,
                               size_t remove) {
  memmove(data + split, data + split + remove, size - split - remove);
  memset(data + size - remove, 0, remove);
}

void read_user_settings(user_settings* usr_settings) {
  const char* path = get_settings_path();
  FILE* f = fopen(path, "rb");

  if (f == NULL) {
    // File doesn't exist → create it
    write_default_settings(usr_settings);
    return;
  }

  fseek(f, 0, SEEK_END);
  long file_size = ftell(f);
  fseek(f, 0, SEEK_SET);

  user_settings_file_header header = {0};
  bool has_header =
      fread(&header, sizeof(header), 1, f) == 1 &&
      header.magic == USER_SETTINGS_MAGIC;
  if (!has_header) {
    fseek(f, 0, SEEK_SET);
  }

  size_t available =
      has_header ? header.size : (file_size > 0 ? (size_t)file_size : 0);
  bool migrated = false;
  size_t read = 0;

  // A legacy layout can be larger than the current struct (fields removed
  // from the middle). Read the whole blob, migrate it, then keep the prefix.
  if (has_header && available > sizeof(*usr_settings) && available <= 4096) {
    unsigned char old[4096];
    size_t got = fread(old, 1, available, f);
    fclose(f);
    bool v14 = got >= 4 && strncmp((const char*)old, "1.4", 3) == 0;
    bool v15 = got >= 4 && strncmp((const char*)old, "1.5", 3) == 0;
    bool v16 = got >= 4 && strncmp((const char*)old, "1.6", 3) == 0;
    if (got != available || (!v14 && !v15 && !v16)) {
      backup_settings_file(path);
      write_default_settings(usr_settings);
      return;
    }
    // 1.4 -> 1.5: present_mode int between vsync and control_mode.
    if (v14)
      settings_shift_left(old, available,
                          offsetof(user_settings, control_mode), sizeof(int));
    // 1.5 -> 1.6: gsr_enabled (bool + padding) before frame_limit_hz.
    if (v14 || v15)
      settings_shift_left(old, available,
                          offsetof(user_settings, frame_limit_hz), sizeof(int));
    // 1.6 -> 1.7: drop the appended tracker/party fields (tail truncation).
    memset(usr_settings, 0, sizeof(*usr_settings));
    memcpy(usr_settings, old, sizeof(*usr_settings));
    strncpy(usr_settings->version, SETTINGS_VERSION,
            sizeof(usr_settings->version));
    read = sizeof(*usr_settings);
    migrated = true;
  } else {
    size_t to_read =
        available < sizeof(*usr_settings) ? available : sizeof(*usr_settings);
    memset(usr_settings, 0, sizeof(*usr_settings));
    read = fread(usr_settings, 1, to_read, f);
    fclose(f);
    // Exact current size but an older layout tag: shift in place if that
    // version still had the removed fields, then bump the version.
    if (read >= sizeof(usr_settings->version)) {
      bool v14 = strncmp(usr_settings->version, "1.4", 3) == 0;
      bool v15 = strncmp(usr_settings->version, "1.5", 3) == 0;
      bool v16 = strncmp(usr_settings->version, "1.6", 3) == 0;
      if (v14 || v15 || v16) {
        if (v14)
          settings_shift_left((unsigned char*)usr_settings,
                              sizeof(*usr_settings),
                              offsetof(user_settings, control_mode),
                              sizeof(int));
        if (v14 || v15)
          settings_shift_left((unsigned char*)usr_settings,
                              sizeof(*usr_settings),
                              offsetof(user_settings, frame_limit_hz),
                              sizeof(int));
        strncpy(usr_settings->version, SETTINGS_VERSION,
                sizeof(usr_settings->version));
        migrated = true;
      }
    }
  }

  bool version_ok =
      read >= sizeof(usr_settings->version) &&
      strncmp(usr_settings->version, SETTINGS_VERSION,
              strlen(SETTINGS_VERSION)) == 0;
  if (!version_ok || (available > 0 && available < sizeof(*usr_settings) &&
                      !has_header)) {
    backup_settings_file(path);
    write_default_settings(usr_settings);
    return;
  }

  if (read < sizeof(*usr_settings) && !(has_header && version_ok)) {
    // A partial layout cannot be mapped safely unless it is a known older
    // layout with the VLS1 header: appended fields are already zeroed by the
    // memset above, so old settings are preserved in that case.
    backup_settings_file(path);
    write_default_settings(usr_settings);
    return;
  }
  if (usr_settings->render_scale < 0.35f || usr_settings->render_scale > 1.00f) {
    usr_settings->render_scale = 0.50f;
  }
  for (int i = 0; i < 2; i++) {
    if (usr_settings->modes[i].food_scale < 1.00f ||
        usr_settings->modes[i].food_scale > 3.00f) {
      usr_settings->modes[i].food_scale = 1.00f;
    }
  }
  if (usr_settings->control_mode < 0 || usr_settings->control_mode > 2) {
    usr_settings->control_mode = 0;  // classic
  }
  if (usr_settings->zoom_mode < 0 || usr_settings->zoom_mode > 2) {
    usr_settings->zoom_mode = 1;
  }
  if (usr_settings->bot_radius_mult < 10) {
    usr_settings->bot_radius_mult = 10;
  } else if (usr_settings->bot_radius_mult > 40) {
    usr_settings->bot_radius_mult = 40;
  }
  if (usr_settings->bot_follow_circle_score < 1000) {
    usr_settings->bot_follow_circle_score = 1000;
  } else if (usr_settings->bot_follow_circle_score > 6000) {
    usr_settings->bot_follow_circle_score = 6000;
  }
  for (int i = 0; i < 2; i++) {
    if (usr_settings->hud.joystick_pos[i] < 0 || usr_settings->hud.joystick_pos[i] > 1)
      usr_settings->hud.joystick_pos[i] = i ? 0.72f : 0.18f;
    if (usr_settings->hud.boost_pos[i] < 0 || usr_settings->hud.boost_pos[i] > 1)
      usr_settings->hud.boost_pos[i] = i ? 0.74f : 0.87f;
    if (usr_settings->hud.zoom_pos[i] < 0 || usr_settings->hud.zoom_pos[i] > 1)
      usr_settings->hud.zoom_pos[i] = i ? 0.45f : 0.03f;
    if (usr_settings->hud.zoom_minus_pos[i] < 0 ||
        usr_settings->hud.zoom_minus_pos[i] > 1)
      usr_settings->hud.zoom_minus_pos[i] = i ? 0.58f : 0.03f;
    for (int h = 0; h < NUM_HOTKEYS; h++) {
      if (usr_settings->hud.hotkey_pos[h][i] < 0 ||
          usr_settings->hud.hotkey_pos[h][i] > 1) {
        usr_settings->hud.hotkey_pos[h][i] = i ? (0.55f + h * 0.03f) : 0.5f;
      }
    }
  }
  // Appended scale fields read as 0 from older files: restore defaults.
  if (usr_settings->hud.joystick_scale < 0.4f ||
      usr_settings->hud.joystick_scale > 2.5f)
    usr_settings->hud.joystick_scale = 1.0f;
  if (usr_settings->hud.boost_scale < 0.4f ||
      usr_settings->hud.boost_scale > 2.5f)
    usr_settings->hud.boost_scale = 1.0f;
  if (usr_settings->hud.zoom_scale < 0.4f ||
      usr_settings->hud.zoom_scale > 2.5f)
    usr_settings->hud.zoom_scale = 1.0f;
  for (int h = 0; h < NUM_HOTKEYS; h++) {
    if (usr_settings->hud.hotkey_scale[h] < 0.4f ||
        usr_settings->hud.hotkey_scale[h] > 2.5f)
      usr_settings->hud.hotkey_scale[h] = 1.0f;
  }
  // Older files have all appended block fields at zero: restore defaults.
  if (usr_settings->hud.minimap_pos[0] == 0 &&
      usr_settings->hud.minimap_pos[1] == 0 &&
      usr_settings->hud.lb_pos[0] == 0 && usr_settings->hud.lb_pos[1] == 0 &&
      usr_settings->hud.stats_pos[0] == 0 &&
      usr_settings->hud.stats_pos[1] == 0 && usr_settings->hud.krs_pos[0] == 0 &&
      usr_settings->hud.krs_pos[1] == 0) {
    usr_settings->hud.minimap_pos[0] = 0.01f;
    usr_settings->hud.minimap_pos[1] = 0.01f;
    usr_settings->hud.lb_pos[0] = 0.75f;
    usr_settings->hud.lb_pos[1] = 0.02f;
    usr_settings->hud.stats_pos[0] = 0.5f;
    usr_settings->hud.stats_pos[1] = 0.97f;
    usr_settings->hud.krs_pos[0] = 0.5f;
    usr_settings->hud.krs_pos[1] = 0.015f;
  }
  for (int i = 0; i < 2; i++) {
    if (usr_settings->hud.minimap_pos[i] < 0 ||
        usr_settings->hud.minimap_pos[i] > 1)
      usr_settings->hud.minimap_pos[i] = i ? 0.01f : 0.01f;
    if (usr_settings->hud.lb_pos[i] < 0 || usr_settings->hud.lb_pos[i] > 1)
      usr_settings->hud.lb_pos[i] = i ? 0.02f : 0.75f;
    if (usr_settings->hud.stats_pos[i] < 0 ||
        usr_settings->hud.stats_pos[i] > 1)
      usr_settings->hud.stats_pos[i] = i ? 0.97f : 0.5f;
    if (usr_settings->hud.krs_pos[i] < 0 || usr_settings->hud.krs_pos[i] > 1)
      usr_settings->hud.krs_pos[i] = i ? 0.015f : 0.5f;
  }
  if (usr_settings->hud.joystick_opacity < 0.01f ||
      usr_settings->hud.joystick_opacity > 1)
    usr_settings->hud.joystick_opacity = 1.0f;
  if (usr_settings->hud.boost_opacity < 0.01f ||
      usr_settings->hud.boost_opacity > 1)
    usr_settings->hud.boost_opacity = 1.0f;
  if (usr_settings->hud.zoom_opacity < 0.01f ||
      usr_settings->hud.zoom_opacity > 1)
    usr_settings->hud.zoom_opacity = 1.0f;
  if (usr_settings->hud.minimap_opacity < 0.01f ||
      usr_settings->hud.minimap_opacity > 1)
    usr_settings->hud.minimap_opacity = 1.0f;
  if (usr_settings->hud.lb_opacity < 0.01f || usr_settings->hud.lb_opacity > 1)
    usr_settings->hud.lb_opacity = 1.0f;
  if (usr_settings->hud.stats_opacity < 0.01f ||
      usr_settings->hud.stats_opacity > 1)
    usr_settings->hud.stats_opacity = 1.0f;
  if (usr_settings->hud.krs_opacity < 0.01f ||
      usr_settings->hud.krs_opacity > 1)
    usr_settings->hud.krs_opacity = 1.0f;
  for (int h = 0; h < NUM_HOTKEYS; h++) {
    if (usr_settings->hud.hotkey_opacity[h] < 0.01f ||
        usr_settings->hud.hotkey_opacity[h] > 1)
      usr_settings->hud.hotkey_opacity[h] = 1.0f;
  }
  if (usr_settings->hud.minimap_scale < 0.4f ||
      usr_settings->hud.minimap_scale > 2.5f)
    usr_settings->hud.minimap_scale = 1.0f;
  if (usr_settings->hud.lb_scale < 0.4f || usr_settings->hud.lb_scale > 2.5f)
    usr_settings->hud.lb_scale = 1.0f;
  if (usr_settings->hud.stats_scale < 0.4f ||
      usr_settings->hud.stats_scale > 2.5f)
    usr_settings->hud.stats_scale = 1.0f;
  if (usr_settings->hud.krs_scale < 0.4f || usr_settings->hud.krs_scale > 2.5f)
    usr_settings->hud.krs_scale = 1.0f;
  if (usr_settings->team_list_pos[0] == 0 &&
      usr_settings->team_list_pos[1] == 0) {
    usr_settings->team_list_pos[0] = 0.75f;
    usr_settings->team_list_pos[1] = 0.48f;
  }
  for (int i = 0; i < 2; i++) {
    if (usr_settings->team_list_pos[i] < 0 ||
        usr_settings->team_list_pos[i] > 1)
      usr_settings->team_list_pos[i] = i ? 0.48f : 0.75f;
  }
  if (usr_settings->team_list_scale < 0.4f ||
      usr_settings->team_list_scale > 2.5f)
    usr_settings->team_list_scale = 1.0f;
  if (usr_settings->team_list_opacity < 0.01f ||
      usr_settings->team_list_opacity > 1)
    usr_settings->team_list_opacity = 1.0f;
  if (usr_settings->team_chat_pos[0] == 0 &&
      usr_settings->team_chat_pos[1] == 0) {
    usr_settings->team_chat_pos[0] = 0.02f;
    usr_settings->team_chat_pos[1] = 0.50f;
  }
  for (int i = 0; i < 2; i++) {
    if (usr_settings->team_chat_pos[i] < 0 ||
        usr_settings->team_chat_pos[i] > 1)
      usr_settings->team_chat_pos[i] = i ? 0.50f : 0.02f;
  }
  if (usr_settings->team_chat_scale < 0.4f ||
      usr_settings->team_chat_scale > 2.5f)
    usr_settings->team_chat_scale = 1.0f;
  if (usr_settings->team_chat_opacity < 0.01f ||
      usr_settings->team_chat_opacity > 1)
    usr_settings->team_chat_opacity = 0.9f;
  if (usr_settings->kill_photo_format < 0 ||
      usr_settings->kill_photo_format > 1)
    usr_settings->kill_photo_format = 0;
  // Older files left frames_in_flight at zero: use the master default (3).
  // Valid values are 2..3.
  if (usr_settings->frames_in_flight < 2 ||
      usr_settings->frames_in_flight > 3) {
    usr_settings->frames_in_flight = 3;
  }
  // Legacy field, no longer user-adjustable.
  usr_settings->extra_swapchain_images = 0;


  // These were replaced by the HUD editor / fixed layout: ignore whatever
  // the file contains so they cannot be changed anymore.
  usr_settings->ui_font_size = FONT_SIZE_SMALL;
  usr_settings->stats_font_size = FONT_SIZE_REGULAR;
  usr_settings->lb_font_size = FONT_SIZE_REGULAR;
  usr_settings->minimap_size = 300;
  // Mouse-only shortcuts, removed from the UI.
  usr_settings->restart_rc = false;
  usr_settings->quit_mc = false;

  // Old builds stored hotkeys as ASCII key codes; this port uses USB HID
  // scancodes. Letters and digits are the only values the UI ever produced.
  for (int i = 0; i < NUM_HOTKEYS; i++) {
    int key = usr_settings->hotkeys[i].key;
    if (key >= '0' && key <= '9') {
      usr_settings->hotkeys[i].key = tscancode_from_char((char)key);
    } else if (key >= 'A' && key <= 'Z') {
      usr_settings->hotkeys[i].key = tscancode_from_char((char)(key - 'A' + 'a'));
    }
  }

  if (migrated) {
    backup_settings_file(path);
    save_user_settings(usr_settings);
  }
}

void save_user_settings(user_settings* usr_settings) {
  FILE* f = fopen(get_settings_path(), "wb");
  if (f == NULL) {
    exit(-1);
  }

  user_settings_file_header header = {USER_SETTINGS_MAGIC,
                                     (uint32_t)sizeof(user_settings)};
  fwrite(&header, sizeof(header), 1, f);
  fwrite(usr_settings, sizeof(user_settings), 1, f);
  fclose(f);
}
