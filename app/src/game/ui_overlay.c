#include "ui_overlay.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../network/ntl_team.h"
#include "../user.h"


static const char* team_clean_nick(const char* nick) {
  size_t nlen = strlen(nick);
  if (nlen >= 8) {
    bool all_alnum = true;
    for (int k = 0; k < 8; k++) {
      unsigned char ch = (unsigned char)nick[k];
      if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9'))) {
        all_alnum = false;
        break;
      }
    }
    if (all_alnum) return nick + 8;
  }
  return nick;
}

static ImVec4 team_palette_color(int slot, float alpha) {
  static const float rgb[12][3] = {
      {1.00f, 0.30f, 0.30f},
      {0.25f, 0.90f, 0.35f},
      {0.30f, 0.60f, 1.00f},
      {1.00f, 0.85f, 0.20f},
      {0.95f, 0.35f, 0.95f},
      {0.20f, 0.95f, 0.90f},
      {1.00f, 0.55f, 0.20f},
      {0.65f, 0.40f, 1.00f},
      {0.65f, 1.00f, 0.25f},
      {1.00f, 0.40f, 0.65f},
      {0.30f, 0.80f, 1.00f},
      {1.00f, 0.72f, 0.45f},
  };
  if (slot < 12) {
    return (ImVec4){rgb[slot][0], rgb[slot][1], rgb[slot][2], alpha};
  }
  float hue = fmodf((float)slot * 137.508f, 360.0f) / 60.0f;
  float c = 0.28f + 0.72f * (1.0f - fabsf(fmodf(hue, 2.0f) - 1.0f));
  switch ((int)hue) {
    case 0: return (ImVec4){1.0f, c, 0.28f, alpha};
    case 1: return (ImVec4){c, 1.0f, 0.28f, alpha};
    case 2: return (ImVec4){0.28f, 1.0f, c, alpha};
    case 3: return (ImVec4){0.28f, c, 1.0f, alpha};
    case 4: return (ImVec4){c, 0.28f, 1.0f, alpha};
    default: return (ImVec4){1.0f, 0.28f, c, alpha};
  }
}

static ImVec4 team_member_color(const ntl_team_member* team, int team_n,
                                int idx, const char* my_cid, float alpha) {
  size_t cid_len = strlen(my_cid);
  int slot = 0;
  for (int i = 0; i < idx; i++) {
    if (cid_len >= 8 && strncmp(team[i].nick, my_cid, cid_len) == 0) continue;
    if (strcmp(team[i].srv, team[idx].srv) != 0) continue;
    slot++;
  }
  return team_palette_color(slot, alpha);
}

void ui_overlay(tenv* env) {
  tuser_data* usr = env->usr;
  tcontext* ctx = env->ctx;
  game_data* gdata = &usr->gdata;
  user_settings* usrs = &usr->usrs;

  float mww2 = ctx->size[0] / 2.0f;
  float mhh2 = ctx->size[1] / 2.0f;

#ifdef __ANDROID__
  // Hotkeys run even while dead: Quit and Restart must stay reachable.
  touch_controls_draw_hotkeys(&usr->tcontrols, env);
  if (gdata->data.follow_view) {
    touch_controls_draw(&usr->tcontrols, env);
    touch_controls_draw_zoom(env);
    if (usr->tcontrols.edit_mode) {
      touch_controls_edit_draw(&usr->tcontrols, env);
    }
  }
#endif

  int snakes_len = tdarray_length(gdata->data.snakes);
  if (snakes_len) {
    snake* me = gdata->data.snakes + (snakes_len - 1);

    if (gdata->data.snake_id == me->id) {
      float a = me->alive_amt * (1 - me->dead_amt);
      int sct = me->sct + me->rsc;
      float hx = me->xx + me->fx;
      float hy = me->yy + me->fy;
      gdata->data.score = (int)floorf((gdata->data.fpsls[sct] +
                                       me->fam / gdata->data.fmlts[sct] - 1) *
                                          15 -
                                      5) /
                          1;

      if (usrs->hotkeys[HOTKEY_ASSIST].active) {
#ifdef __ANDROID__
        // Follow the steering direction, not the raw finger (the joystick
        // knob would otherwise pull the line away from where we aim).
        float aim_scale =
            usrs->control_mode == TOUCH_CONTROL_JOYSTICK ? 2.5f : 1.0f;
        float aim_x = usr->tcontrols.aim[0];
        float aim_y = usr->tcontrols.aim[1];
        if (usrs->control_mode == TOUCH_CONTROL_ARROW) {
          // The arrow sprite is drawn a fixed distance ahead of the aim
          // point; end the line at its center.
          float alen = sqrtf(aim_x * aim_x + aim_y * aim_y);
          if (alen > 1.0f) {
            float off = ctx->size[1] * 0.06f;
            aim_x += aim_x / alen * off;
            aim_y += aim_y / alen * off;
          }
        }
        ImVec2 pointer = {ctx->size[0] * 0.5f + aim_x * aim_scale,
                          ctx->size[1] * 0.5f + aim_y * aim_scale};
#else
        ImVec2 pointer = {env->ms->pos[0], env->ms->pos[1]};
#endif
        ImDrawList_AddLine(
            igGetWindowDrawList(),
            (ImVec2){mww2 + (hx - gdata->data.view_xx) * gdata->data.gsc,
                     mhh2 + (hy - gdata->data.view_yy) * gdata->data.gsc},
            pointer,
            igColorConvertFloat4ToU32(
                (ImVec4){usrs->laser_color[0], usrs->laser_color[1],
                         usrs->laser_color[2], usrs->laser_color[3] * a}),
            usrs->laser_thickness);
      }
    }
  }

  usr->r->global.minimap_opacity = 0;
  if (usrs->hotkeys[HOTKEY_HUD].active) {
    ImGuiStyle* style = igGetStyle();

    igPushFont(usr->imgui_data.mono_font[usrs->stats_font_size],
               usr->imgui_data.mono_font[usrs->stats_font_size]->LegacySize);
    float line_height = igGetCursorPosY();
    ImVec2 icon_sz;
    igCalcTextSize(&icon_sz, "\ue971", NULL, false, -1);
    ImVec2 char_sz;
    igCalcTextSize(&char_sz, "-", NULL, false, -1);
    line_height = igGetFrameHeight();

    float ping_norm =
        (gdata->data.ping_follow - GOOD_PING) / (BAD_PING - GOOD_PING);
    vec3 ping_col;
    glm_vec3_lerp((vec3){0.5f, 1, 0.5f}, (vec3){1, 0.5f, 0.5f}, ping_norm,
                  ping_col);

    char stat_nick[MAX_NICKNAME_LEN + 8];
    char stat_server[MAX_IPV4_LEN + 8];
    char stat_ping[32];
    char stat_fps[64];
    char stat_time[32];
    snprintf(stat_nick, sizeof(stat_nick), "\ue971 %s", usrs->nickname);
    snprintf(stat_server, sizeof(stat_server), "\ueaec %s", usrs->ipv4);
    snprintf(stat_ping, sizeof(stat_ping), "\ue91b %d ms", gdata->data.ping);
    snprintf(stat_fps, sizeof(stat_fps), "\ue99c %d FPS", gdata->data.fps);
    int tot_sec = (int)gdata->data.play_etm;
    snprintf(stat_time, sizeof(stat_time), "\ue952 %02d:%02d:%02d",
             tot_sec / 3600, (tot_sec % 3600) / 60, tot_sec % 60);

    const char* stats[5] = {stat_nick, stat_server, stat_ping, stat_fps,
                            stat_time};
    ImVec4 stat_colors[5] = {
        {1, 1, 1, 0.5f},
        {1, 1, 1, 0.5f},
        {ping_col[0], ping_col[1], ping_col[2], 0.85f},
        {1, 1, 1, 0.5f},
        {1, 1, 1, 0.7f}};

    // Horizontal row anchored at stats_pos (center x by default).
    igPushFont(usr->imgui_data.mono_font[usrs->stats_font_size],
               usr->imgui_data.mono_font[usrs->stats_font_size]->LegacySize *
                   usrs->hud.stats_scale);
    float stat_widths[5];
    float stats_total = style->ItemSpacing.x * 4;
    for (int i = 0; i < 5; i++) {
      ImVec2 stat_sz;
      igCalcTextSize(&stat_sz, stats[i], NULL, false, -1);
      stat_widths[i] = stat_sz.x;
      stats_total += stat_sz.x;
    }
    float stat_x = usrs->hud.stats_pos[0] * ctx->size[0] - stats_total * 0.5f;
    float stat_y = usrs->hud.stats_pos[1] * ctx->size[1];
    float stats_a = usrs->hud.stats_opacity;
    for (int i = 0; i < 5; i++) {
      igSetCursorPosX(stat_x);
      igSetCursorPosY(stat_y);
      ImVec4 c = stat_colors[i];
      c.w *= stats_a;
      igTextColored(c, "%s", stats[i]);
      stat_x += stat_widths[i] + style->ItemSpacing.x;
    }
    igPopFont();

    if (usrs->hotkeys[HOTKEY_MENU].active) {
      display_hotkeys(usr, (icon_sz.x - char_sz.x) * 0.5f,
                      usrs->stats_font_size);
    }

    float px = (((gdata->data.view_xx - gdata->data.grd) * 2) /
                ((gdata->data.flux_grd) * 2));
    float py = (((gdata->data.view_yy - gdata->data.grd) * 2) /
                ((gdata->data.flux_grd) * 2));
    int pang = (int)roundf(glm_deg(atan2f(-py, px)));
    if (pang < 0) pang += 360;
    int dst = (int)roundf(sqrtf(px * px + py * py) * 100.0f);

    // Kills / rank / score, centered at the top by default (movable).
    igPushFont(usr->imgui_data.mono_font[usrs->stats_font_size],
               usr->imgui_data.mono_font[usrs->stats_font_size]->LegacySize *
                   usrs->hud.krs_scale * 1.3f);
    char kill_text[24], rank_text[24], score_text[24];
    snprintf(kill_text, sizeof(kill_text), "%d", gdata->data.kills);
    snprintf(rank_text, sizeof(rank_text), "%d / %d", gdata->data.rank,
             gdata->data.slither_count);
    snprintf(score_text, sizeof(score_text), "%d", gdata->data.score);
    ImVec2 text_size;
    float row_width = style->ItemSpacing.x * 6;
    igCalcTextSize(&text_size, "\ueaeb", NULL, false, -1);
    row_width += text_size.x;
    igCalcTextSize(&text_size, kill_text, NULL, false, -1);
    row_width += text_size.x;
    igCalcTextSize(&text_size, "\ue9d9", NULL, false, -1);
    row_width += text_size.x;
    igCalcTextSize(&text_size, rank_text, NULL, false, -1);
    row_width += text_size.x;
    igCalcTextSize(&text_size, "\ue99e", NULL, false, -1);
    row_width += text_size.x;
    igCalcTextSize(&text_size, score_text, NULL, false, -1);
    row_width += text_size.x;

    float krs_x = usrs->hud.krs_pos[0] * ctx->size[0] - row_width * 0.5f;
    float krs_y = usrs->hud.krs_pos[1] * ctx->size[1];
    igSetCursorPosX(krs_x);
    igSetCursorPosY(krs_y);

    float krs_a = usrs->hud.krs_opacity;
    igTextColored((ImVec4){1, 1, 1, 0.3f * krs_a}, "\ueaeb");
    igSameLine(0, -1);
    igTextColored((ImVec4){1, 1, 1, 0.7f * krs_a}, "%d", gdata->data.kills);

    igSameLine(0, style->ItemSpacing.x * 2);
    igTextColored((ImVec4){1, 1, 1, 0.3f * krs_a}, "\ue9d9");
    igSameLine(0, -1);
    igTextColored((ImVec4){1, 1, 1, 0.7f * krs_a}, "%d", gdata->data.rank);
    igSameLine(0, 0);
    igTextColored((ImVec4){1, 1, 1, 0.5f * krs_a}, " / %d",
                  gdata->data.slither_count);

    igSameLine(0, style->ItemSpacing.x * 2);
    igTextColored((ImVec4){1, 1, 1, 0.3f * krs_a}, "\ue99e");
    igSameLine(0, -1);
    igPushFont(
        usr->imgui_data.mono_font_bold[usrs->stats_font_size],
        usr->imgui_data.mono_font_bold[usrs->stats_font_size]->LegacySize *
            usrs->hud.krs_scale * 1.3f);
    igTextColored((ImVec4){1, 1, 1, 0.7f * krs_a}, "%d", gdata->data.score);
    igPopFont();
    igPopFont();  // KRS scale

    igPopFont();

    if (gdata->data.gotlb) {
      float lb_font_px =
          usr->imgui_data.mono_font[usrs->lb_font_size]->LegacySize * 1.25f *
          usrs->hud.lb_scale;
      float lb_bold_px =
          usr->imgui_data.mono_font_bold[usrs->lb_font_size]->LegacySize *
          1.25f * usrs->hud.lb_scale;
      igPushFont(usr->imgui_data.mono_font[usrs->lb_font_size], lb_font_px);
      ImVec2 psize;
      igCalcTextSize(&psize, "10.", NULL, false, -1);

      ImVec2 nksize;
      char tmp[MAX_NICKNAME_LEN + 1] = {0};
      memset(tmp, (int)'a', MAX_NICKNAME_LEN);
      igCalcTextSize(&nksize, tmp, NULL, false, -1);
      nksize.x *= 1.25f;

      ImVec2 scsize;
      igCalcTextSize(&scsize, "999999", NULL, false, -1);
      igPopFont();

      float tb_width =
          psize.x + nksize.x + scsize.x + (style->CellPadding.x * 2 * 3);
      (void)tb_width;
      igSetCursorPosX(usrs->hud.lb_pos[0] * ctx->size[0]);
      igSetCursorPosY(usrs->hud.lb_pos[1] * ctx->size[1]);

      if (igBeginTable("leaderboard_table", 3, ImGuiTableFlags_NoHostExtendX,
                       (ImVec2){}, 0)) {
        igTableSetupColumn("##position", ImGuiTableColumnFlags_WidthFixed,
                           psize.x, 0);
        igTableSetupColumn("##nickname", ImGuiTableColumnFlags_WidthFixed,
                           nksize.x, 0);
        igTableSetupColumn("##score", ImGuiTableColumnFlags_WidthFixed,
                           scsize.x, 0);

        for (int row = 0; row < NUM_LEADERBOARD_ENTRIES; row++) {
          bool is_my_snake = gdata->data.lb_pos == (row + 1);
          vec3s* scolor = gdata->cg_colors + gdata->data.lb.entries[row].cv;
          vec3 tcolor;
          glm_vec3_lerp((float*)scolor, (vec3){1, 1, 1}, 0.4f, tcolor);
          ImVec4 itcolor = {tcolor[0], tcolor[1], tcolor[2], 1};
          if (is_my_snake) {
            igPushFont(usr->imgui_data.mono_font_bold[usrs->lb_font_size],
                       lb_bold_px);
          } else {
            igPushFont(usr->imgui_data.mono_font[usrs->lb_font_size],
                       lb_font_px);
            itcolor.w = 0.6f;  // .7f * (.3f + .7f * (1 - (1 + row) / 10.0f));
          }
          itcolor.w *= usrs->hud.lb_opacity;

          igTableNextRow(ImGuiTableRowFlags_None, 0);
          igTableSetColumnIndex(0);
          igTextColored((ImVec4){1, 1, 1, itcolor.w}, "%2d.", row + 1);
          igTableSetColumnIndex(1);
          igTextColored(itcolor, "%s", gdata->data.lb.entries[row].nickname);
          igTableSetColumnIndex(2);
          igTextColored(itcolor, "%d", gdata->data.lb.entries[row].score);

          igPopFont();
        }
        igEndTable();
      }
    }

    if (usrs->ntl_team_enabled) {
      ntl_team_member team[NTL_TEAM_MAX];
      int team_n = ntl_team_get_members(team, NTL_TEAM_MAX);
      if (team_n > 0) {
        float tl_font_px =
            usr->imgui_data.mono_font[usrs->lb_font_size]->LegacySize * 1.05f *
            usrs->team_list_scale;
        igPushFont(usr->imgui_data.mono_font[usrs->lb_font_size], tl_font_px);
        float tl_x = usrs->team_list_pos[0] * ctx->size[0];
        float tl_y = usrs->team_list_pos[1] * ctx->size[1];
        float op = usrs->team_list_opacity;
        float lh = igGetTextLineHeight();
        float line_step = lh * 1.15f;
        float y = tl_y;
        ImDrawList* dl = igGetWindowDrawList();

        size_t cid_len = strlen(usrs->ntl_client_id);
        for (int i = 0; i < team_n; i++) {
          const ntl_team_member* m = &team[i];
          if (usrs->ipv4[0] == '\0' || strcmp(m->srv, usrs->ipv4) != 0)
            continue;
          bool is_me = (cid_len >= 8 &&
                        strncmp(m->nick, usrs->ntl_client_id, cid_len) == 0);
          const char* display_nick = team_clean_nick(m->nick);

          ImVec4 col = is_me ? (ImVec4){0.45f, 0.85f, 1.0f, op}
                             : (ImVec4){1.0f, 1.0f, 1.0f, 0.85f * op};
          float dot_r = lh * 0.22f;
          ImVec4 dot_v = is_me
                             ? (ImVec4){1.0f, 1.0f, 1.0f, op}
                             : team_member_color(team, team_n, i,
                                                 usrs->ntl_client_id, op);
          ImDrawList_AddCircleFilled(
              dl, (ImVec2){tl_x + dot_r + 1.0f, y + lh * 0.5f}, dot_r,
              igGetColorU32_Vec4(dot_v), 10);

          igSetCursorPosX(tl_x + dot_r * 2.0f + 6.0f);
          igSetCursorPosY(y);
          igTextColored(col, "%s", display_nick);
          y += line_step;

          if (m->dt[0] != '\0') {
            igSetCursorPosX(tl_x + dot_r * 2.0f + 14.0f);
            igSetCursorPosY(y);
            igTextColored(col, "%s", m->dt);
            y += line_step;
          }
        }
        igPopFont();
      }

      static bool hud_chat_open = true;
      ntl_team_chat_msg msgs[NTL_CHAT_MAX];
      int msg_n = ntl_team_get_chat(msgs, NTL_CHAT_MAX);
      int show_n = (hud_chat_open && msg_n > 0) ? (msg_n > 6 ? 6 : msg_n) : 0;
      float tc_font_px =
          usr->imgui_data.mono_font[usrs->lb_font_size]->LegacySize * 1.15f *
          usrs->team_chat_scale;
      igPushFont(usr->imgui_data.mono_font[usrs->lb_font_size], tc_font_px);
      float tc_x = usrs->team_chat_pos[0] * ctx->size[0];
      float tc_y = usrs->team_chat_pos[1] * ctx->size[1];
      float tc_op = usrs->team_chat_opacity;
      float state_op = hud_chat_open ? tc_op : (tc_op * 0.40f);
      float lh = igGetTextLineHeight();
      float isz = lh * 1.25f;
      float tc_step = lh * 1.18f;

      ImDrawList* cdl = igGetWindowDrawList();
      ImVec2 tsz;
      igCalcTextSize(&tsz, "Team Chat", NULL, false, -1);
      igSetCursorPosX(tc_x);
      igSetCursorPosY(tc_y);
      ImVec2 tpos;
      igGetCursorScreenPos(&tpos);
      bool tc_editing = false;
#ifdef __ANDROID__
      tc_editing = usr->tcontrols.edit_mode;
#endif
      if (!tc_editing &&
          igInvisibleButton("##hud_chat_toggle",
                            (ImVec2){tsz.x + 4.0f, isz + 4.0f},
                            ImGuiButtonFlags_None)) {
        hud_chat_open = !hud_chat_open;
      } else if (tc_editing) {
        igDummy((ImVec2){tsz.x + 4.0f, isz + 4.0f});
      }
      ImDrawList_AddText_Vec2(
          cdl, (ImVec2){tpos.x, tpos.y + (isz - tsz.y) * 0.5f},
          igGetColorU32_Vec4((ImVec4){1.0f, 1.0f, 1.0f, 0.90f * state_op}),
          "Team Chat", NULL);

      igSameLine(0, 10.0f);
      ImVec2 ipos;
      igGetCursorScreenPos(&ipos);
      bool ihov = false;
      if (!tc_editing) {
        if (igInvisibleButton("##hud_chat_compose",
                              (ImVec2){isz + 8.0f, isz + 6.0f},
                              ImGuiButtonFlags_None)) {
          app_open_text_dialog(5, "Team Chat", "");
        }
        ihov = igIsItemHovered(ImGuiHoveredFlags_None);
      } else {
        igDummy((ImVec2){isz + 8.0f, isz + 6.0f});
      }
      ImU32 icol = igGetColorU32_Vec4(
          ihov ? (ImVec4){0.45f, 0.85f, 1.0f, tc_op}
               : (ImVec4){1.0f, 1.0f, 1.0f, 0.85f * state_op});
      ImDrawList_AddRect(cdl, (ImVec2){ipos.x + 1.0f, ipos.y + 2.0f},
                         (ImVec2){ipos.x + isz + 2.0f, ipos.y + isz - 2.0f},
                         icol, 4.0f, ImDrawFlags_None, 2.0f);
      ImDrawList_AddLine(
          cdl, (ImVec2){ipos.x + 6.0f, ipos.y + isz - 2.0f},
          (ImVec2){ipos.x + 3.0f, ipos.y + isz + 5.0f}, icol, 2.0f);
      ImDrawList_AddLine(
          cdl, (ImVec2){ipos.x + 3.0f, ipos.y + isz + 5.0f},
          (ImVec2){ipos.x + 12.0f, ipos.y + isz - 2.0f}, icol, 2.0f);

      int start = msg_n - show_n;
      for (int i = 0; i < show_n; i++) {
        const ntl_team_chat_msg* cm = &msgs[start + i];
        ImVec4 col = cm->is_me
                         ? (ImVec4){0.45f, 0.85f, 1.0f, tc_op}
                         : (ImVec4){1.0f, 1.0f, 1.0f, 0.85f * tc_op};
        igSetCursorPosX(tc_x);
        igSetCursorPosY(tc_y + isz + 6.0f + tc_step * (float)i);
        if (cm->sender[0] != '\0') {
          igTextColored(col, "%s: %s", cm->sender, cm->text);
        } else {
          igTextColored(col, "%s", cm->text);
        }
      }
      igPopFont();
    }

    usr->r->global.minimap_circ[2] =
        usrs->minimap_size * usrs->hud.minimap_scale;
    usr->r->global.minimap_circ[0] = usrs->hud.minimap_pos[0] * ctx->size[0];
    usr->r->global.minimap_circ[1] = usrs->hud.minimap_pos[1] * ctx->size[1];
    usr->r->global.minimap_opacity = usrs->hud.minimap_opacity;

    // Clear "you are here" marker on top of the minimap. The shader already
    // draws one, but it is only a few pixels wide.
    if (gdata->data.flux_grd > 1.0f) {
      float nx = 0.5f + 0.45f * (gdata->data.view_xx - gdata->data.grd) /
                              gdata->data.flux_grd;
      float ny = 0.5f + 0.45f * (gdata->data.view_yy - gdata->data.grd) /
                              gdata->data.flux_grd;
      if (nx >= 0.0f && nx <= 1.0f && ny >= 0.0f && ny <= 1.0f) {
        ImVec2 marker = {usr->r->global.minimap_circ[0] +
                             nx * usr->r->global.minimap_circ[2],
                         usr->r->global.minimap_circ[1] +
                             ny * usr->r->global.minimap_circ[2]};
        ImDrawList* dl = igGetWindowDrawList();
        ImDrawList_AddCircleFilled(
            dl, marker, 9.0f,
            igColorConvertFloat4ToU32((ImVec4){0, 0, 0, 0.85f}), 24);
        ImDrawList_AddCircleFilled(
            dl, marker, 6.5f,
            igColorConvertFloat4ToU32((ImVec4){1, 1, 1, 1}), 24);
      }

      if (usrs->ntl_team_enabled) {
        static struct {
          char nick[64];
          float sx;
          float sy;
          bool valid;
        } smooth[NTL_TEAM_MAX];
        ntl_team_member team[NTL_TEAM_MAX];
        int team_n = ntl_team_get_members(team, NTL_TEAM_MAX);
        size_t cid_len = strlen(usrs->ntl_client_id);
        int snakes_n = tdarray_length(gdata->data.snakes);
        ImDrawList* dl = igGetWindowDrawList();
        for (int i = 0; i < team_n; i++) {
          const ntl_team_member* m = &team[i];
          if (cid_len >= 8 && strncmp(m->nick, usrs->ntl_client_id, cid_len) == 0)
            continue;
          if (strcmp(m->srv, usrs->ipv4) != 0) continue;
          float tx = m->x;
          float ty = m->y;
          bool live = false;
          if (m->sid >= 0) {
            for (int s = snakes_n - 1; s >= 0; s--) {
              if (gdata->data.snakes[s].ntl_id == m->sid &&
                  gdata->data.snakes[s].id != gdata->data.snake_id) {
                tx = gdata->data.snakes[s].xx;
                ty = gdata->data.snakes[s].yy;
                live = true;
                break;
              }
            }
          }
          if (tx <= 0.0f && ty <= 0.0f) continue;
          int slot = -1;
          for (int k = 0; k < NTL_TEAM_MAX; k++) {
            if (smooth[k].valid && strcmp(smooth[k].nick, m->nick) == 0) {
              slot = k;
              break;
            }
            if (slot < 0 && !smooth[k].valid) slot = k;
          }
          float px = tx;
          float py = ty;
          if (slot >= 0) {
            if (!smooth[slot].valid ||
                strcmp(smooth[slot].nick, m->nick) != 0 || live ||
                fabsf(tx - smooth[slot].sx) > 6000.0f ||
                fabsf(ty - smooth[slot].sy) > 6000.0f) {
              snprintf(smooth[slot].nick, sizeof(smooth[slot].nick), "%s",
                       m->nick);
              smooth[slot].sx = tx;
              smooth[slot].sy = ty;
              smooth[slot].valid = true;
            } else {
              float alpha = 0.14f;
              smooth[slot].sx += (tx - smooth[slot].sx) * alpha;
              smooth[slot].sy += (ty - smooth[slot].sy) * alpha;
            }
            px = smooth[slot].sx;
            py = smooth[slot].sy;
          }
          float tnx = 0.5f + 0.45f * (px - gdata->data.grd) /
                                  gdata->data.flux_grd;
          float tny = 0.5f + 0.45f * (py - gdata->data.grd) /
                                  gdata->data.flux_grd;
          if (tnx < 0.0f || tnx > 1.0f || tny < 0.0f || tny > 1.0f) continue;
          ImVec2 tpos = {usr->r->global.minimap_circ[0] +
                             tnx * usr->r->global.minimap_circ[2],
                         usr->r->global.minimap_circ[1] +
                             tny * usr->r->global.minimap_circ[2]};
          ImVec4 col =
              team_member_color(team, team_n, i, usrs->ntl_client_id, 1.0f);
          ImDrawList_AddCircleFilled(
              dl, tpos, 8.0f,
              igColorConvertFloat4ToU32((ImVec4){0, 0, 0, 0.85f}), 20);
          ImDrawList_AddCircleFilled(
              dl, tpos, 5.5f, igColorConvertFloat4ToU32(col), 20);
        }
      }
    }



    igPushFont(usr->imgui_data.mono_font[usrs->stats_font_size],
               usr->imgui_data.mono_font[usrs->stats_font_size]->LegacySize);
    ImVec2 lctxtsz;
    igCalcTextSize(&lctxtsz, "--360° 100%", NULL, false, -1);

    igSetCursorPosX(usr->r->global.minimap_circ[0] +
                    usr->r->global.minimap_circ[2] * 0.5f - lctxtsz.x * 0.5f);
    igSetCursorPosY(usr->r->global.minimap_circ[1] +
                    usr->r->global.minimap_circ[2] + style->ItemSpacing.y);

    igTextColored((ImVec4){1, 1, 1, 0.3f}, "\ue947");
    igSameLine(0, -1);
    igTextColored((ImVec4){1, 1, 1, 0.7f}, "%d° %d%%", pang, dst);
    igPopFont();

    // In-game diagnostics graph (bottom-left), like the browser client.
  }

}