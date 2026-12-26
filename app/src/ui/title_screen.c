#include "title_screen.h"

#include "../network/server.h"
#include "../user.h"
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
}

void ui_title_screen_destroy(tenv* env) {}
