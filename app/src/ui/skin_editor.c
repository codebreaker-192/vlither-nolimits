#include "skin_editor.h"

#include <math.h>
#include <string.h>

#include "../game/antenna.h"
#include "../game/redraw.h"
#include "../game/saved_skins.h"
#include "../user.h"

static const vec4s MOUTH_UV = {0.875f, 0.714285714f, 0.125f, 0.142857143f};
static const vec4s EYE_UV = {0.0f, 0.857142857f, 0.125f, 0.142857143f};

#define CS_SEGMENTS 76
#define CS_HALF_VISIBLE 6
#define CS_MAX_SLOTS (NUM_DEFAULT_SKINS + MAX_SAVED_SKINS)

typedef struct cs_state {
  bool init;
  float scroll;
  float vel;
  float phase;
  bool dragging;
  bool moved;
  float last_y;
  double down_tm;
  float scales[CS_MAX_SLOTS];
  antenna_chain ants[NUM_DEFAULT_SKINS];
} cs_state;

static cs_state g_cs;
static bool g_custom_mode = false;

static int cs_total(void) {
  return NUM_DEFAULT_SKINS + saved_skins_count();
}

static int wrap_slot(int idx, int total) {
  if (total <= 0) return 0;
  int r = idx % total;
  return r < 0 ? r + total : r;
}

static void cs_sync_to_slot(int slot) {
  int total = cs_total();
  int sel = wrap_slot(slot, total);
  g_cs.init = true;
  g_cs.scroll = (float)sel;
  g_cs.vel = 0.0f;
  g_cs.dragging = false;
  g_cs.moved = false;
  for (int i = 0; i < CS_MAX_SLOTS; i++) {
    g_cs.scales[i] = (i == sel) ? 1.0f : 0.5f;
  }
  for (int i = 0; i < NUM_DEFAULT_SKINS; i++) {
    memset(&g_cs.ants[i], 0, sizeof(g_cs.ants[i]));
  }
}

static void draw_carousel_snake(tenv* env, int slot_idx, float center_x,
                                float cy, float base_unit, float cssc,
                                float phase) {
  tuser_data* usr = env->usr;
  game_data* gdata = &usr->gdata;
  user_settings* usrs = &usr->usrs;

  bool is_saved = slot_idx >= NUM_DEFAULT_SKINS;
  const saved_skin* sv =
      is_saved ? saved_skins_get(slot_idx - NUM_DEFAULT_SKINS) : NULL;
  int cv = is_saved ? 0 : slot_idx;
  int code_len = sv ? (int)strlen(sv->code) : 0;

  float worm_scale = 58.0f * base_unit * cssc;
  float seg_step = 10.0f * base_unit;
  float wave_amp = 15.0f * base_unit;
  float half_len = (float)CS_SEGMENTS * seg_step * 0.5f;

  float px[CS_SEGMENTS];
  float py[CS_SEGMENTS];
  for (int k = 0; k < CS_SEGMENTS; k++) {
    float x0 = center_x + half_len - (float)(CS_SEGMENTS - k) * seg_step;
    float y0 = cy + cosf(phase + (float)k * 0.25f) * wave_amp *
                        (0.8f + 0.2f * (1.0f - (float)k / (float)CS_SEGMENTS));
    px[k] = x0 + (center_x - x0) * (1.0f - cssc);
    py[k] = y0 + (cy - y0) * (1.0f - cssc);
  }

  float sh_sz = worm_scale * (68.0f / 48.0f);
  for (int k = 0; k < CS_SEGMENTS; k++) {
    bp_renderer_push(usr->r->bpr,
                     &(bp_instance){{px[k] - sh_sz * 0.5f, py[k] - sh_sz * 0.5f,
                                     sh_sz},
                                    gdata->SHADOW_UV,
                                    {0, 0, 0, 0.2f}});
  }

  if (is_saved && sv && code_len > 0) {
    for (int k = 0; k < CS_SEGMENTS; k++) {
      int src_idx = (CS_SEGMENTS - 1) - k;
      int cg_id = get_cg_id(gdata, sv->code[src_idx % code_len]);
      if (cg_id < 0) continue;
      bp_renderer_push(usr->r->bpr,
                       &(bp_instance){{px[k] - worm_scale * 0.5f,
                                       py[k] - worm_scale * 0.5f,
                                       worm_scale, PI},
                                      gdata->cg_uvs[cg_id],
                                      {1.0f, 1.0f, 1.0f, 1.0f}});
    }
  } else {
    int sk_len = gdata->default_skins[cv][0];
    for (int k = 0; k < CS_SEGMENTS; k++) {
      int src_idx = (CS_SEGMENTS - 1) - k;
      int cg_id = gdata->default_skins[cv][1 + (src_idx % sk_len)];
      if (cg_id < 0) continue;
      float we = gdata->worm_effect[src_idx % WORM_EFFECT_LEN];
      float csz = worm_scale;
      int hj = (CS_SEGMENTS - 1) - k;
      if (cv == 27 && hj < 4) csz *= 1.0f + (float)(4 - hj) * 0.06f;
      bp_renderer_push(usr->r->bpr,
                       &(bp_instance){{px[k] - csz * 0.5f, py[k] - csz * 0.5f,
                                       csz, PI},
                                      gdata->cg_uvs[cg_id],
                                      {we, we, we, 1.0f}});
    }
  }

  float hx = px[CS_SEGMENTS - 1];
  float hy = py[CS_SEGMENTS - 1];
  float ang = atan2f(hy - py[CS_SEGMENTS - 2], hx - px[CS_SEGMENTS - 2]);
  float ca = cosf(ang);
  float sa = sinf(ang);
  float ssc = worm_scale / 29.0f;

  if (!is_saved && antenna_skins[cv].bulb_w > 0) {
    const antenna_skin_data* ant = &antenna_skins[cv];
    antenna_step(&g_cs.ants[cv], hx, hy, ang, ssc, ant->jc, true,
                 phase * 23.0f);
    antenna_draw(usr->r->bpr, &g_cs.ants[cv], ant, 0, 0, 0, 0, 1.0f, ssc, 1.0f);
  }

  float ed = 6.0f * ssc;
  float esp = 6.0f * ssc;
  float er = 6.0f;
  default_skin_data* dfs = gdata->dfs + (is_saved ? 0 : (1 + cv));
  float pr = dfs->pr;
  bool slg = !is_saved && cv == 41;
  if (slg) {
    ed = 34.0f * ssc;
    esp = 14.0f * ssc;
    er = 8.0f;
    pr = 4.5f;
  }
  float iris_r = er * ssc;
  float pupil_r = pr * ssc;

  if (slg) {
    float m = ssc * 0.25f;
    float qw = 105.0f * m;
    float qh = 88.0f * m;
    for (int side = -1; side <= 1; side += 2) {
      float lx = 13.0f * ssc;
      float ly = side * (6.0f * ssc + 0.5f);
      float ox0 = hx + lx * ca - ly * sa;
      float oy0 = hy + lx * sa + ly * ca;
      float bang = ang + side * 0.4f;
      float ccx = ox0 + cosf(bang) * 24.5f * m;
      float ccy = oy0 + sinf(bang) * 24.5f * m;
      bp_renderer_push(
          usr->r->bpr,
          &(bp_instance){{ccx - qw * 0.5f, ccy - qh * 0.5f, qw, bang}, SEST_UV,
                         {1, 1, 1, 1}, {qw, qh, 0, 0}, 1.0f});
    }
  }

  bool jelly = !is_saved && cv == 40;
  bool one_eye = !is_saved && cv == 27;
  if (jelly) {
    float mouth_size = worm_scale * 0.72f;
    float mx = hx + 5.5f * ssc * ca;
    float my = hy + 5.5f * ssc * sa;
    bp_renderer_push(
        usr->r->bpr,
        &(bp_instance){{mx - mouth_size * 0.5f, my - mouth_size * 0.5f,
                        mouth_size, ang},
                       MOUTH_UV,
                       {1, 1, 1, 1},
                       {0, 0, 0, 0},
                       1.0f});
    float k = ssc * 0.25f;
    for (int side = -1; side <= 1; side += 2) {
      float lx = -2.5f * ssc;
      float ly = side * 7.0f * ssc;
      float cx = hx + lx * ca - ly * sa;
      float cy0 = hy + lx * sa + ly * ca;
      float esz = 48.0f * k;
      bp_renderer_push(
          usr->r->bpr,
          &(bp_instance){{cx - esz * 0.5f, cy0 - esz * 0.5f, esz, ang},
                         EYE_UV,
                         {1, 1, 1, 1},
                         {0, 0, 0, 0},
                         1.0f});
    }
  }

  if (one_eye) {
    draw_one_eye(usr->r->bpr, hx + 3.0f * ssc * ca, hy + 3.0f * ssc * sa,
                 hx + 3.15f * ssc * ca, hy + 3.15f * ssc * sa, ssc, 1.0f, 1.0f);
  } else if (!jelly) {
    for (int side = -1; side <= 1; side += 2) {
      float elx = ed;
      float ely = side * (esp + 0.5f);
      float ex = hx + elx * ca - ely * sa;
      float ey = hy + elx * sa + ely * ca;
      bp_renderer_push(usr->r->bpr,
                       &(bp_instance){{ex - iris_r, ey - iris_r, iris_r * 2},
                                      gdata->cg_uvs[BLANK_UV],
                                      {dfs->ec.r, dfs->ec.g, dfs->ec.b, 1}});
    }
    for (int side = -1; side <= 1; side += 2) {
      float plx = ed + 0.5f + 2.0f * ssc;
      float ply = side * esp;
      float px0 = hx + plx * ca - ply * sa;
      float py0 = hy + plx * sa + ply * ca;
      bp_renderer_push(usr->r->bpr,
                       &(bp_instance){{px0 - pupil_r, py0 - pupil_r,
                                       pupil_r * 2},
                                      gdata->cg_uvs[BLANK_UV],
                                      {dfs->ppc.r, dfs->ppc.g, dfs->ppc.b, 1}});
    }
  }

  uint8_t acc_id = (is_saved && sv && sv->accessory < NUM_ACCESSORIES)
                       ? sv->accessory
                       : usrs->accessory;
  if (acc_id < NUM_ACCESSORIES) {
    accessory_data* acc = gdata->accessories + acc_id;
    float alx = acc->of * ed;
    float m = worm_scale * 0.5f * acc->sc;
    float acx = hx + alx * ca;
    float acy = hy + alx * sa;
    bp_renderer_push(
        usr->r->bpr,
        &(bp_instance){{acx - m, acy - m, m * 2, ang},
                       acc->uv,
                       {1, 1, 1, 1},
                       {0, 0, 0, 0},
                       1.0f});
  }
}

void ui_skin_editor_init(tenv* env) {
  saved_skins_load();
  g_custom_mode = false;
  cs_sync_to_slot(env->usr->usrs.default_skin);
}

void ui_skin_editor_open(tenv* env) {
  user_settings* usrs = &env->usr->usrs;
  saved_skins_load();
  g_custom_mode = false;
  int target = usrs->default_skin;
  if (usrs->custom_skin && usrs->skin_code[0] != '\0') {
    int n = saved_skins_count();
    for (int i = 0; i < n; i++) {
      const saved_skin* sv = saved_skins_get(i);
      if (sv && strcmp(sv->code, usrs->skin_code) == 0) {
        target = NUM_DEFAULT_SKINS + i;
        break;
      }
    }
  }
  cs_sync_to_slot(target);
}

void ui_skin_editor(tenv* env) {
  tuser_data* usr = env->usr;
  tcontext* ctx = env->ctx;
  ImGuiStyle* style = igGetStyle();
  game_data* gdata = &usr->gdata;
  user_settings* usrs = &usr->usrs;

  igPushFont(usr->imgui_data.regular_font[usrs->ui_font_size],
             usr->imgui_data.regular_font[usrs->ui_font_size]->LegacySize);

  usr->r->global.bg_opacity = 0;
  usr->r->global.bd_opacity = 0;
  usr->r->global.minimap_opacity = 0;

  float frame_height = igGetFrameHeight();
  float scale = 48;
  float worm_scale = scale * 1.3f;
#ifdef __ANDROID__
  float max_w_col = (ctx->size[0] * 0.90f - style->ItemSpacing.x * 6) / 7.0f;
  float max_w_acc =
      (ctx->size[0] * 0.90f - style->ItemSpacing.x * 15) / 16.0f;
  float max_w_pyr =
      (ctx->size[0] * 0.90f - style->ItemSpacing.x * 2.5f * 13) / 14.0f;
  float max_w = GLM_MIN(GLM_MIN(max_w_col, max_w_acc), max_w_pyr);
  float fixed_h = style->ItemSpacing.y * 8 + frame_height * 3 + 2 * worm_scale;
  float bar_total = ctx->size[1] * 0.02f + frame_height * 2.0f + 8;
  float max_h = (ctx->size[1] * 0.95f - bar_total - fixed_h) / 5.0f;
  scale = GLM_MIN(GLM_MIN(max_w, max_h), 96.0f);
  if (scale < 48) scale = 48;
#endif

  float margin_x = ctx->size[0] * 0.04f;
  float margin_y = ctx->size[1] * 0.025f;
  float bar_h = frame_height * 2.6f;
  float bar_w = ctx->size[0] - margin_x * 2.0f;
  float bar_gap = style->ItemSpacing.x * 2.0f;
  float bar_top = ctx->size[1] - margin_y - bar_h;
  float bar_y = -1;

  if (!g_custom_mode) {
    int total = cs_total();
    if (!g_cs.init) cs_sync_to_slot(usrs->default_skin);

    float top_btn_h = frame_height * 2.0f;
    float top_btn_w = bar_w * 0.26f;
    float top_bar_bottom = margin_y + top_btn_h;
    float cs_bar_top = ctx->size[1] - margin_y - top_btn_h;

    int pre_slot = (int)floorf(g_cs.scroll + 0.5f);
    int pre_idx = wrap_slot(pre_slot, total);

    igSetCursorPosX(margin_x);
    igSetCursorPosY(margin_y);
    if (igButton("import \"ntlmod\" skins", (ImVec2){top_btn_w, top_btn_h})) {
      app_open_skin_import();
    }

    if (pre_idx >= NUM_DEFAULT_SKINS) {
      igSetCursorPosX(margin_x + bar_w - top_btn_w);
      igSetCursorPosY(margin_y);
      igPushStyleColor_Vec4(ImGuiCol_Button,
                            (ImVec4){0.62f, 0.18f, 0.18f, 1.0f});
      igPushStyleColor_Vec4(ImGuiCol_ButtonHovered,
                            (ImVec4){0.75f, 0.22f, 0.22f, 1.0f});
      igPushStyleColor_Vec4(ImGuiCol_ButtonActive,
                            (ImVec4){0.50f, 0.14f, 0.14f, 1.0f});
      if (igButton("Delete", (ImVec2){top_btn_w, top_btn_h})) {
        saved_skins_remove(pre_idx - NUM_DEFAULT_SKINS);
        int new_total = cs_total();
        int next_idx = pre_idx >= new_total ? new_total - 1 : pre_idx;
        cs_sync_to_slot(next_idx);
        total = new_total;
        pre_slot = (int)floorf(g_cs.scroll + 0.5f);
        pre_idx = wrap_slot(pre_slot, total);
      }
      igPopStyleColor(3);
    }

    float center_x = ctx->size[0] * 0.5f;
    float drag_y = top_bar_bottom + margin_y * 0.5f;
    float drag_h = cs_bar_top - margin_y * 0.5f - drag_y;
    if (drag_h < 10.0f) drag_h = 10.0f;
    float center_y = drag_y + drag_h * 0.5f;

    float spacing = drag_h * 0.19f;
    if (spacing < 90.0f) spacing = 90.0f;
    float base_unit = ctx->size[1] / 620.0f;
    if (base_unit < 0.85f) base_unit = 0.85f;
    if (base_unit > 2.0f) base_unit = 2.0f;

    igSetCursorPosX(margin_x);
    igSetCursorPosY(drag_y);
    igInvisibleButton("##skin_carousel_drag", (ImVec2){bar_w, drag_h},
                      ImGuiButtonFlags_None);
    bool area_hovered = igIsItemHovered(ImGuiHoveredFlags_None);
    bool area_active = igIsItemActive();
    ImGuiIO* io = igGetIO_Nil();

    if (area_active && !g_cs.dragging) {
      g_cs.dragging = true;
      g_cs.moved = false;
      g_cs.last_y = io->MousePos.y;
      g_cs.down_tm = glfwGetTime();
      g_cs.vel = 0.0f;
    } else if (!area_active && g_cs.dragging) {
      double dt = glfwGetTime() - g_cs.down_tm;
      g_cs.dragging = false;
      if (dt < 0.16 && fabsf(g_cs.vel) > 0.03f) {
        g_cs.vel = g_cs.vel > 0.0f ? 0.18f : -0.18f;
      } else if (!g_cs.moved) {
        float tap_off = (io->MousePos.y - center_y) / spacing;
        if (fabsf(tap_off) > 0.45f) {
          float delta = roundf(tap_off);
          g_cs.vel = delta * 0.16f;
        }
      }
    }

    if (g_cs.dragging) {
      float dy = io->MousePos.y - g_cs.last_y;
      g_cs.last_y = io->MousePos.y;
      if (fabsf(dy) > 2.0f) g_cs.moved = true;
      float dscroll = -dy / spacing;
      g_cs.scroll += dscroll;
      g_cs.vel = g_cs.vel * 0.5f + dscroll * 0.5f;
    } else {
      if (area_hovered && fabsf(io->MouseWheel) > 0.01f) {
        g_cs.vel -= io->MouseWheel * 0.18f;
      }
      g_cs.scroll += g_cs.vel;
      g_cs.vel *= 0.925f;
      float target = roundf(g_cs.scroll);
      g_cs.vel -= (g_cs.scroll - target) * 0.025f;
      if (fabsf(g_cs.vel) < 0.0005f && fabsf(g_cs.scroll - target) < 0.002f) {
        g_cs.scroll = target;
        g_cs.vel = 0.0f;
      }
    }

    g_cs.phase += 1.0f / 23.0f;
    int selected_slot = (int)floorf(g_cs.scroll + 0.5f);
    int selected_idx = wrap_slot(selected_slot, total);

    for (int i = 0; i < total && i < CS_MAX_SLOTS; i++) {
      float target_sc = (i == selected_idx) ? 1.0f : 0.5f;
      float rate = (i == selected_idx) ? 0.12f : 0.08f;
      g_cs.scales[i] += (target_sc - g_cs.scales[i]) * rate;
    }

    for (int d = CS_HALF_VISIBLE; d >= 0; d--) {
      for (int side = (d == 0 ? 0 : -1); side <= (d == 0 ? 0 : 1); side += 2) {
        int off = d == 0 ? 0 : side * d;
        int slot = selected_slot + off;
        int idx = wrap_slot(slot, total);
        float rel = (float)slot - g_cs.scroll;
        float cy = center_y + rel * spacing;
        if (cy < -spacing * 1.2f || cy > cs_bar_top + spacing * 1.2f) continue;
        draw_carousel_snake(env, idx, center_x, cy, base_unit,
                            g_cs.scales[idx], g_cs.phase + (float)slot * 0.6f);
      }
    }

    char idx_label[24];
    snprintf(idx_label, sizeof(idx_label), "%d / %d", selected_idx + 1, total);
    ImVec2 ts;
    igCalcTextSize(&ts, idx_label, NULL, false, -1);
    igSetCursorPosX(center_x - ts.x * 0.5f);
    igSetCursorPosY(margin_y + (top_btn_h - ts.y) * 0.5f);
    igTextColored((ImVec4){1, 1, 1, 0.75f}, "%s", idx_label);

    igSetCursorPosX(margin_x);
    igSetCursorPosY(cs_bar_top);
    if (igButton("\ue905 Custom", (ImVec2){top_btn_w, top_btn_h})) {
      if (selected_idx >= NUM_DEFAULT_SKINS) {
        const saved_skin* sv =
            saved_skins_get(selected_idx - NUM_DEFAULT_SKINS);
        if (sv) {
          strncpy(usrs->skin_code, sv->code, MAX_SKIN_CODE_LEN);
          usrs->skin_code[MAX_SKIN_CODE_LEN] = '\0';
          if (sv->accessory < NUM_ACCESSORIES)
            usrs->accessory = sv->accessory;
        }
      }
      g_custom_mode = true;
    }
    igSetCursorPosX(margin_x + bar_w - top_btn_w);
    igSetCursorPosY(cs_bar_top);
    if (igButton("OK", (ImVec2){top_btn_w, top_btn_h})) {
      if (selected_idx >= NUM_DEFAULT_SKINS) {
        const saved_skin* sv =
            saved_skins_get(selected_idx - NUM_DEFAULT_SKINS);
        if (sv) {
          usrs->custom_skin = true;
          strncpy(usrs->skin_code, sv->code, MAX_SKIN_CODE_LEN);
          usrs->skin_code[MAX_SKIN_CODE_LEN] = '\0';
          if (sv->accessory < NUM_ACCESSORIES)
            usrs->accessory = sv->accessory;
        }
      } else {
        usrs->custom_skin = false;
        usrs->default_skin = (uint8_t)selected_idx;
      }
      gdata->curr_screen = TITLE_SCREEN;
      save_user_settings(usrs);
    }
  } else {
    float btn_w = (bar_w - bar_gap * 3.0f) / 4.0f;
    vec2 tot_size = {style->ItemSpacing.x * 6 + 7 * scale,
                     style->ItemSpacing.y * 2 + 3 * scale};
    float worm_h = 2 * worm_scale + style->ItemSpacing.y;
    float acc_scale = scale * 1.15f;
    float pyramid_h = 3 * scale + 2 * style->ItemSpacing.y;
    float acc_h = (scale + style->ItemSpacing.y) + acc_scale;
    float input_pad_y = style->FramePadding.y * 3.0f;
    float input_h = igGetFontSize() + input_pad_y * 2.0f;
    float content_h = worm_h + pyramid_h + acc_h + input_h + bar_h;
    float gap = (ctx->size[1] - content_h) / 6.0f;
    if (gap < style->ItemSpacing.y) gap = style->ItemSpacing.y;

    float worm_top = gap;
    float base_y = worm_top + worm_h + gap;
    float input_y = base_y + pyramid_h + gap + acc_h + gap;
    bar_y = input_y + input_h + gap;

    float sk_w =
        worm_scale + (8 * (worm_scale / 48)) * ((MAX_SKIN_CODE_LEN / 2.0f) - 1);

    igSetCursorPosX(ctx->size[0] * 0.5 - sk_w * 0.5f);
    igSetCursorPosY(worm_top + worm_scale + style->ItemSpacing.y);

    for (int i = strlen(usrs->skin_code); i < MAX_SKIN_CODE_LEN + 1; i++)
      usrs->skin_code[i] = 0;

    for (int i = (MAX_SKIN_CODE_LEN / 2) - 1; i >= 0; i--) {
      bp_renderer_push(
          usr->r->bpr,
          &(bp_instance){{(igGetCursorPosX() + i * (8 * (worm_scale / 48))) -
                              10 * (worm_scale / 48),
                          igGetCursorPosY() - 10 * (worm_scale / 48),
                          68 * (worm_scale / 48)},
                         gdata->SHADOW_UV,
                         {0, 0, 0, 0.2f}});
    }

    int cbp = 0;
    for (int i = (MAX_SKIN_CODE_LEN / 2) - 1; i >= 0; i--) {
      int cg_id =
          get_cg_id(&usr->gdata, usrs->skin_code[MAX_SKIN_CODE_LEN - 1 - cbp]);
      if (cg_id != -1) {
        bp_renderer_push(
            usr->r->bpr,
            &(bp_instance){{igGetCursorPosX() + i * (8 * (worm_scale / 48)),
                            igGetCursorPosY(), worm_scale},
                           gdata->cg_uvs[cg_id],
                           {1, 1, 1, 1}});
      }
      cbp++;
    }

    igSetCursorPosX(ctx->size[0] * 0.5 - sk_w * 0.5f);
    igSetCursorPosY(worm_top);

    for (int i = 0; i < MAX_SKIN_CODE_LEN / 2; i++) {
      bp_renderer_push(
          usr->r->bpr,
          &(bp_instance){{(igGetCursorPosX() + i * (8 * (worm_scale / 48))) -
                              10 * (worm_scale / 48),
                          igGetCursorPosY() - 10 * (worm_scale / 48),
                          68 * (worm_scale / 48)},
                         gdata->SHADOW_UV,
                         {0, 0, 0, 0.2f}});
    }

    vec2 last_bp_pos = {0, 0};
    for (int i = 0; i < MAX_SKIN_CODE_LEN / 2; i++) {
      int cg_id =
          get_cg_id(&usr->gdata, usrs->skin_code[MAX_SKIN_CODE_LEN - 1 - cbp]);
      last_bp_pos[0] = igGetCursorPosX() + i * (8 * (worm_scale / 48));
      last_bp_pos[1] = igGetCursorPosY();
      if (cg_id != -1) {
        bp_renderer_push(usr->r->bpr,
                         &(bp_instance){{last_bp_pos[0], last_bp_pos[1],
                                         worm_scale, PI},
                                        gdata->cg_uvs[cg_id],
                                        {1, 1, 1, 1}});
      }
      cbp++;
    }

    float ssc = worm_scale / 29;
    float ed = 6 * ssc;
    float esp = 6 * ssc;
    float er = 6;
    default_skin_data* dfs = gdata->dfs;
    float pr = dfs->pr;
    float iris_r = er * ssc;
    float pupil_r = pr * ssc;

    float ex = ed;
    float ey = -esp - .5;
    bp_renderer_push(
        usr->r->bpr,
        &(bp_instance){{((last_bp_pos[0] + worm_scale / 2) + ex) - iris_r,
                        ((last_bp_pos[1] + worm_scale / 2) + ey) - iris_r,
                        iris_r * 2},
                       gdata->cg_uvs[BLANK_UV],
                       {dfs->ec.r, dfs->ec.g, dfs->ec.b, 1}});
    ey = esp + .5;
    bp_renderer_push(
        usr->r->bpr,
        &(bp_instance){{((last_bp_pos[0] + worm_scale / 2) + ex) - iris_r,
                        ((last_bp_pos[1] + worm_scale / 2) + ey) - iris_r,
                        iris_r * 2},
                       gdata->cg_uvs[BLANK_UV],
                       {dfs->ec.r, dfs->ec.g, dfs->ec.b, 1}});
    ex = ed + .5 + 2 * ssc;
    ey = -esp;
    bp_renderer_push(
        usr->r->bpr,
        &(bp_instance){
            {((last_bp_pos[0] + worm_scale / 2) + ex) - pupil_r,
             ((last_bp_pos[1] + worm_scale / 2) + ey) - pupil_r, pupil_r * 2},
            gdata->cg_uvs[BLANK_UV],
            {dfs->ppc.r, dfs->ppc.g, dfs->ppc.b, 1}});
    ey = esp;
    bp_renderer_push(
        usr->r->bpr,
        &(bp_instance){
            {((last_bp_pos[0] + worm_scale / 2) + ex) - pupil_r,
             ((last_bp_pos[1] + worm_scale / 2) + ey) - pupil_r, pupil_r * 2},
            gdata->cg_uvs[BLANK_UV],
            {dfs->ppc.r, dfs->ppc.g, dfs->ppc.b, 1}});

    if (usrs->accessory < NUM_ACCESSORIES) {
      accessory_data* acc = gdata->accessories + usrs->accessory;
      ex = acc->of * ed;
      ey = 0;
      float m = worm_scale * 0.5f * acc->sc;
      float acx = (ex + last_bp_pos[0] + worm_scale / 2);
      float acy = (ey + last_bp_pos[1] + worm_scale / 2);
      bp_renderer_push(
          usr->r->bpr,
          &(bp_instance){{acx - m, acy - m, m * 2, 0},
                         acc->uv,
                         {1, 1, 1, 1},
                         {0, 0, 0, 0},
                         1.0f});
    }

    float row_w_in = bar_w;
    float save_w = (bar_w - bar_gap * 3.0f) / 4.0f;
    float code_w = row_w_in - save_w - bar_gap;
    igSetCursorPosX(margin_x);
    igSetCursorPosY(input_y);
    igPushStyleVar_Vec2(ImGuiStyleVar_FramePadding,
                        (ImVec2){style->FramePadding.x * 1.2f,
                                 style->FramePadding.y * 3.0f});
    if (igButton(usrs->skin_code[0] ? usrs->skin_code : "Skin code",
                 (ImVec2){code_w, 0}))
      app_open_text_dialog(2, "Skin code", usrs->skin_code);
    igSameLine(0, bar_gap);
    igBeginDisabled(usrs->skin_code[0] == '\0');
    igPushStyleColor_Vec4(ImGuiCol_Button,
                          (ImVec4){0.297f, 0.265f, 0.484f, 1.0f});
    igPushStyleColor_Vec4(ImGuiCol_ButtonHovered,
                          (ImVec4){0.36f, 0.32f, 0.58f, 1.0f});
    igPushStyleColor_Vec4(ImGuiCol_ButtonActive,
                          (ImVec4){0.24f, 0.21f, 0.40f, 1.0f});
    if (igButton("Save", (ImVec2){save_w, 0})) {
      int added = saved_skins_add(usrs->skin_code, usrs->accessory);
      if (added >= 0) {
        g_custom_mode = false;
        cs_sync_to_slot(NUM_DEFAULT_SKINS + added);
      }
    }
    igPopStyleColor(3);
    igEndDisabled();
    igPopStyleVar(1);

    igSetCursorPosX(ctx->size[0] * 0.5 - tot_size[0] * 0.5f);
    igSetCursorPosY(base_y);
    float cy = igGetCursorPosY();
    int skin_code_len = strlen(usrs->skin_code);
    static const int color_rows[3] = {12, 14, 16};
    float step_x = scale + style->ItemSpacing.x * 2.5f;
    for (int i = 0; i < 3; i++) {
      int count = color_rows[i];
      float row_w = scale + (count - 1) * step_x;
      for (int j = 0; j < count; j++) {
        igSetCursorPosY(cy + style->ItemSpacing.y * i + scale * i);
        igSetCursorPosX(ctx->size[0] * 0.5f - row_w * 0.5f + j * step_x);
        float ncx = igGetCursorPosX();
        float ncy = igGetCursorPosY();
        bp_renderer_push(usr->r->bpr,
                         &(bp_instance){{ncx - scale * 0.25f,
                                         ncy - scale * 0.25f, scale * 1.5f},
                                        gdata->SHADOW_UV,
                                        {0, 0, 0, 0.2f}});
      }
    }

    int cg_id = 0;
    for (int i = 0; i < 3; i++) {
      int count = color_rows[i];
      float row_w = scale + (count - 1) * step_x;
      for (int j = 0; j < count; j++) {
        bool is_disabled =
            (cg_id == 36 || cg_id == 38 || cg_id == 40 || cg_id == 41 ||
             !(skin_code_len < MAX_SKIN_CODE_LEN));
        igSetCursorPosY(cy + style->ItemSpacing.y * i + scale * i);
        igSetCursorPosX(ctx->size[0] * 0.5f - row_w * 0.5f + j * step_x);
        float ncx = igGetCursorPosX();
        float ncy = igGetCursorPosY();
        bool ct = gdata->cg_colors_ct[cg_id];
        float a = 0.8f * (1.0f - 0.5f * is_disabled);
        igBeginDisabled(is_disabled);
        char label[2] = {gdata->ntl_cg_map[cg_id], 0};
        igPushStyleVar_Float(ImGuiStyleVar_FrameRounding, scale / 2);
        igPushStyleColor_Vec4(ImGuiCol_Text, (ImVec4){ct, ct, ct, 1});
        igPushStyleColor_Vec4(ImGuiCol_Button, (ImVec4){0, 0, 0, 0});
        igPushStyleColor_Vec4(ImGuiCol_Border, (ImVec4){0, 0, 0, 0});
        igPushStyleColor_Vec4(ImGuiCol_BorderShadow, (ImVec4){0, 0, 0, 0});
        igPushStyleColor_Vec4(ImGuiCol_ButtonHovered, (ImVec4){0, 0, 0, 0});
        igPushStyleColor_Vec4(ImGuiCol_ButtonActive, (ImVec4){0, 0, 0, 0});
        igPushID_Int(cg_id);
        bool pressed = igButton(label, (ImVec2){scale, scale});
        igPopID();
        igPopStyleVar(1);
        igPopStyleColor(6);
        igEndDisabled();
        if (pressed) {
          if (strlen(usrs->skin_code) < MAX_SKIN_CODE_LEN) {
            usrs->skin_code[strlen(usrs->skin_code)] = gdata->ntl_cg_map[cg_id];
          }
        }
        bool active = igIsItemActive();
        bool hovered = igIsItemHovered(ImGuiHoveredFlags_None);
        if (hovered) a = 1;
        if (active) a = 0.6f;
        bp_renderer_push(usr->r->bpr, &(bp_instance){{ncx, ncy, scale},
                                                     gdata->cg_uvs[cg_id],
                                                     {1, 1, 1, a}});
        cg_id++;
      }
    }

    float acc_row_w = 16 * acc_scale + 15 * style->ItemSpacing.x;
    float ax = ctx->size[0] * 0.5f - acc_row_w * 0.5f;
    float ay = base_y + (scale + style->ItemSpacing.y) * 3;
    int aid = 0;
    for (int i = 0; i < 2; i++) {
      for (int j = 0; j < 16; j++) {
        igSetCursorPosY(ay + style->ItemSpacing.y * i + acc_scale * i);
        igSetCursorPosX(ax + style->ItemSpacing.x * j + acc_scale * j);
        float ncx = igGetCursorPosX();
        float ncy = igGetCursorPosY();
        float a = 0.8f;
        char label[4] = {0};
        sprintf(label, "a%d", aid);
        igPushStyleVar_Float(ImGuiStyleVar_FrameRounding, acc_scale / 2);
        igPushStyleColor_Vec4(ImGuiCol_Button, (ImVec4){0, 0, 0, 0});
        igPushStyleColor_Vec4(ImGuiCol_Border, (ImVec4){0, 0, 0, 0});
        igPushStyleColor_Vec4(ImGuiCol_BorderShadow, (ImVec4){0, 0, 0, 0});
        igPushStyleColor_Vec4(ImGuiCol_ButtonHovered, (ImVec4){0, 0, 0, 0});
        igPushStyleColor_Vec4(ImGuiCol_ButtonActive, (ImVec4){0, 0, 0, 0});
        igPushID_Str(label);
        bool pressed = igButton("", (ImVec2){acc_scale, acc_scale});
        igPopID();
        igPopStyleVar(1);
        igPopStyleColor(5);
        if (pressed) {
          usrs->accessory = usrs->accessory == aid ? NO_ACCESSORY : aid;
        }
        bool active = igIsItemActive();
        bool hovered = igIsItemHovered(ImGuiHoveredFlags_None);
        if (hovered) a = 1;
        if (active) a = 0;
        if (usrs->accessory == aid) a = 1;
        bp_renderer_push(
            usr->r->bpr,
            &(bp_instance){{ncx, ncy, acc_scale},
                           gdata->accessories[aid].uv,
                           {1, 1, 1, a},
                           {0, 0, 0, 0},
                           1.0f});
        aid++;
      }
    }

    igSetCursorPosX(margin_x);
    igSetCursorPosY(bar_y >= 0 ? bar_y : bar_top);
    if (igButton("C", (ImVec2){btn_w, bar_h}) && strlen(usrs->skin_code) > 0)
      usrs->skin_code[strlen(usrs->skin_code) - 1] = 0;
    igSameLine(0, bar_gap);
    if (igButton("\ue9ac", (ImVec2){btn_w, bar_h})) usrs->skin_code[0] = 0;
    igSameLine(0, bar_gap);
    if (igButton("\uea40 Default", (ImVec2){btn_w, bar_h})) {
      g_custom_mode = false;
      cs_sync_to_slot(rand() % NUM_DEFAULT_SKINS);
    }
    igSameLine(0, bar_gap);
    if (igButton("OK", (ImVec2){btn_w, bar_h})) {
      usrs->custom_skin = usrs->skin_code[0] != 0;
      gdata->curr_screen = TITLE_SCREEN;
      save_user_settings(usrs);
    }
  }

  igPopFont();
}

void ui_skin_editor_destroy(tenv* env) {}
