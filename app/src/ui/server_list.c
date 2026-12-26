#include "server_list.h"

#include "../network/server_ping.h"
#include "../user.h"

typedef struct server_selection {
  bool valid;
  bool dome;
  int id;
  int ms;
  int port;
  char ip[16];
} server_selection;

static int selected_tab = 0;
static server_selection selection;

void server_list_clear_selection(void) { selection.valid = false; }

static ImVec4 ms_color(int ms) {
  if (ms < 60) return (ImVec4){0.168f, 0.668f, 0.375f, 1.0f};
  if (ms < 120) return (ImVec4){0.95f, 0.75f, 0.20f, 1.0f};
  return (ImVec4){0.90f, 0.25f, 0.25f, 1.0f};
}

static void draw_text(tenv* env, ImDrawList* draw_list, ImFont* font,
                      const char* text, float center_x, float y,
                      float max_width, ImVec4 color) {
  float scale = env->usr->ui_scale;
  igPushFont(font, font->LegacySize * scale);
  ImVec2 text_size;
  igCalcTextSize(&text_size, text, NULL, false, -1);
  if (text_size.x > max_width && text_size.x > 0.0f) {
    igPopFont();
    igPushFont(font, font->LegacySize * scale * (max_width / text_size.x));
    igCalcTextSize(&text_size, text, NULL, false, -1);
  }
  ImDrawList_AddText_Vec2(
      draw_list, (ImVec2){center_x - text_size.x * 0.5f, y},
      igGetColorU32_Vec4(color), text, NULL);
  igPopFont();
}

static float card_height(tenv* env) {
  float scale = env->usr->ui_scale;
  ImGuiStyle* style = igGetStyle();
  return (24.0f + 20.0f + 24.0f) * scale + style->ItemSpacing.y * 6.0f;
}

static bool draw_card(tenv* env, const pinged_server* server, ImVec2 size,
                      bool selected) {
  tuser_data* usr = env->usr;
  ImGuiStyle* style = igGetStyle();
  float scale = usr->ui_scale;

  ImVec2 pos;
  igGetCursorScreenPos(&pos);
  char card_id[32];
  snprintf(card_id, sizeof(card_id), "%s:%d", server->ip, server->port);
  igPushID_Str(card_id);
  bool clicked = igInvisibleButton("##server_card", size, ImGuiButtonFlags_None);
  bool hovered = igIsItemHovered(ImGuiHoveredFlags_None);
  ImDrawList* draw_list = igGetWindowDrawList();

  float rounding = 8.0f * scale;
  ImVec4 background = (ImVec4){0.16f, 0.17f, 0.23f, 1.0f};
  if (server->state != PING_OK)
    background = (ImVec4){0.11f, 0.12f, 0.16f, 1.0f};
  else if (hovered)
    background = (ImVec4){0.22f, 0.24f, 0.34f, 1.0f};
  if (selected) background = (ImVec4){0.20f, 0.18f, 0.33f, 1.0f};
  ImVec2 end = {pos.x + size.x, pos.y + size.y};
  ImDrawList_AddRectFilled(draw_list, pos, end,
                          igGetColorU32_Vec4(background), rounding,
                          ImDrawFlags_None);
  ImVec4 border = selected ? (ImVec4){0.297f, 0.265f, 0.484f, 1.0f}
                           : (ImVec4){0.32f, 0.35f, 0.45f, 1.0f};
  ImDrawList_AddRect(draw_list, pos, end, igGetColorU32_Vec4(border), rounding,
                     ImDrawFlags_None, selected ? 2.0f * scale : 1.0f * scale);

  float pad = style->ItemSpacing.y * 2.5f;
  char id_text[16];
  if (server->id >= 0)
    snprintf(id_text, sizeof(id_text), "%d", server->id);
  else
    snprintf(id_text, sizeof(id_text), "N/A");

  char ms_text[32];
  ImVec4 ms_text_color;
  if (server->state == PING_OK) {
    snprintf(ms_text, sizeof(ms_text), "%d · %d ms", server->port, server->ms);
    ms_text_color = ms_color(server->ms);
  } else if (server->state == PING_PENDING) {
    snprintf(ms_text, sizeof(ms_text), "%d · ...", server->port);
    ms_text_color = (ImVec4){1.0f, 1.0f, 1.0f, 0.45f};
  } else {
    snprintf(ms_text, sizeof(ms_text), "%d · offline", server->port);
    ms_text_color = (ImVec4){0.90f, 0.35f, 0.35f, 0.75f};
  }

  ImFont* id_font = usr->imgui_data.regular_font_bold[FONT_SIZE_REGULAR];
  ImFont* ip_font = usr->imgui_data.mono_font[FONT_SIZE_SMALL];
  ImFont* ms_font = usr->imgui_data.regular_font_bold[FONT_SIZE_REGULAR];
  float center_x = pos.x + size.x * 0.5f;
  float max_text_width = size.x - pad * 2.0f;
  const char* title = server->name ? server->name : id_text;
  float y = pos.y + pad;
  draw_text(env, draw_list, id_font, title, center_x, y, max_text_width,
            (ImVec4){1.0f, 1.0f, 1.0f, 1.0f});
  y += id_font->LegacySize * scale + pad * 0.5f;
  draw_text(env, draw_list, ip_font, server->ip, center_x, y, max_text_width,
            (ImVec4){0.85f, 0.87f, 0.92f, 1.0f});
  y += ip_font->LegacySize * scale + pad * 0.5f;
  draw_text(env, draw_list, ms_font, ms_text, center_x, y, max_text_width,
            ms_text_color);

  igPopID();
  return clicked && server->state != PING_DEAD;
}

static void select_server(tenv* env, const pinged_server* server) {
  tuser_data* usr = env->usr;
  selection.valid = true;
  selection.dome = server->dome;
  selection.id = server->id;
  selection.ms = server->ms;
  selection.port = server->port;
  snprintf(selection.ip, sizeof(selection.ip), "%s", server->ip);
  snprintf(usr->usrs.ipv4, sizeof(usr->usrs.ipv4), "%s:%d", server->ip,
           server->port);
  usr->gdata.curr_screen = TITLE_SCREEN;
}

static bool tab_button(const char* label, bool active, float height) {
  if (active) {
    igPushStyleColor_Vec4(ImGuiCol_Button,
                          (ImVec4){0.297f, 0.265f, 0.484f, 1.0f});
    igPushStyleColor_Vec4(ImGuiCol_ButtonHovered,
                          (ImVec4){0.36f, 0.32f, 0.58f, 1.0f});
    igPushStyleColor_Vec4(ImGuiCol_ButtonActive,
                          (ImVec4){0.24f, 0.21f, 0.40f, 1.0f});
  }
  bool clicked = igButton(label, (ImVec2){0, height});
  if (active) igPopStyleColor(3);
  return clicked;
}

static int server_rank(const pinged_server* server) {
  if (server->state == PING_OK) return 0;
  if (server->state == PING_PENDING) return 1;
  return 2;
}

static bool server_goes_before(const pinged_server* a,
                               const pinged_server* b) {
  int rank_a = server_rank(a);
  int rank_b = server_rank(b);
  if (rank_a != rank_b) return rank_a < rank_b;
  if (a->state == PING_OK) return a->ms < b->ms;
  return false;
}

static void draw_grid(tenv* env, bool dome) {
  tuser_data* usr = env->usr;

  pinged_server servers[512];
  int count = 0;
  int total = server_ping_total(dome);
  for (int i = 0; i < total && count < 512; i++) {
    pinged_server server;
    if (server_ping_get(dome, i, &server)) servers[count++] = server;
  }

  for (int i = 1; i < count; i++) {
    pinged_server key = servers[i];
    int j = i - 1;
    while (j >= 0 && server_goes_before(&key, &servers[j])) {
      servers[j + 1] = servers[j];
      j--;
    }
    servers[j + 1] = key;
  }

  if (count == 0) {
    if (server_ping_in_progress())
      igTextColored((ImVec4){1, 1, 1, 0.6f},
                    "Looking for servers with the lowest latency...");
    else
      igTextColored((ImVec4){1, 1, 1, 0.6f},
                    "No server answered. Press Refresh to scan again.");
    return;
  }

  ImVec2 available;
  igGetContentRegionAvail(&available);
  float min_card_width = 200.0f * usr->ui_scale;
  int columns = (int)(available.x / min_card_width);
  if (columns < 1) columns = 1;
  if (columns > 6) columns = 6;

  if (igBeginTable("##server_grid", columns, ImGuiTableFlags_SizingStretchSame,
                   (ImVec2){}, 0)) {
    float height = card_height(env);
    for (int i = 0; i < count; i++) {
      if (i % columns == 0) igTableNextRow(ImGuiTableRowFlags_None, 0);
      igTableSetColumnIndex(i % columns);

      bool is_selected =
          servers[i].state == PING_OK && selection.valid &&
          selection.port == servers[i].port &&
          strcmp(selection.ip, servers[i].ip) == 0;
      ImVec2 cell;
      igGetContentRegionAvail(&cell);
      if (draw_card(env, &servers[i], (ImVec2){cell.x, height}, is_selected)) {
        select_server(env, &servers[i]);
        break;
      }
    }
    igEndTable();
  }
}

void ui_server_list_init(tenv* env) {}

void ui_server_list(tenv* env) {
  tuser_data* usr = env->usr;
  tcontext* ctx = env->ctx;
  game_data* gdata = &usr->gdata;
  user_settings* usrs = &usr->usrs;
  ImGuiStyle* style = igGetStyle();

  server_ping_start();
  server_ping_update();

  font_size font = usrs->ui_font_size;
#ifdef __ANDROID__
  if (font < FONT_SIZE_LARGE) font++;
#endif
  igPushFont(usr->imgui_data.regular_font[font],
             usr->imgui_data.regular_font[font]->LegacySize * usr->ui_scale);

  float margin_x = ctx->size[0] * 0.03f;
  float margin_y = ctx->size[1] * 0.025f;
  float bar_height = igGetFrameHeight() * 1.8f;
  float content_width = ctx->size[0] - margin_x * 2.0f;
  float content_height =
      ctx->size[1] - margin_y * 2.0f - bar_height - style->ItemSpacing.y;

  igSetCursorPosX(margin_x);
  igSetCursorPosY(margin_y);

#ifdef __ANDROID__
  igPushStyleVar_Vec2(
      ImGuiStyleVar_FramePadding,
      (ImVec2){style->FramePadding.x * 1.3f, style->FramePadding.y * 1.6f});
#endif

  if (igButton("Back", (ImVec2){ctx->size[0] * 0.10f, bar_height}))
    gdata->curr_screen = TITLE_SCREEN;
  igSameLine(0, -1);
  if (tab_button("Servers", selected_tab == 0, bar_height))
    selected_tab = 0;
  igSameLine(0, -1);
  if (tab_button("BattleDome servers", selected_tab == 1, bar_height))
    selected_tab = 1;
  igSameLine(0, -1);

  bool scanning = server_ping_in_progress();
  igBeginDisabled(scanning);
  if (igButton("Refresh", (ImVec2){0, bar_height})) server_ping_refresh();
  igEndDisabled();

#ifdef __ANDROID__
  igPopStyleVar(1);
#endif

  igSetCursorPosX(margin_x);
  igSetCursorPosY(margin_y + bar_height + style->ItemSpacing.y);
  igPushStyleVar_Float(ImGuiStyleVar_ScrollbarSize,
                       style->ScrollbarSize * 3.0f);
  igBeginChild_Str("##server_list_content",
                   (ImVec2){content_width, content_height}, ImGuiChildFlags_None,
                   ImGuiWindowFlags_None);

  if (scanning)
    igProgressBar(server_ping_progress(), (ImVec2){-1, 8.0f * usr->ui_scale},
                  NULL);
  igTextColored((ImVec4){1, 1, 1, 0.6f},
                "Servers: %d found    BattleDome: %d found",
                server_ping_found(false), server_ping_found(true));
  if (server_ping_from_cache() && !scanning)
    igTextColored((ImVec4){1, 1, 1, 0.45f},
                  "Saved results. Press Refresh to scan again.");
  igSeparatorText(selected_tab == 0 ? "Servers" : "BattleDome servers");
  draw_grid(env, selected_tab == 1);

  igEndChild();
  igPopStyleVar(1);
  igPopFont();
}

void ui_server_list_destroy(tenv* env) {}
