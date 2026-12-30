#include "title_screen.h"

#include <string.h>

#include "../network/ntl_team.h"
#include "../network/server.h"
#include "../user.h"
#include "server_list.h"
#include "skin_editor.h"
#include "ui_atlas_rects.h"

// Server (globe) button: explicit size, gray like the action buttons.
static bool title_server_button(tenv* env, float width, float height,
                                ImVec4 background, ImVec4 hovered_color) {
  tuser_data* usr = env->usr;
  ImGuiStyle* style = igGetStyle();
  ImVec2 pos;
  igGetCursorScreenPos(&pos);
  bool clicked = igInvisibleButton("##servers", (ImVec2){width, height},
                                   ImGuiButtonFlags_None);
  bool hovered = igIsItemHovered(ImGuiHoveredFlags_None);
  ImDrawList* draw = igGetWindowDrawList();
  ImVec2 end = {pos.x + width, pos.y + height};
  ImDrawList_AddRectFilled(draw, pos, end,
                          igGetColorU32_Vec4(hovered ? hovered_color
                                                     : background),
                          style->FrameRounding, ImDrawFlags_None);
  if (usr->viewport_widget.ui_atlas != VK_NULL_HANDLE) {
    const ui_icon_rect r = UI_ATLAS_RECTS[UI_ICON_GLOBE_ICON_BOLD];
    float icon = (width < height ? width : height) * 0.68f;
    ImVec2 center = {pos.x + width * 0.5f, pos.y + height * 0.5f};
    ImDrawList_AddImage(
        draw, (ImTextureRef){NULL, (ImTextureID)usr->viewport_widget.ui_atlas},
        (ImVec2){center.x - icon * 0.5f, center.y - icon * 0.5f},
        (ImVec2){center.x + icon * 0.5f, center.y + icon * 0.5f},
        (ImVec2){r.u0, r.v0}, (ImVec2){r.u1, r.v1},
        igGetColorU32_Vec4((ImVec4){1, 1, 1, 1}));
  } else {
    ImVec2 text_size;
    igCalcTextSize(&text_size, "S", NULL, false, -1);
    ImDrawList_AddText_Vec2(
        draw,
        (ImVec2){pos.x + (width - text_size.x) * 0.5f,
                 pos.y + (height - text_size.y) * 0.5f},
        igGetColorU32_Vec4((ImVec4){1, 1, 1, 1}), "S", NULL);
  }
  return clicked;
}

// IP field drawn by hand so its height is exact at any UI scale.
static bool title_ip_field(float width, float height, const char* text) {
  ImGuiStyle* style = igGetStyle();
  ImVec2 pos;
  igGetCursorScreenPos(&pos);
  bool clicked = igInvisibleButton("##ip_field", (ImVec2){width, height},
                                   ImGuiButtonFlags_None);
  bool hovered = igIsItemHovered(ImGuiHoveredFlags_None);
  ImDrawList* draw = igGetWindowDrawList();
  ImVec4 background = hovered ? (ImVec4){0.36f, 0.32f, 0.58f, 1.0f}
                              : (ImVec4){0.297f, 0.265f, 0.484f, 1.0f};
  ImVec2 end = {pos.x + width, pos.y + height};
  ImDrawList_AddRectFilled(draw, pos, end, igGetColorU32_Vec4(background),
                          style->FrameRounding, ImDrawFlags_None);

  ImVec2 text_size;
  igCalcTextSize(&text_size, text, NULL, false, -1);
  ImDrawList_AddText_Vec2(
      draw,
      (ImVec2){pos.x + (width - text_size.x) * 0.5f,
               pos.y + (height - text_size.y) * 0.5f},
      igGetColorU32_Vec4((ImVec4){0.89f, 0.89f, 0.89f, 1.0f}), text, NULL);
  return clicked;
}

void ui_title_screen_init(tenv* env) {}

void ui_title_screen(tenv* env) {
  tuser_data* usr = env->usr;
  tcontext* ctx = env->ctx;
  user_settings* usrs = &usr->usrs;
  ImGuiStyle* style = igGetStyle();
  
  // version, readable and away from the corner
  char version_str[16] = {0};
  sprintf(version_str, "v%s", APP_VERSION);
  igPushFont(usr->imgui_data.regular_font[FONT_SIZE_REGULAR],
             usr->imgui_data.regular_font[FONT_SIZE_REGULAR]->LegacySize);
  ImVec2 vtxtsz;
  igCalcTextSize(&vtxtsz, version_str, NULL, false, -1);
  float vmargin_x = ctx->size[0] * 0.02f;
  float vmargin_y = ctx->size[1] * 0.02f;
  igSetCursorPosX(ctx->size[0] - vtxtsz.x - vmargin_x);
  igSetCursorPosY(vmargin_y);
  igTextColored((ImVec4){0.168f, 0.668f, 0.375f, 1}, version_str);
  igPopFont();

  font_size title_font = usrs->ui_font_size;
  float title_font_scale = 1.1f;
#ifdef __ANDROID__
  // Larger information and widgets on touch screens.
  if (title_font < FONT_SIZE_LARGE) title_font++;
  title_font_scale = 1.6f;
#endif
  igPushFont(usr->imgui_data.regular_font[title_font],
             usr->imgui_data.regular_font[title_font]->LegacySize *
                 title_font_scale);

  usr->r->global.bg_opacity = 0;
  usr->r->global.bd_opacity = 0;
  usr->r->global.minimap_opacity = 0;

  float frame_height = igGetFrameHeight();
  float menu_y = ctx->size[1] / 2.0f;

  float logo_size = 440;

  igPushFont(usr->imgui_data.mono_font[title_font],
             usr->imgui_data.mono_font[title_font]->LegacySize *
                 title_font_scale);
  igSetCursorPosX(ctx->size[0] / 2.0f - logo_size / 2);
  igSetCursorPosY(menu_y -
                  (igGetFrameHeight() - style->ItemSpacing.x) * 3);
  int tot_sec = (int)usrs->play_time;
  int hours = tot_sec / 3600;
  int minutes = (tot_sec % 3600) / 60;
  int seconds = tot_sec % 60;
  igTextColored((ImVec4){1, 1, 1, 0.5f}, "\ue99e");
  igSameLine(0, -1);
  igTextColored((ImVec4){1, 1, 1, 0.5f}, "%d", usrs->score);
  igSetCursorPosX(ctx->size[0] / 2.0f - logo_size / 2);
  igSetCursorPosY(menu_y -
                  (igGetFrameHeight() - style->ItemSpacing.x) * 2);
  igTextColored((ImVec4){1, 1, 1, 0.5f}, "\ueaeb");
  igSameLine(0, -1);
  igTextColored((ImVec4){1, 1, 1, 0.5f}, "%d", usrs->kills);
  igSetCursorPosX(ctx->size[0] / 2.0f - logo_size / 2);
  igSetCursorPosY(menu_y -
                  (igGetFrameHeight() - style->ItemSpacing.x));
  igTextColored((ImVec4){1, 1, 1, 0.6}, "\ue952");
  igSameLine(0, -1);
  igTextColored((ImVec4){1, 1, 1, 0.6}, "%02d:%02d:%02d", hours, minutes,
                seconds);
  igPopFont();

#ifdef __ANDROID__
  // Same centered layout as desktop, with larger widgets and spacing.
  float center_w = logo_size * 1.9f;
  float extra_pad = style->FramePadding.y * 1.5f;
  igPushStyleVar_Vec2(ImGuiStyleVar_FramePadding,
                      (ImVec2){style->FramePadding.x * 1.5f, extra_pad});
  igPushStyleVar_Vec2(ImGuiStyleVar_ItemSpacing,
                      (ImVec2){style->ItemSpacing.x,
                               style->ItemSpacing.y * 4.0f});
  float frame_h = frame_height + (extra_pad - style->FramePadding.y) * 2;
  float button_h = frame_h * 1.3f;
#else
  float center_w = logo_size;
  float frame_h = frame_height;
  float button_h = 0.0f;
#endif
  float center_x = ctx->size[0] / 2.0f - center_w / 2;

  igSetCursorPosX(center_x);
  igSetCursorPosY(menu_y + style->ItemSpacing.y);
  igPushItemWidth(center_w);
  igPushStyleColor_Vec4(ImGuiCol_Button,
                        (ImVec4){0.297f, 0.265f, 0.484f, 1.0f});
  igPushStyleColor_Vec4(ImGuiCol_ButtonHovered,
                        (ImVec4){0.36f, 0.32f, 0.58f, 1.0f});
  igPushStyleColor_Vec4(ImGuiCol_ButtonActive,
                        (ImVec4){0.24f, 0.21f, 0.40f, 1.0f});
  // One tall server button on the right of both Nick and IP rows.
  float tall_w = frame_h * 2.0f;
  float field_w = center_w - tall_w - style->ItemSpacing.x;
  float tall_h = frame_h * 2.0f;
  if (igButton(usrs->nickname[0] ? usrs->nickname : "Nickname",
               (ImVec2){field_w, frame_h}))
    app_open_text_dialog(0, "Nickname", usrs->nickname);
  igSetCursorPosX(center_x);
  // No gap between nickname and server: they read as one block.
  igSetCursorPosY(menu_y + style->ItemSpacing.y + frame_h);
  if (title_ip_field(field_w, frame_h,
                     usrs->ipv4[0] ? usrs->ipv4 : "IPv4:Port"))
    app_open_text_dialog(1, "IPv4:Port", usrs->ipv4);
  igPopStyleColor(3);
  igPopItemWidth();
  igSetCursorPosX(center_x + center_w - tall_w);
  igSetCursorPosY(menu_y + style->ItemSpacing.y);
  if (title_server_button(env, tall_w, tall_h,
                          igGetStyle()->Colors[ImGuiCol_Button],
                          igGetStyle()->Colors[ImGuiCol_ButtonHovered]))
    usr->gdata.curr_screen = SERVER_LIST;
  igSetCursorPosX(center_x);
  igSetCursorPosY(menu_y + style->ItemSpacing.y * 2 + frame_h * 2);
  if (igButton("\uea1c Play", (ImVec2){center_w, button_h})) {
    usr->gdata.conn = CONNECTING;
    usr->gdata.curr_screen = PLAYING;
    glfwSetTime(0);
    server_connect(env);
  }
  igSetCursorPosX(center_x);
  igSetCursorPosY(menu_y + style->ItemSpacing.y * 3 + frame_h * 3);
  if (igButton("\ue90c Skin editor",
               (ImVec2){center_w / 2 - style->ItemSpacing.x / 2, button_h})) {
    ui_skin_editor_open(env);
    usr->gdata.curr_screen = SKIN_EDITOR;
  }
  igSameLine(0, -1);
  if (igButton("\ue991 Settings",
               (ImVec2){center_w / 2 - style->ItemSpacing.x / 2, button_h})) {
    usr->gdata.curr_screen = SETTINGS;
  }
  igSetCursorPosX(center_x);
  igSetCursorPosY(menu_y + style->ItemSpacing.y * 4 + frame_h * 4);
  if (igButton("\ue9b6 Quit", (ImVec2){center_w, button_h})) {
    env->config.running = false;
    save_user_settings(usrs);
  }
#ifdef __ANDROID__
  igPopStyleVar(2);
#endif

  igPopFont();

  if (usrs->ntl_team_enabled) {
    ntl_team_member team[NTL_TEAM_MAX];
    int team_n = ntl_team_get_members(team, NTL_TEAM_MAX);
    float right_start = center_x + center_w + ctx->size[0] * 0.03f;
    float panel_w = ctx->size[0] - right_start - vmargin_x;
    if (panel_w >= 180.0f) {
      float panel_y = vmargin_y + vtxtsz.y + style->ItemSpacing.y * 3.0f;
      float max_panel_h = ctx->size[1] - panel_y - vmargin_y;
      igPushFont(usr->imgui_data.regular_font[FONT_SIZE_REGULAR],
                 usr->imgui_data.regular_font[FONT_SIZE_REGULAR]->LegacySize);
      igSetCursorPosX(right_start);
      igSetCursorPosY(panel_y);
      igPushStyleVar_Vec2(ImGuiStyleVar_WindowPadding, (ImVec2){6.0f, 4.0f});
      igPushStyleColor_Vec4(ImGuiCol_ChildBg,
                            (ImVec4){0.0f, 0.0f, 0.0f, 0.0f});
      igSetNextWindowSizeConstraints((ImVec2){panel_w, 0.0f},
                                     (ImVec2){panel_w, max_panel_h}, NULL,
                                     NULL);
      if (igBeginChild_Str("##ntl_players_list", (ImVec2){panel_w, 0.0f},
                           ImGuiChildFlags_AutoResizeY,
                           ImGuiWindowFlags_None)) {
        int shown = 0;
        for (int i = 0; i < team_n; i++) {
          const ntl_team_member* m = &team[i];
          const char* display_nick = m->nick;
          size_t nlen = strlen(m->nick);
          if (nlen >= 8) {
            bool all_alnum = true;
            for (int k = 0; k < 8; k++) {
              unsigned char ch = (unsigned char)m->nick[k];
              if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                    (ch >= '0' && ch <= '9'))) {
                all_alnum = false;
                break;
              }
            }
            if (all_alnum) display_nick = m->nick + 8;
          }
          bool in_menu =
              (m->srv[0] == '\0' || strcmp(m->srv, "_GAME_MENU_") == 0);
          if (display_nick[0] == '\0' && in_menu && m->score == 0 &&
              m->dt[0] == '\0') {
            continue;
          }
          if (shown > 0) igSeparator();
          shown++;

          igPushID_Int(i);
          ImVec2 dot_pos;
          igGetCursorScreenPos(&dot_pos);
          float lh = igGetTextLineHeight();
          ImU32 dot_col = igGetColorU32_Vec4(
              in_menu ? (ImVec4){0.85f, 0.72f, 0.25f, 1.0f}
                      : (ImVec4){0.22f, 0.80f, 0.45f, 1.0f});
          ImDrawList_AddCircleFilled(
              igGetWindowDrawList(),
              (ImVec2){dot_pos.x + 5.0f, dot_pos.y + lh * 0.5f}, 4.5f, dot_col,
              12);
          igDummy((ImVec2){12.0f, lh});
          igSameLine(0, 4.0f);
          igText("%s", display_nick);

          if (m->dt[0] != '\0') {
            igIndent(16.0f);
            igTextColored((ImVec4){0.45f, 0.82f, 0.88f, 0.95f}, "%s", m->dt);
            igUnindent(16.0f);
          }

          igIndent(16.0f);
          if (!in_menu) {
            igPushStyleColor_Vec4(ImGuiCol_Button,
                                  (ImVec4){0.297f, 0.265f, 0.484f, 1.0f});
            igPushStyleColor_Vec4(ImGuiCol_ButtonHovered,
                                  (ImVec4){0.36f, 0.32f, 0.58f, 1.0f});
            igPushStyleColor_Vec4(ImGuiCol_ButtonActive,
                                  (ImVec4){0.24f, 0.21f, 0.40f, 1.0f});
            if (igSmallButton("Join")) {
              strncpy(usrs->ipv4, m->srv, MAX_IPV4_LEN);
              usrs->ipv4[MAX_IPV4_LEN] = '\0';
              server_list_clear_selection();
              usr->gdata.conn = CONNECTING;
              usr->gdata.curr_screen = PLAYING;
              glfwSetTime(0);
              server_connect(env);
            }
            igPopStyleColor(3);
            igSameLine(0, 6.0f);
            igTextDisabled("%s", m->srv);
          } else {
            igTextDisabled("In menu");
          }
          igUnindent(16.0f);
          igPopID();
        }
        if (shown == 0) {
          igTextDisabled("%s", team_n > 0 ? "No active players"
                                          : ntl_team_status_text());
        }
      }
      igEndChild();
      igPopStyleColor(1);
      igPopStyleVar(1);
      igPopFont();
    }

    float left_x = vmargin_x;
    float left_w = center_x - ctx->size[0] * 0.03f - left_x;
    if (left_w >= 180.0f) {
      float panel_y = vmargin_y + vtxtsz.y + style->ItemSpacing.y * 3.0f;
      float max_chat_h = ctx->size[1] - panel_y - vmargin_y;
      igPushFont(usr->imgui_data.regular_font[FONT_SIZE_REGULAR],
                 usr->imgui_data.regular_font[FONT_SIZE_REGULAR]->LegacySize);
      igSetCursorPosX(left_x);
      igSetCursorPosY(panel_y);
      igPushStyleVar_Vec2(ImGuiStyleVar_WindowPadding, (ImVec2){4.0f, 2.0f});
      igPushStyleColor_Vec4(ImGuiCol_ChildBg,
                            (ImVec4){0.0f, 0.0f, 0.0f, 0.0f});
      igSetNextWindowSizeConstraints((ImVec2){left_w, 0.0f},
                                     (ImVec2){left_w, max_chat_h}, NULL, NULL);
      if (igBeginChild_Str("##ntl_team_chat", (ImVec2){left_w, 0.0f},
                           ImGuiChildFlags_AutoResizeY,
                           ImGuiWindowFlags_None)) {
        ImVec2 ipos;
        igGetCursorScreenPos(&ipos);
        float isz = igGetTextLineHeight() * 1.45f;
        ImVec2 tsz;
        igCalcTextSize(&tsz, "Team Chat", NULL, false, -1);
        if (igInvisibleButton("##chat_compose_btn",
                              (ImVec2){isz + 10.0f + tsz.x, isz + 8.0f},
                              ImGuiButtonFlags_None)) {
          app_open_text_dialog(5, "Team Chat", "");
        }
        bool ihov = igIsItemHovered(ImGuiHoveredFlags_None);
        ImU32 icol = igGetColorU32_Vec4(
            ihov ? (ImVec4){0.45f, 0.85f, 1.0f, 1.0f}
                 : (ImVec4){0.85f, 0.85f, 0.90f, 0.85f});
        ImDrawList* dl = igGetWindowDrawList();
        ImDrawList_AddRect(dl, (ImVec2){ipos.x + 1.0f, ipos.y + 2.0f},
                           (ImVec2){ipos.x + isz + 2.0f, ipos.y + isz - 2.0f},
                           icol, 4.0f, ImDrawFlags_None, 2.0f);
        ImDrawList_AddLine(
            dl, (ImVec2){ipos.x + 6.0f, ipos.y + isz - 2.0f},
            (ImVec2){ipos.x + 3.0f, ipos.y + isz + 5.0f}, icol, 2.0f);
        ImDrawList_AddLine(
            dl, (ImVec2){ipos.x + 3.0f, ipos.y + isz + 5.0f},
            (ImVec2){ipos.x + 12.0f, ipos.y + isz - 2.0f}, icol, 2.0f);
        ImDrawList_AddText_Vec2(
            dl, (ImVec2){ipos.x + isz + 10.0f, ipos.y + (isz - tsz.y) * 0.5f},
            icol, "Team Chat", NULL);

        ntl_team_chat_msg msgs[NTL_CHAT_MAX];
        int msg_n = ntl_team_get_chat(msgs, NTL_CHAT_MAX);
        if (msg_n > 0) {
          igSpacing();
          for (int i = 0; i < msg_n; i++) {
            const ntl_team_chat_msg* cm = &msgs[i];
            ImVec4 col = cm->is_me ? (ImVec4){0.45f, 0.85f, 1.0f, 0.95f}
                                   : (ImVec4){1.0f, 1.0f, 1.0f, 0.85f};
            if (cm->sender[0] != '\0') {
              igTextColored(col, "%s: %s", cm->sender, cm->text);
            } else {
              igTextColored(col, "%s", cm->text);
            }
          }
        }
      }
      igEndChild();
      igPopStyleColor(1);
      igPopStyleVar(1);
      igPopFont();
    }
  }
}

void ui_title_screen_destroy(tenv* env) {}
