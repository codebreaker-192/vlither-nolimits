#include "settings.h"
#include "viewport.h"


#include "../game/kill_screenshots.h"
#include "../network/ntl_team.h"
#include "../network/server.h"
#include "../user.h"

#ifdef __ANDROID__
#define SETTINGS_CHILD_FLAGS ImGuiWindowFlags_NoScrollbar
#else
#define SETTINGS_CHILD_FLAGS ImGuiWindowFlags_None
#endif

#ifndef __ANDROID__
// Hotkeys are stored as HID scancodes (what the input layer reports), so the
// UI must display and assign scancodes, not raw ASCII characters.
static char hotkey_display_char(int scancode) {
  return tscancode_to_char(scancode);
}
static int hotkey_from_char(char c) {
  return tscancode_from_char(c);
}
// Combo with a larger font inside the popup (the built-in one renders the
// list with the parent font).
static bool settings_combo(tenv* env, const char* id, int* value,
                           const char* const* items, int count, ...) {
  tuser_data* usr = env->usr;
  char preview[96] = "";
  if (*value >= 0 && *value < count) {
    snprintf(preview, sizeof(preview), "%s", items[*value]);
  }
  igSetNextItemWidth(-1);
  bool changed = false;
  if (igBeginCombo(id, preview, ImGuiComboFlags_HeightLarge)) {
    igPushFont(usr->imgui_data.regular_font[FONT_SIZE_LARGE],
               usr->imgui_data.regular_font[FONT_SIZE_LARGE]->LegacySize);
    for (int i = 0; i < count; i++) {
      if (igSelectable_Bool(items[i], i == *value, ImGuiSelectableFlags_None,
                            (ImVec2){})) {
        *value = i;
        changed = true;
      }
    }
    igPopFont();
    igEndCombo();
  }
  return changed;
}
#define igCombo_Str_arr(...) settings_combo(env, __VA_ARGS__)
#endif

// Single-choice control as a slider: drag to cycle through the options and
// the current one is shown by name.
static bool settings_slider_choice(const char* id, int* value,
                                   const char* const* items, int count) {
  int v = *value;
  if (v < 0 || v >= count) v = 0;
  bool changed = false;
  ImVec2 avail;
  igGetContentRegionAvail(&avail);
  float gap = igGetStyle()->ItemSpacing.x;
  float btn_w = (avail.x - gap * (float)(count - 1)) / (float)count;
  if (btn_w < 1.0f) btn_w = 1.0f;
  igPushID_Str(id);
  for (int i = 0; i < count; i++) {
    if (i > 0) igSameLine(0, gap);
    bool active = (i == v);
    if (active) {
      igPushStyleColor_Vec4(ImGuiCol_Button,
                            (ImVec4){0.297f, 0.265f, 0.484f, 1.0f});
      igPushStyleColor_Vec4(ImGuiCol_ButtonHovered,
                            (ImVec4){0.36f, 0.32f, 0.58f, 1.0f});
      igPushStyleColor_Vec4(ImGuiCol_ButtonActive,
                            (ImVec4){0.24f, 0.21f, 0.40f, 1.0f});
    }
    if (igButton(items[i], (ImVec2){btn_w, 0}) && i != v) {
      v = i;
      *value = i;
      changed = true;
    }
    if (active) igPopStyleColor(3);
  }
  igPopID();
  return changed;
}
#define igChoice(...) settings_slider_choice(__VA_ARGS__)

void ui_settings_init(tenv* env) {}

static void settings_draw_general(tenv* env, float child_window_height) {
  tuser_data* usr = env->usr;
  user_settings* usrs = &usr->usrs;
  ImGuiStyle* style = igGetStyle();

    igBeginChild_Str("general_settings_child_holder",
                     (ImVec2){-1, child_window_height}, ImGuiChildFlags_None,
                     SETTINGS_CHILD_FLAGS);
    igSeparatorText("General");
    if (igBeginTable("field:value",
#ifdef __ANDROID__
                     5,
#else
                     2,
#endif
                     ImGuiTableFlags_None, (ImVec2){}, 0)) {
#ifdef __ANDROID__
      ImVec2 avail;
      igGetContentRegionAvail(&avail);
      igTableSetupColumn("##labels_l", ImGuiTableColumnFlags_WidthFixed,
                         avail.x * 0.22f, 0);
      igTableSetupColumn("##values_l", ImGuiTableColumnFlags_None, 0, 0);
      igTableSetupColumn("##gap", ImGuiTableColumnFlags_WidthFixed,
                         avail.x * 0.10f, 0);
      igTableSetupColumn("##labels_r", ImGuiTableColumnFlags_WidthFixed,
                         avail.x * 0.22f, 0);
      igTableSetupColumn("##values_r", ImGuiTableColumnFlags_None, 0, 0);
#endif
      igTableNextRow(ImGuiTableRowFlags_None, 0);
      igTableSetColumnIndex(0);
      igIndent(style->WindowPadding.x);
      igAlignTextToFramePadding();
#ifdef __ANDROID__
      igText("Arrow size");
#else
      igText("Cursor size");
#endif
      igAlignTextToFramePadding();
      igText("Names font size");
      igAlignTextToFramePadding();
      igText("Show snake scores");
      igAlignTextToFramePadding();
      igText("Smooth zoom");
#ifdef __ANDROID__
      igTableSetColumnIndex(3);
#endif
      igAlignTextToFramePadding();
      igText("Zoom step");
      igAlignTextToFramePadding();
      igText("Border color");
      igAlignTextToFramePadding();
      igText("Instant restart");
      igAlignTextToFramePadding();
      igAlignTextToFramePadding();
      igText("Laser color");
      igAlignTextToFramePadding();
      igText("Laser thickness");
      igAlignTextToFramePadding();
      igText("Bot circle after score");
      igAlignTextToFramePadding();
      igText("Bot radius multiplier");

      igTableSetColumnIndex(1);
      igSetNextItemWidth(-1);
      igSliderInt("##cursor size", &usrs->cursor_size, 16, 64, "%d px",
                  ImGuiSliderFlags_AlwaysClamp);
      igSetNextItemWidth(-1);
      igChoice("##snake name font size",
                      (int*)&usrs->snake_names_font_size,
                      (const char*[]){"Small", "Regular", "Large"}, 3);
      igCheckbox("##snake scores", &usrs->snake_scores);
      igCheckbox("##smooth zoom", &usrs->smooth_zoom);
#ifdef __ANDROID__
      igTableSetColumnIndex(4);
#endif
      igSetNextItemWidth(-1);
      igSliderFloat("##zoom step", &usrs->zoom_step, 0.05f, 0.5f, "%.2f",
                    ImGuiSliderFlags_AlwaysClamp);
      igSetNextItemWidth(-1);
      igColorEdit3("##border color", usrs->bd_color, ImGuiColorEditFlags_None);
      igCheckbox("##instant restart", &usrs->instant_restart);
      igSetNextItemWidth(-1);
      igColorEdit4("##laser color", usrs->laser_color,
                   ImGuiColorEditFlags_AlphaBar);
      igSetNextItemWidth(-1);
      igSliderInt("##laser thickness", &usrs->laser_thickness, 1, 4, "%d px",
                  ImGuiSliderFlags_AlwaysClamp);
                  igSetNextItemWidth(-1);
      igSliderInt("##circle after", &usrs->bot_follow_circle_score, 1000, 6000, "%d",
                  ImGuiSliderFlags_AlwaysClamp);
                  igSetNextItemWidth(-1);
      igSliderInt("##rad mult", &usrs->bot_radius_mult, 10, 40, "%dx",
                  ImGuiSliderFlags_AlwaysClamp);
      igIndent(-style->WindowPadding.x);
      igEndTable();
    }
    igEndChild();
}

static void settings_draw_mode(tenv* env, int mode_index,
                               float child_window_height) {
  tuser_data* usr = env->usr;
  user_settings* usrs = &usr->usrs;
  ImGuiStyle* style = igGetStyle();
  int i = mode_index;
  igPushID_Int(i + 1);
      gameplay_mode* mode = usrs->modes + i;
      igBeginChild_ID(igGetID_Int(i + 1), (ImVec2){-1, child_window_height},
                      ImGuiChildFlags_None, SETTINGS_CHILD_FLAGS);
      igSeparatorText(i == 0 ? "Normal mode" : "Assist mode");

      if (igBeginTable("field:value",
#ifdef __ANDROID__
                       5,
#else
                       2,
#endif
                       ImGuiTableFlags_None, (ImVec2){}, 0)) {
#ifdef __ANDROID__
        ImVec2 avail;
        igGetContentRegionAvail(&avail);
        igTableSetupColumn("##labels_l", ImGuiTableColumnFlags_WidthFixed,
                           avail.x * 0.22f, 0);
        igTableSetupColumn("##values_l", ImGuiTableColumnFlags_None, 0, 0);
        igTableSetupColumn("##gap", ImGuiTableColumnFlags_WidthFixed,
                           avail.x * 0.10f, 0);
        igTableSetupColumn("##labels_r", ImGuiTableColumnFlags_WidthFixed,
                           avail.x * 0.22f, 0);
        igTableSetupColumn("##values_r", ImGuiTableColumnFlags_None, 0, 0);
#endif
        igTableNextRow(ImGuiTableRowFlags_None, 0);
        igTableSetColumnIndex(0);
        igIndent(style->WindowPadding.x);
        igAlignTextToFramePadding();
        igText("Show background");
        igAlignTextToFramePadding();
        igText("Show accessories");
        igAlignTextToFramePadding();
        igText("Show antennas");
        igAlignTextToFramePadding();
        igText("Show shadows");
        igAlignTextToFramePadding();
        igText("Death effect");
        igAlignTextToFramePadding();
        igText("Outline player names");
        igAlignTextToFramePadding();
        igText("Segment separation");
        igAlignTextToFramePadding();
        igText("Background scale");
        igAlignTextToFramePadding();
        igText("Render mode");
#ifdef __ANDROID__
        igTableSetColumnIndex(3);
#endif
        igAlignTextToFramePadding();
        igText("Boost effect");
        igAlignTextToFramePadding();
        igText("Boost effect strength");
        igAlignTextToFramePadding();
        igText("Food shader");
        igAlignTextToFramePadding();
        igText("Food scale");
        igAlignTextToFramePadding();
        igText("Special eyes");
        igAlignTextToFramePadding();
        igText("Food float");
        igAlignTextToFramePadding();
        igText("Food flicker");
        igAlignTextToFramePadding();
        igText("Constant food scale");
        igAlignTextToFramePadding();
        igText("Uniform food color");

        igTableSetColumnIndex(1);
        igCheckbox("##bg", &mode->show_background);
        igCheckbox("##acc", &mode->show_accessories);
        igCheckbox("##antennas", &usrs->show_antennas[i]);
        igCheckbox("##shad", &mode->show_shadows);
        igCheckbox("##death effect", &mode->death_effect);
        igCheckbox("##player names outline", &mode->player_names_outline);
        igSetNextItemWidth(-1);
        igSliderFloat("##bps", &mode->qsm, 1, 4, "%.2f",
                      ImGuiSliderFlags_AlwaysClamp);
        igSetNextItemWidth(-1);
        igSliderFloat("##bgs", &mode->bg_scale, 0.05, 4, "%.2fx",
                      ImGuiSliderFlags_AlwaysClamp);
        igSetNextItemWidth(-1);
        igChoice("##render mode", &mode->render_mode,
                        (const char*[]){"Texture", "Solid", "Flat"}, 3);
#ifdef __ANDROID__
        igTableSetColumnIndex(4);
#endif

        igCheckbox("##boost", &mode->show_boost);
        igSameLine(0, -1);
        igBeginDisabled(!mode->show_boost);
        igSetNextItemWidth(-1);
        igChoice("##boost type", &mode->boost_type,
                 (const char*[]){"Normal", "Simple"}, 2);
        igSetNextItemWidth(-1);
        igSliderFloat("##boost strength", &mode->boost_strength, 0.25f, 3,
                      "%.2fx", ImGuiSliderFlags_AlwaysClamp);
        igEndDisabled();
        igSetNextItemWidth(-1);
        igChoice("##food type", &mode->food_type,
                        (const char*[]){"Solid", "Rings"}, 2);
        igSetNextItemWidth(-1);
        igSliderFloat("##food scale", &mode->food_scale, 1.00f, 3.00f, "%.2fx",
                      ImGuiSliderFlags_AlwaysClamp);
        igCheckbox("##special eyes", &usrs->show_special_eyes[i]);
        igCheckbox("##food float", &mode->food_float);
        igCheckbox("##food flicker", &mode->food_flicker);
        igCheckbox("##food const scale", &mode->const_food_scale);
        igCheckbox("##uniform food color", &mode->uniform_food_color);
        igSameLine(0, -1);
        igBeginDisabled(!mode->uniform_food_color);
        igSetNextItemWidth(-1);
        igColorEdit3("##fdcolor", mode->food_color, ImGuiColorEditFlags_None);
        igEndDisabled();
        igIndent(-style->WindowPadding.x);

        igEndTable();
      }
      igEndChild();
  igPopID();
}

#ifndef __ANDROID__
static void settings_draw_hotkeys(tenv* env, float child_window_height) {
  tuser_data* usr = env->usr;
  user_settings* usrs = &usr->usrs;
  ImGuiStyle* style = igGetStyle();
  float frame_height = igGetFrameHeight();

    igBeginChild_Str("hotkey_child_window", (ImVec2){-1, child_window_height},
                     ImGuiChildFlags_None, SETTINGS_CHILD_FLAGS);
    igSeparatorText("Hotkeys");
    if (igBeginTable("field:value", 2, ImGuiTableFlags_None, (ImVec2){}, 0)) {
      igTableNextRow(ImGuiTableRowFlags_None, 0);
      igTableSetColumnIndex(0);
      igIndent(style->WindowPadding.x);
      for (int i = 0; i < NUM_HOTKEYS; i++) {
        hotkey* hk = usrs->hotkeys + i;
        igAlignTextToFramePadding();
        igText(hk->description);
      }
      igTableSetColumnIndex(1);

      for (int i = 0; i < NUM_HOTKEYS; i++) {
        hotkey* hk = usrs->hotkeys + i;
        igPushID_Int(i);
        igSetNextItemWidth(frame_height * 2);
        char preview_char[2] = {hotkey_display_char(hk->key), 0};
        if (igBeginCombo("##hotkey code", preview_char, ImGuiComboFlags_None)) {
          igPushFont(usr->imgui_data.regular_font[FONT_SIZE_LARGE],
                     usr->imgui_data.regular_font[FONT_SIZE_LARGE]->LegacySize);
          for (int c = 48; c < 58; c++) {
            int scancode = hotkey_from_char((char)c);
            char selectable_char[2] = {(char)c, 0};
            bool is_in_use = false;
            for (int d = 0; d < NUM_HOTKEYS; d++) {
              if (scancode == usrs->hotkeys[d].key &&
                  hk->key != usrs->hotkeys[d].key) {
                is_in_use = true;
              }
            }
            if (igSelectable_Bool(selectable_char, scancode == hk->key,
                                  is_in_use ? ImGuiSelectableFlags_Disabled
                                            : ImGuiSelectableFlags_None,
                                  (ImVec2){})) {
              hk->key = scancode;
            }
          }
          for (int c = 65; c < 91; c++) {
            int scancode = hotkey_from_char((char)c);
            char selectable_char[2] = {(char)c, 0};
            bool is_in_use = false;
            for (int d = 0; d < NUM_HOTKEYS; d++) {
              if (scancode == usrs->hotkeys[d].key &&
                  hk->key != usrs->hotkeys[d].key) {
                is_in_use = true;
              }
            }
            is_in_use = is_in_use || scancode == TSCANCODE_M ||
                         scancode == TSCANCODE_N;
            if (igSelectable_Bool(selectable_char, scancode == hk->key,
                                  is_in_use ? ImGuiSelectableFlags_Disabled
                                            : ImGuiSelectableFlags_None,
                                  (ImVec2){})) {
              hk->key = scancode;
            }
          }
          igPopFont();
          igEndCombo();
        }
        igSameLine(0, -1);
        ImVec2 rest;
        igGetContentRegionAvail(&rest);
        igSetNextItemWidth(rest.x - style->ItemInnerSpacing.x);
        if (i == HOTKEY_RESTART || i == HOTKEY_QUIT) {
          igBeginDisabled(true);
          igCombo_Str_arr("##hotkey mode", &(int){0}, (const char*[]){"Toggle"},
                          1, -1);
          igEndDisabled();
        } else {
          igCombo_Str_arr("##hotkey mode", &hk->mode,
                          (const char*[]){"Toggle", "Press and hold"}, 2, -1);
        }
        igPopID();
      }
      igIndent(-style->WindowPadding.x);

      igEndTable();
    }
    igEndChild();
}
#endif

void ui_settings(tenv* env) {
  tuser_data* usr = env->usr;
  tcontext* ctx = env->ctx;
  user_settings* usrs = &usr->usrs;
  ImGuiStyle* style = igGetStyle();
  game_data* gdata = &usr->gdata;

  igPushFont(usr->imgui_data.regular_font[usrs->ui_font_size],
             usr->imgui_data.regular_font[usrs->ui_font_size]->LegacySize);

  float frame_height = igGetFrameHeight();

#ifdef __ANDROID__
  static int selected_tab = 0;
  float margin_x = ctx->size[0] * 0.03f;
  float margin_y = ctx->size[1] * 0.025f;
  float bar_height = frame_height * 1.5f;
  float content_width = ctx->size[0] * 0.94f;
  float content_height =
      ctx->size[1] - margin_y * 2 - bar_height - style->ItemSpacing.y;

  igSetCursorPosX(margin_x);
  igSetCursorPosY(margin_y);
  igBeginChild_Str("##settings_content",
                   (ImVec2){content_width, content_height},
                   ImGuiChildFlags_None, SETTINGS_CHILD_FLAGS);

  // Bigger, easier to touch widgets on mobile.
  igPushStyleVar_Vec2(
      ImGuiStyleVar_FramePadding,
      (ImVec2){style->FramePadding.x * 1.6f, style->FramePadding.y * 3.2f});
  igPushStyleVar_Vec2(
      ImGuiStyleVar_ItemSpacing,
      (ImVec2){style->ItemSpacing.x * 1.5f, style->ItemSpacing.y * 2.0f});

  // Reset/OK stacked in a left column so the tab content gets the full
  // height and width.
  float button_w = content_width * 0.09f;
  igSetCursorPosX(0);
  igSetCursorPosY(0);
  if (igButton("Reset", (ImVec2){button_w, 0})) {
    // Only settings: the HUD layout has its own Reset in the editor.
    hud_layout saved_hud = usrs->hud;
    user_settings_default(usrs);
    usrs->hud = saved_hud;
    env->config.frame_limit = usrs->frame_limit;
    if (usrs->frames_in_flight != env->config.fif) usr->pending_fif = true;
  }
  igSetCursorPosX(0);
  igSetCursorPosY(igGetFrameHeight() + style->ItemSpacing.y);
  if (igButton("OK", (ImVec2){button_w, 0})) {
    save_user_settings(usrs);
    gdata->curr_screen = TITLE_SCREEN;
  }

  float tab_height = content_height;
  igSetCursorPosX(button_w + style->ItemSpacing.x);
  igSetCursorPosY(0);
  igBeginChild_Str("##settings_tab_content",
                   (ImVec2){content_width - button_w - style->ItemSpacing.x,
                            content_height},
                   ImGuiChildFlags_None, SETTINGS_CHILD_FLAGS);
  switch (selected_tab) {
    case 1: settings_draw_general(env, tab_height); break;
    case 2: settings_draw_mode(env, 0, tab_height); break;
    case 3: settings_draw_mode(env, 1, tab_height); break;
    case 4: {
      bool team_conn = ntl_team_connected();
      bool team_busy = ntl_team_connecting();
      const char* team_status = ntl_team_status_text();
      ImVec4 status_col = team_conn
                              ? (ImVec4){0.35f, 0.90f, 0.45f, 1.0f}
                              : (team_busy ? (ImVec4){0.95f, 0.80f, 0.30f, 1.0f}
                                           : (ImVec4){0.72f, 0.72f, 0.78f, 1.0f});

      igSeparatorText("NTL Team");
      if (igBeginTable("ntl_field_value", 2, ImGuiTableFlags_None,
                       (ImVec2){}, 0)) {
        ImVec2 avail;
        igGetContentRegionAvail(&avail);
        float gap = style->ItemSpacing.x;
        float label_w = avail.x * 0.22f;
        float val_w = avail.x - label_w - gap * 2.0f;
        if (val_w < 120.0f) val_w = 120.0f;
        float half_w = (val_w - gap) * 0.5f;
        igTableSetupColumn("##ntl_label", ImGuiTableColumnFlags_WidthFixed,
                           label_w, 0);
        igTableSetupColumn("##ntl_value", ImGuiTableColumnFlags_None, 0, 0);

        igTableNextRow(ImGuiTableRowFlags_None, 0);
        igTableSetColumnIndex(0);
        igIndent(style->WindowPadding.x);
        igAlignTextToFramePadding();
        igText("Status");
        igTableSetColumnIndex(1);
        igAlignTextToFramePadding();
        igTextColored(status_col, "%s", team_status);

        igTableNextRow(ImGuiTableRowFlags_None, 0);
        igTableSetColumnIndex(0);
        igAlignTextToFramePadding();
        igText("Team ID");
        igTableSetColumnIndex(1);
        const char* tid_label =
            usrs->ntl_team_id[0] ? usrs->ntl_team_id : "Enter Team ID";
        igPushStyleColor_Vec4(ImGuiCol_Button,
                              (ImVec4){0.297f, 0.265f, 0.484f, 1.0f});
        igPushStyleColor_Vec4(ImGuiCol_ButtonHovered,
                              (ImVec4){0.36f, 0.32f, 0.58f, 1.0f});
        igPushStyleColor_Vec4(ImGuiCol_ButtonActive,
                              (ImVec4){0.24f, 0.21f, 0.40f, 1.0f});
        if (igButton(tid_label, (ImVec2){val_w, 0}))
          app_open_text_dialog(3, "Team ID", usrs->ntl_team_id);
        igPopStyleColor(3);

        igTableNextRow(ImGuiTableRowFlags_None, 0);
        igTableSetColumnIndex(0);
        igAlignTextToFramePadding();
        igText("Auth Key");
        igTableSetColumnIndex(1);
        const char* auth_label =
            usrs->ntl_auth_key[0] ? "********" : "Enter Auth Key";
        igPushStyleColor_Vec4(ImGuiCol_Button,
                              (ImVec4){0.297f, 0.265f, 0.484f, 1.0f});
        igPushStyleColor_Vec4(ImGuiCol_ButtonHovered,
                              (ImVec4){0.36f, 0.32f, 0.58f, 1.0f});
        igPushStyleColor_Vec4(ImGuiCol_ButtonActive,
                              (ImVec4){0.24f, 0.21f, 0.40f, 1.0f});
        if (igButton(auth_label, (ImVec2){val_w, 0}))
          app_open_text_dialog(4, "Auth Key", usrs->ntl_auth_key);
        igPopStyleColor(3);

        igTableNextRow(ImGuiTableRowFlags_None, 0);
        igTableSetColumnIndex(0);
        igTableSetColumnIndex(1);
        if (usrs->ntl_team_enabled) {
          if (igButton("Disconnect", (ImVec2){half_w, 0})) {
            usrs->ntl_team_enabled = false;
            ntl_team_disconnect();
            save_user_settings(usrs);
          }
        } else {
          bool can_connect = usrs->ntl_team_id[0] != '\0' &&
                             usrs->ntl_auth_key[0] != '\0';
          igBeginDisabled(!can_connect);
          igPushStyleColor_Vec4(ImGuiCol_Button,
                                (ImVec4){0.297f, 0.265f, 0.484f, 1.0f});
          igPushStyleColor_Vec4(ImGuiCol_ButtonHovered,
                                (ImVec4){0.36f, 0.32f, 0.58f, 1.0f});
          igPushStyleColor_Vec4(ImGuiCol_ButtonActive,
                                (ImVec4){0.24f, 0.21f, 0.40f, 1.0f});
          if (igButton("Connect", (ImVec2){half_w, 0})) {
            usrs->ntl_team_enabled = true;
            save_user_settings(usrs);
            ntl_team_connect_now(env);
          }
          igPopStyleColor(3);
          igEndDisabled();
        }
        igSameLine(0, gap);
        if (igButton("Clear", (ImVec2){half_w, 0})) {
          usrs->ntl_team_enabled = false;
          usrs->ntl_team_id[0] = '\0';
          usrs->ntl_auth_key[0] = '\0';
          ntl_team_disconnect();
          save_user_settings(usrs);
        }

        igIndent(-style->WindowPadding.x);
        igEndTable();
      }
      break;
    }
    case 0:
      igSeparatorText("Input & Display");
      if (igBeginTable("##controls_table", 5, ImGuiTableFlags_None,
                       (ImVec2){}, 0)) {
        // Explicit spacer in the middle: the two settings stay grouped with
        // their labels but sit farther apart on screen.
        igTableSetupColumn("##control_label", ImGuiTableColumnFlags_WidthFixed,
                           content_width * 0.14f, 0);
        igTableSetupColumn("##control_combo", ImGuiTableColumnFlags_None, 0, 0);
        igTableSetupColumn("##gap", ImGuiTableColumnFlags_WidthFixed,
                           content_width * 0.10f, 0);
        igTableSetupColumn("##zoom_label", ImGuiTableColumnFlags_WidthFixed,
                           content_width * 0.14f, 0);
        igTableSetupColumn("##zoom_combo", ImGuiTableColumnFlags_None, 0, 0);

        igTableNextRow(ImGuiTableRowFlags_None, 0);
        igTableSetColumnIndex(0);
        igAlignTextToFramePadding();
        igText("Control mode");
        igTableSetColumnIndex(1);
        igChoice("##control mode", &usrs->control_mode,
                        (const char*[]){"Classic", "Joystick", "Arrow"}, 3);
        igTableSetColumnIndex(2);
        igTableSetColumnIndex(3);
        igAlignTextToFramePadding();
        igText("Zoom mode");
        igTableSetColumnIndex(4);
        igChoice("##zoom mode", &usrs->zoom_mode,
                 (const char*[]){"Slider", "Buttons", "Pinch"}, 3);

#ifndef __ANDROID__
        igTableNextRow(ImGuiTableRowFlags_None, 0);
        igTableSetColumnIndex(0);
        igAlignTextToFramePadding();
        igText("Frame limit");
        igTableSetColumnIndex(1);
        if (igCheckbox("##frame limit", &usrs->frame_limit)) {
          env->config.frame_limit = usrs->frame_limit;
        }
#endif

        igTableNextRow(ImGuiTableRowFlags_None, 0);
        igTableSetColumnIndex(0);
        igAlignTextToFramePadding();
        igText("Frames in flight");
        igTableSetColumnIndex(1);
        int fif_index = usrs->frames_in_flight <= 2 ? 0 : 1;
        igSetNextItemWidth(-1);
        if (igChoice("##fif", &fif_index, (const char*[]){"2", "3"}, 2)) {
          usrs->frames_in_flight = fif_index + 2;
          if (usrs->frames_in_flight != env->config.fif) {
            usr->pending_fif = true;
          }
        }
        if (usrs->frames_in_flight < 2) usrs->frames_in_flight = 2;
#ifdef __ANDROID__
        igTableSetColumnIndex(3);
        igAlignTextToFramePadding();
        igText("Frame limit");
        igTableSetColumnIndex(4);
        env->config.frame_limit = usrs->frame_limit;
        if (igCheckbox("##frame limit", &usrs->frame_limit)) {
          env->config.frame_limit = usrs->frame_limit;
        }

        static int hz_values[16];
        static char hz_labels[16][8];
        static const char* hz_items[16];
        static int hz_count = -1;
        if (hz_count < 0) {
          float supported[16];
          int n = twindow_get_supported_refresh_rates(env->wnd, supported, 16);
          hz_count = 0;
          for (int i = 0; i < n && hz_count < 16; i++) {
            int hz = (int)(supported[i] + 0.5f);
            if (hz >= 30) hz_values[hz_count++] = hz;
          }
          if (hz_count == 0) {
            int max_hz = (int)(twindow_get_max_refresh_rate(env->wnd) + 0.5f);
            hz_values[hz_count++] = max_hz > 0 ? max_hz : 60;
          }
          bool has_saved = false;
          for (int i = 0; i < hz_count; i++)
            if (hz_values[i] == usrs->frame_limit_hz) has_saved = true;
          if (!has_saved && usrs->frame_limit_hz > 0 && hz_count < 16)
            hz_values[hz_count++] = usrs->frame_limit_hz;
          for (int i = 1; i < hz_count; i++) {
            int key = hz_values[i];
            int j = i - 1;
            while (j >= 0 && hz_values[j] > key) {
              hz_values[j + 1] = hz_values[j];
              j--;
            }
            hz_values[j + 1] = key;
          }
          for (int i = 0; i < hz_count; i++) {
            snprintf(hz_labels[i], sizeof(hz_labels[i]), "%d", hz_values[i]);
            hz_items[i] = hz_labels[i];
          }
        }
        int hz_index = 0;
        for (int i = 0; i < hz_count; i++) {
          if (hz_values[i] == usrs->frame_limit_hz) hz_index = i;
        }
        igSameLine(0, -1);
        igBeginDisabled(!usrs->frame_limit);
        igSetNextItemWidth(-1);
        if (igSliderInt("##frame limit hz", &hz_index, 0, hz_count - 1,
                        hz_items[hz_index], ImGuiSliderFlags_AlwaysClamp)) {
          usrs->frame_limit_hz = hz_values[hz_index];
          env->config.frame_limit_hz = usrs->frame_limit_hz;
        }
        igEndDisabled();
#endif
        igTableNextRow(ImGuiTableRowFlags_None, 0);
        igTableSetColumnIndex(0);
        igAlignTextToFramePadding();
        igText("Render Scale");
        igTableSetColumnIndex(1);
        igSetNextItemWidth(-1);
        int render_percent = (int)(usrs->render_scale * 100.0f + 0.5f);
        if (igSliderInt("##render scale", &render_percent, 35, 100, "%d%%",
                        ImGuiSliderFlags_AlwaysClamp)) {
          usrs->render_scale = render_percent / 100.0f;
          // Deferred: the current frame's draw list already references the
          // old viewport texture, so recreating it now crashes.
          usr->pending_viewport_resize = true;
        }
        igTableNextRow(ImGuiTableRowFlags_None, 0);
        igTableSetColumnIndex(0);
        igAlignTextToFramePadding();
        igText("Kill capture");
        igTableSetColumnIndex(1);
        if (igCheckbox("##save kill photos", &usrs->save_kill_photos) &&
            usrs->save_kill_photos) {
          kill_photos_request_permission();
        }
        igSameLine(0, -1);
        igBeginDisabled(!usrs->save_kill_photos);
        igSetNextItemWidth(-1);
        igChoice("##image format", &usrs->kill_photo_format,
                 (const char*[]){"PNG", "JPEG"}, 2);
        igEndDisabled();

        igTableSetColumnIndex(3);
        igAlignTextToFramePadding();
        igText("Capture ratio");
        igTableSetColumnIndex(4);
        igBeginDisabled(!usrs->save_kill_photos);
        igSetNextItemWidth(-1);
        igChoice("##capture ratio", &usrs->kill_photo_aspect,
                 (const char*[]){"1:1", "16:9", "9:16", "16:10", "4:3",
                                 "3:2", "Full screen"},
                 7);
        igEndDisabled();
        igEndTable();
      }


      if (igButton("Edit HUD", (ImVec2){ctx->size[0] * 0.30f, 0})) {
        // Enter the game with the bot driving so the widgets can be moved.
        usrs->hotkeys[HOTKEY_BOT].active = true;
        usr->tcontrols.edit_mode = true;
        usr->tcontrols.zoom_selected = false;
        usr->tcontrols.drag_target = -1;
        usr->tcontrols.selected_target = -1;
        usr->tcontrols.drag_finger_id = -1;
        usr->gdata.conn = CONNECTING;
        usr->gdata.curr_screen = PLAYING;
        glfwSetTime(0);
        server_connect(env);
      }
      igSameLine(0, -1);
      if (igButton("Help", (ImVec2){ctx->size[0] * 0.20f, 0})) {
        igOpenPopup_Str("Help", 0);
      }
      if (igIsPopupOpen_Str("Help", 0)) {
        igSetNextWindowPos(
            (ImVec2){ctx->size[0] * 0.5f, ctx->size[1] * 0.5f},
            ImGuiCond_Appearing, (ImVec2){0.5f, 0.5f});
        igSetNextWindowSize(
            (ImVec2){ctx->size[0] * 0.85f, ctx->size[1] * 0.85f},
            ImGuiCond_Appearing);
      }
      if (igBeginPopupModal("Help", NULL,
                            ImGuiWindowFlags_NoResize |
                                ImGuiWindowFlags_NoMove |
                                ImGuiWindowFlags_NoScrollbar)) {
        igPushStyleVar_Float(ImGuiStyleVar_ScrollbarSize,
                             style->ScrollbarSize * 3.0f);
        // Larger text: the help is long and meant to be read.
        igPushFont(usr->imgui_data.regular_font[usrs->ui_font_size],
                   usr->imgui_data.regular_font[usrs->ui_font_size]->LegacySize *
                       1.25f);
        igBeginChild_Str("##help_scroll", (ImVec2){0, -igGetFrameHeight()},
                         ImGuiChildFlags_None, ImGuiWindowFlags_None);
        static const char* help_sections[][2] = {
            {"Input & Display",
             "Control mode: Classic aims from the screen center to your finger. "
             "Joystick uses a fixed base: the direction goes from it to your finger. "
             "Arrow is relative: the origin is where you touch and the arrow shows "
             "the aim.\n"
             "Zoom mode: Slider (draggable bar), Buttons (+ / -), Pinch (two fingers "
             "anywhere except HUD buttons) or Volume keys (hardware keys, no widget).\n"
             "Frame limit: target refresh rate for the panel. The selector goes "
             "up to the maximum the panel supports; the panel may currently run "
             "lower. FIFO paces the rest.\n"
             "Frames in flight (2-3): frames the CPU prepares ahead. Higher "
             "is smoother under load, lower is faster. Applies immediately.\n"
             "Render Scale: internal resolution (35%-100%). 100% is native "
             "(sharpest); lower is faster and softer. It only scales the game "
             "scene, the HUD stays sharp, so compare it in-game.\n"
             "Kill capture: saves a photo per kill (nickname, kills, rank, score) to "
             "Pictures/VlitherKills. PNG is lossless; JPEG is lighter. Capture "
             "ratio picks the crop shape (1:1, 16:9, 20:9, 19.5:9, 16:10, 4:3, "
             "3:2). Visible player names and the assist line are painted on the "
             "photo too."},
            {"General",
             "Arrow size: scales the arrow (48 = 1x, range 16-64).\n"
             "Names font size / Show snake scores: label size and scores next to "
             "names.\n"
             "Smooth zoom: eases zoom changes.\n"
             "Zoom step: how much each zoom input changes the zoom (wheel, + / -, "
             "pinch sensitivity, volume keys).\n"
             "Border color / Laser color / Laser thickness: arena border and assist "
             "line (1-4 px).\n"
             "Instant restart: reconnects automatically after dying.\n"
             "Bot circle after score / Bot radius multiplier: bot indicator size."},
            {"Normal Mode / Assist Mode",
             "Each tab is a profile; the ASSIST hotkey switches between them, so you "
             "can keep a pretty one and a competitive one.\n"
             "Show background / accessories / shadows / death effect / outline "
             "player names: visual toggles.\n"
             "Segment separation / Background scale: body segment spacing and "
             "background zoom.\n"
             "Render mode: Texture (full), Solid (flat) or Flat (minimal, fastest).\n"
             "Boost effect / strength / type: the glow while boosting.\n"
             "Food shader / scale (1x-3x, 1.5x default) / float / flicker / "
             "color: food appearance."},
            {"HUD editor",
             "Edit HUD enters a match with a bot driving. Drag any element "
             "(joystick, boost, zoom widget, hotkeys, minimap, leaderboard, stats, "
             "kills/rank/score) to move it, tap to select it. Size + / - and "
             "Opacity + / - change the selection; Rotate only applies to the zoom "
             "slider. Add button shows extra hotkeys, Reset HUD restores the HUD "
             "defaults (the Settings Reset does not touch the HUD) and Done "
             "saves."},
            {"Minimap",
             "Shows the arena (top-left by default, movable in the HUD editor) and "
             "your position. The text below shows heading and explored area. Its "
             "size comes from the HUD editor (Size +/-)."},
        };
        for (int i = 0; i < (int)(sizeof(help_sections) / sizeof(help_sections[0]));
             i++) {
          igSeparatorText(help_sections[i][0]);
          igTextWrapped("%s", help_sections[i][1]);
        }
        igEndChild();
        igPopFont();
        igPopStyleVar(1);
        float close_w = ctx->size[0] * 0.14f;
        igSetCursorPosX((igGetWindowWidth() - close_w) * 0.5f);
        if (igButton("Close", (ImVec2){close_w, 0})) igCloseCurrentPopup();
        igEndPopup();
      }
      break;
    default: break;
  }
  igEndChild();
  igPopStyleVar(2);
  igEndChild();

  const char* tab_names[5] = {"Input & Display", "General", "Normal Mode",
                              "Assist Mode", "NTL Team"};
  float tab_width = content_width / 5.0f;
  igSetCursorPosX(margin_x);
  igSetCursorPosY(ctx->size[1] - margin_y - bar_height);
  for (int i = 0; i < 5; i++) {
    if (i > 0) igSameLine(0, 0);
    bool active = selected_tab == i;
    if (active) {
      igPushStyleColor_Vec4(ImGuiCol_Button,
                            (ImVec4){0.297f, 0.265f, 0.484f, 1.0f});
      igPushStyleColor_Vec4(ImGuiCol_ButtonHovered,
                            (ImVec4){0.36f, 0.32f, 0.58f, 1.0f});
      igPushStyleColor_Vec4(ImGuiCol_ButtonActive,
                            (ImVec4){0.24f, 0.21f, 0.40f, 1.0f});
    }
    if (igButton(tab_names[i], (ImVec2){tab_width, bar_height})) {
      selected_tab = i;
    }
    if (active) igPopStyleColor(3);
  }
#else
  float child_window_height =
      ctx->size[1] - style->WindowPadding.y * 4 - frame_height;

  if (igBeginTable("settings_table", 4, ImGuiTableFlags_None, (ImVec2){}, 0)) {
    igTableNextRow(ImGuiTableRowFlags_None, 0);

    igTableSetColumnIndex(0);
    settings_draw_general(env, child_window_height);

    igTableSetColumnIndex(1);
    settings_draw_mode(env, 0, child_window_height);

    igTableSetColumnIndex(2);
    settings_draw_mode(env, 1, child_window_height);

    igTableSetColumnIndex(3);
    settings_draw_hotkeys(env, child_window_height);

    igEndTable();
  }

  igSetCursorPosX(ctx->size[0] - style->WindowPadding.x - 150 -
                  style->ItemSpacing.x - 150);
  igSetCursorPosY(ctx->size[1] - style->WindowPadding.y - frame_height);
  if (igButton("Reset", (ImVec2){150, 0})) {
    // Only settings: the HUD layout has its own Reset in the editor.
    hud_layout saved_hud = usrs->hud;
    user_settings_default(usrs);
    usrs->hud = saved_hud;
    env->config.frame_limit = usrs->frame_limit;
    if (usrs->frames_in_flight != env->config.fif) usr->pending_fif = true;
  }
  igSameLine(0, -1);
  if (igButton("OK", (ImVec2){150, 0})) {
    save_user_settings(usrs);
    gdata->curr_screen = TITLE_SCREEN;
  }
#endif

  igPopFont();
}


void ui_settings_destroy(tenv* env) {}
