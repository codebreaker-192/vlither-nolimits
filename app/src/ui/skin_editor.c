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
#define CS_BLACK_CG_ID 40

typedef enum sk_screen {
  SK_SCREEN_CAROUSEL = 0,
  SK_SCREEN_COSMETICS = 1,
  SK_SCREEN_BUILD = 2,
} sk_screen;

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
static sk_screen g_sk_screen = SK_SCREEN_CAROUSEL;
static char g_code_backup[MAX_SKIN_CODE_LEN + 1];
static uint8_t g_preview_accessory = NO_ACCESSORY;

static int cs_total(void) {
  return NUM_DEFAULT_SKINS + saved_skins_count();
}

static int wrap_slot(int idx, int total) {
  if (total <= 0) return 0;
  int r = idx % total;
  return r < 0 ? r + total : r;
}

static int cs_selected_idx(void) {
  return wrap_slot((int)floorf(g_cs.scroll + 0.5f), cs_total());
}

static float cs_base_unit(float screen_h) {
  float base_unit = screen_h / 620.0f;
  if (base_unit < 0.85f) base_unit = 0.85f;
  if (base_unit > 2.0f) base_unit = 2.0f;
  return base_unit;
}

static float cs_preview_step(float base_unit, float bar_w) {
  float seg_step = 10.0f * base_unit;
  float max_span = bar_w * 0.82f;
  if ((float)CS_SEGMENTS * seg_step > max_span)
    seg_step = max_span / (float)CS_SEGMENTS;
  return seg_step;
}

static uint8_t resolve_skin_accessory(const user_settings* usrs, int slot_idx) {
  if (slot_idx >= NUM_DEFAULT_SKINS) {
    const saved_skin* sv = saved_skins_get(slot_idx - NUM_DEFAULT_SKINS);
    if (sv) {
      return sv->accessory < NUM_ACCESSORIES ? sv->accessory : NO_ACCESSORY;
    }
  }
  return usrs->accessory < NUM_ACCESSORIES ? usrs->accessory : NO_ACCESSORY;
}

static void set_skin_accessory(user_settings* usrs, int slot_idx,
                               uint8_t accessory) {
  uint8_t acc = accessory < NUM_ACCESSORIES ? accessory : NO_ACCESSORY;
  if (slot_idx >= NUM_DEFAULT_SKINS) {
    saved_skins_set_accessory(slot_idx - NUM_DEFAULT_SKINS, acc);
  } else {
    usrs->accessory = acc;
  }
}

static void backup_skin_code(const user_settings* usrs) {
  strncpy(g_code_backup, usrs->skin_code, MAX_SKIN_CODE_LEN);
  g_code_backup[MAX_SKIN_CODE_LEN] = '\0';
}

static void restore_skin_code(user_settings* usrs) {
  strncpy(usrs->skin_code, g_code_backup, MAX_SKIN_CODE_LEN);
  usrs->skin_code[MAX_SKIN_CODE_LEN] = '\0';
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

static float draw_snake_preview(tenv* env, int slot_idx,
                                const char* custom_code, bool black_if_empty,
                                uint8_t acc_id, float center_x, float cy,
                                float worm_scale, float seg_step,
                                float wave_amp, float cssc, float phase) {
  tuser_data* usr = env->usr;
  game_data* gdata = &usr->gdata;

  bool use_custom = custom_code != NULL;
  bool is_saved = !use_custom && slot_idx >= NUM_DEFAULT_SKINS;
  const saved_skin* sv =
      is_saved ? saved_skins_get(slot_idx - NUM_DEFAULT_SKINS) : NULL;
  const char* code = use_custom ? custom_code : (sv ? sv->code : NULL);
  int code_len = code ? (int)strlen(code) : 0;
  bool is_default = !use_custom && !is_saved;
  int cv = is_default ? slot_idx : 0;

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

  if (code != NULL) {
    if (code_len > 0) {
      for (int k = 0; k < CS_SEGMENTS; k++) {
        int src_idx = (CS_SEGMENTS - 1) - k;
        int cg_id = get_cg_id(gdata, code[src_idx % code_len]);
        if (cg_id < 0) continue;
        bp_renderer_push(usr->r->bpr,
                         &(bp_instance){{px[k] - worm_scale * 0.5f,
                                         py[k] - worm_scale * 0.5f,
                                         worm_scale, PI},
                                        gdata->cg_uvs[cg_id],
                                        {1.0f, 1.0f, 1.0f, 1.0f}});
      }
    } else if (black_if_empty) {
      // Group 40 is disabled in get_cg_id() (NTL_CG_MAP[40] == '*'); render
      // black preview using cg_uvs[40] (white cell) tinted black.
      for (int k = 0; k < CS_SEGMENTS; k++) {
        bp_renderer_push(usr->r->bpr,
                         &(bp_instance){{px[k] - worm_scale * 0.5f,
                                         py[k] - worm_scale * 0.5f,
                                         worm_scale, PI},
                                        gdata->cg_uvs[CS_BLACK_CG_ID],
                                        {0.0f, 0.0f, 0.0f, 1.0f}});
      }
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

  if (is_default && antenna_skins[cv].bulb_w > 0) {
    const antenna_skin_data* ant = &antenna_skins[cv];
    antenna_step(&g_cs.ants[cv], hx, hy, ang, ssc, ant->jc, true,
                 phase * 23.0f);
    antenna_draw(usr->r->bpr, &g_cs.ants[cv], ant, 0, 0, 0, 0, 1.0f, ssc, 1.0f);
  }

  float ed = 6.0f * ssc;
  float esp = 6.0f * ssc;
  float er = 6.0f;
  default_skin_data* dfs = gdata->dfs + (is_default ? (1 + cv) : 0);
  float pr = dfs->pr;
  bool slg = is_default && cv == 41;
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

  bool jelly = is_default && cv == 40;
  bool one_eye = is_default && cv == 27;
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

  if (acc_id < NUM_ACCESSORIES) {
    accessory_data* acc = gdata->accessories + acc_id;
    float alx = ed + (acc->of - 1.0f) * 6.0f * ssc;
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
  return ang;
}

static void draw_carousel_screen(tenv* env, float margin_x, float margin_y,
                                 float bar_w, float bar_gap,
                                 float frame_height) {
  tuser_data* usr = env->usr;
  tcontext* ctx = env->ctx;
  game_data* gdata = &usr->gdata;
  user_settings* usrs = &usr->usrs;

  int total = cs_total();
  if (!g_cs.init) cs_sync_to_slot(usrs->default_skin);

  float top_btn_h = frame_height * 2.0f;
  float top_btn_w = bar_w * 0.26f;
  float top_bar_bottom = margin_y + top_btn_h;
  float cs_bar_top = ctx->size[1] - margin_y - top_btn_h;

  int pre_idx = cs_selected_idx();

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
  float base_unit = cs_base_unit(ctx->size[1]);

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
      float cssc = g_cs.scales[idx];
      draw_snake_preview(env, idx, NULL, false,
                         resolve_skin_accessory(usrs, idx), center_x, cy,
                         58.0f * base_unit * cssc, 10.0f * base_unit,
                         15.0f * base_unit, cssc,
                         g_cs.phase + (float)slot * 0.6f);
    }
  }

  char idx_label[24];
  snprintf(idx_label, sizeof(idx_label), "%d / %d", selected_idx + 1, total);
  ImVec2 ts;
  igCalcTextSize(&ts, idx_label, NULL, false, -1);
  igSetCursorPosX(center_x - ts.x * 0.5f);
  igSetCursorPosY(margin_y + (top_btn_h - ts.y) * 0.5f);
  igTextColored((ImVec4){1, 1, 1, 0.75f}, "%s", idx_label);

  float ok_btn_w = bar_w * 0.22f;
  float action_btn_w = (bar_w - ok_btn_w - bar_gap * 2.0f) * 0.5f;

  igSetCursorPosX(margin_x);
  igSetCursorPosY(cs_bar_top);
  if (igButton("Select cosmetics", (ImVec2){action_btn_w, top_btn_h})) {
    g_sk_screen = SK_SCREEN_COSMETICS;
  }
  igSameLine(0, bar_gap);
  if (igButton("Build a slither", (ImVec2){action_btn_w, top_btn_h})) {
    backup_skin_code(usrs);
    usrs->skin_code[0] = '\0';
    g_preview_accessory = resolve_skin_accessory(usrs, selected_idx);
    g_sk_screen = SK_SCREEN_BUILD;
  }
  igSameLine(0, bar_gap);
  if (igButton("OK", (ImVec2){ok_btn_w, top_btn_h})) {
    if (selected_idx >= NUM_DEFAULT_SKINS) {
      const saved_skin* sv = saved_skins_get(selected_idx - NUM_DEFAULT_SKINS);
      if (sv) {
        usrs->custom_skin = true;
        strncpy(usrs->skin_code, sv->code, MAX_SKIN_CODE_LEN);
        usrs->skin_code[MAX_SKIN_CODE_LEN] = '\0';
        usrs->accessory =
            sv->accessory < NUM_ACCESSORIES ? sv->accessory : NO_ACCESSORY;
      }
    } else {
      usrs->custom_skin = false;
      usrs->default_skin = (uint8_t)selected_idx;
    }
    gdata->curr_screen = TITLE_SCREEN;
    save_user_settings(usrs);
  }
}

static void draw_cosmetics_screen(tenv* env, float margin_x, float margin_y,
                                  float bar_w, float bar_gap, float bar_h,
                                  float scale, float worm_scale) {
  tuser_data* usr = env->usr;
  tcontext* ctx = env->ctx;
  ImGuiStyle* style = igGetStyle();
  game_data* gdata = &usr->gdata;
  user_settings* usrs = &usr->usrs;

  int selected_idx = cs_selected_idx();
  uint8_t current_acc = resolve_skin_accessory(usrs, selected_idx);

  const int acc_rows = 4;
  const int acc_cols = 8;
  float worm_h = worm_scale * 1.6f;
  float acc_gap_x = style->ItemSpacing.x * 1.5f;
  float acc_gap_y = style->ItemSpacing.y * 1.5f;
  float max_acc_w =
      (bar_w - acc_gap_x * (float)(acc_cols - 1)) / (float)acc_cols;
  float max_acc_h =
      (ctx->size[1] - worm_h - bar_h - margin_y * 3.5f -
       acc_gap_y * (float)(acc_rows - 1)) /
      (float)acc_rows;
  float acc_scale = GLM_MIN(max_acc_w, max_acc_h);
  if (acc_scale > 150.0f) acc_scale = 150.0f;
  if (acc_scale < 24.0f) acc_scale = 24.0f;

  float acc_h = (float)acc_rows * acc_scale +
                (float)(acc_rows - 1) * acc_gap_y;
  float content_h = worm_h + acc_h + bar_h;
  float gap = (ctx->size[1] - content_h) / 4.0f;
  if (gap < margin_y) gap = margin_y;

  float worm_top = gap;
  float ay = worm_top + worm_h + gap;
  float bar_y = ctx->size[1] - margin_y - bar_h;
  if (ay + acc_h + gap > bar_y) ay = bar_y - gap - acc_h;

  g_cs.phase += 1.0f / 23.0f;
  float base_unit = cs_base_unit(ctx->size[1]);
  float cw_scale = worm_scale * 1.12f;
  float seg_step = cs_preview_step(base_unit, bar_w);
  float center_x = ctx->size[0] * 0.5f;
  float cy_w = worm_top + worm_h * 0.5f;

  draw_snake_preview(env, selected_idx, NULL, false, current_acc, center_x,
                     cy_w, cw_scale, seg_step, 15.0f * base_unit, 1.0f,
                     g_cs.phase);

  float acc_row_w = (float)acc_cols * acc_scale +
                    (float)(acc_cols - 1) * acc_gap_x;
  float ax = center_x - acc_row_w * 0.5f;
  int aid = 0;
  for (int i = 0; i < acc_rows; i++) {
    for (int j = 0; j < acc_cols; j++) {
      igSetCursorPosY(ay + acc_gap_y * i + acc_scale * i);
      igSetCursorPosX(ax + acc_gap_x * j + acc_scale * j);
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
        uint8_t next_acc = (current_acc == aid) ? NO_ACCESSORY : (uint8_t)aid;
        set_skin_accessory(usrs, selected_idx, next_acc);
        current_acc = next_acc;
      }
      bool active = igIsItemActive();
      bool hovered = igIsItemHovered(ImGuiHoveredFlags_None);
      if (hovered) a = 1;
      if (active) a = 0;
      if (current_acc == aid) a = 1;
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

  float btn_w = (bar_w - bar_gap) * 0.5f;
  igSetCursorPosX(margin_x);
  igSetCursorPosY(bar_y);
  igBeginDisabled(current_acc == NO_ACCESSORY);
  if (igButton("None", (ImVec2){btn_w, bar_h})) {
    set_skin_accessory(usrs, selected_idx, NO_ACCESSORY);
  }
  igEndDisabled();
  igSameLine(0, bar_gap);
  if (igButton("OK", (ImVec2){btn_w, bar_h})) {
    g_sk_screen = SK_SCREEN_CAROUSEL;
  }
}

static void draw_build_screen(tenv* env, float margin_x, float margin_y,
                              float bar_w, float bar_gap, float bar_h,
                              float scale, float worm_scale) {
  tuser_data* usr = env->usr;
  tcontext* ctx = env->ctx;
  ImGuiStyle* style = igGetStyle();
  game_data* gdata = &usr->gdata;
  user_settings* usrs = &usr->usrs;

  int code_len = (int)strlen(usrs->skin_code);
  for (int i = code_len; i < MAX_SKIN_CODE_LEN + 1; i++)
    usrs->skin_code[i] = 0;

  static const int ntl_rows = 4;
  static const int ntl_row_counts[4] = {11, 10, 9, 8};
  static const int ntl_row_ids[4][11] = {
      {27, 28, 29, 30, 31, 32, 33, 34, 35, 37, 39},
      {17, 18, 19, 20, 21, 22, 23, 24, 25, 26, -1},
      {8, 9, 10, 11, 12, 13, 14, 15, 16, -1, -1},
      {0, 1, 2, 3, 4, 5, 6, 7, -1, -1, -1},
  };

  float worm_h = worm_scale * 1.5f;
  float input_pad_y = style->FramePadding.y * 2.5f;
  float input_h = igGetFontSize() + input_pad_y * 2.0f;
  float pal_gap_x = style->ItemSpacing.x * 1.5f;
  float pal_gap_y = style->ItemSpacing.y * 1.25f;
  float max_col_w = (bar_w - pal_gap_x * 10.0f) / 11.0f;
  float max_col_h =
      (ctx->size[1] - worm_h - input_h - bar_h - margin_y * 4.0f -
       pal_gap_y * 3.0f) /
      (float)ntl_rows;
  float col_scale = GLM_MIN(max_col_w, max_col_h);
  if (col_scale < scale) col_scale = scale;
  if (col_scale > 120.0f) col_scale = 120.0f;

  float pyramid_h = (float)ntl_rows * col_scale +
                    (float)(ntl_rows - 1) * pal_gap_y;
  float content_h = worm_h + pyramid_h + input_h + bar_h;
  float gap = (ctx->size[1] - content_h) / 5.0f;
  if (gap < margin_y * 0.6f) gap = margin_y * 0.6f;

  float worm_top = gap;
  float base_y = worm_top + worm_h + gap;
  float input_y = base_y + pyramid_h + gap;
  float bar_y = ctx->size[1] - margin_y - bar_h;
  if (input_y + input_h + gap > bar_y) {
    input_y = bar_y - gap - input_h;
    base_y = input_y - gap - pyramid_h;
  }

  g_cs.phase += 1.0f / 23.0f;
  float base_unit = cs_base_unit(ctx->size[1]);
  float cw_scale = worm_scale * 1.12f;
  float seg_step = cs_preview_step(base_unit, bar_w);
  float center_x = ctx->size[0] * 0.5f;
  float cy_w = worm_top + worm_h * 0.5f;

  draw_snake_preview(env, 0, usrs->skin_code, true, g_preview_accessory,
                     center_x, cy_w, cw_scale, seg_step, 15.0f * base_unit,
                     1.0f, g_cs.phase);

  float cy = base_y;
  int skin_code_len = code_len;
  float step_x = col_scale + pal_gap_x;
  for (int i = 0; i < ntl_rows; i++) {
    int count = ntl_row_counts[i];
    float row_w = col_scale + (count - 1) * step_x;
    for (int j = 0; j < count; j++) {
      igSetCursorPosY(cy + pal_gap_y * i + col_scale * i);
      igSetCursorPosX(center_x - row_w * 0.5f + j * step_x);
      float ncx = igGetCursorPosX();
      float ncy = igGetCursorPosY();
      bp_renderer_push(usr->r->bpr,
                       &(bp_instance){{ncx - col_scale * 0.25f,
                                       ncy - col_scale * 0.25f,
                                       col_scale * 1.5f},
                                      gdata->SHADOW_UV,
                                      {0, 0, 0, 0.2f}});
    }
  }

  for (int i = 0; i < ntl_rows; i++) {
    int count = ntl_row_counts[i];
    float row_w = col_scale + (count - 1) * step_x;
    for (int j = 0; j < count; j++) {
      int cg_id = ntl_row_ids[i][j];
      bool is_disabled = !(skin_code_len < MAX_SKIN_CODE_LEN);
      igSetCursorPosY(cy + pal_gap_y * i + col_scale * i);
      igSetCursorPosX(center_x - row_w * 0.5f + j * step_x);
      float ncx = igGetCursorPosX();
      float ncy = igGetCursorPosY();
      bool ct = gdata->cg_colors_ct[cg_id];
      float a = 0.85f * (1.0f - 0.5f * is_disabled);
      igBeginDisabled(is_disabled);
      char label[2] = {gdata->ntl_cg_map[cg_id], 0};
      igPushStyleVar_Float(ImGuiStyleVar_FrameRounding, col_scale / 2);
      igPushStyleColor_Vec4(ImGuiCol_Text, (ImVec4){ct, ct, ct, 1});
      igPushStyleColor_Vec4(ImGuiCol_Button, (ImVec4){0, 0, 0, 0});
      igPushStyleColor_Vec4(ImGuiCol_Border, (ImVec4){0, 0, 0, 0});
      igPushStyleColor_Vec4(ImGuiCol_BorderShadow, (ImVec4){0, 0, 0, 0});
      igPushStyleColor_Vec4(ImGuiCol_ButtonHovered, (ImVec4){0, 0, 0, 0});
      igPushStyleColor_Vec4(ImGuiCol_ButtonActive, (ImVec4){0, 0, 0, 0});
      igPushID_Int(cg_id);
      bool pressed = igButton(label, (ImVec2){col_scale, col_scale});
      igPopID();
      igPopStyleVar(1);
      igPopStyleColor(6);
      igEndDisabled();
      if (pressed && skin_code_len < MAX_SKIN_CODE_LEN) {
        usrs->skin_code[skin_code_len++] = gdata->ntl_cg_map[cg_id];
        usrs->skin_code[skin_code_len] = '\0';
      }
      bool active = igIsItemActive();
      bool hovered = igIsItemHovered(ImGuiHoveredFlags_None);
      if (hovered) a = 1;
      if (active) a = 0.6f;
      bp_renderer_push(usr->r->bpr, &(bp_instance){{ncx, ncy, col_scale},
                                                   gdata->cg_uvs[cg_id],
                                                   {1, 1, 1, a}});
    }
  }

  float clear_w = input_h * 1.15f;
  float save_w = bar_w * 0.14f;
  float code_w = bar_w - clear_w - save_w - bar_gap * 2.0f;
  igSetCursorPosX(margin_x);
  igSetCursorPosY(input_y);
  igPushStyleVar_Vec2(ImGuiStyleVar_FramePadding,
                      (ImVec2){style->FramePadding.x * 1.2f, input_pad_y});
  igBeginDisabled(usrs->skin_code[0] == '\0');
  if (igButton("\ue9ac", (ImVec2){clear_w, 0})) usrs->skin_code[0] = 0;
  igEndDisabled();
  igSameLine(0, bar_gap);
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
    int added = saved_skins_add(usrs->skin_code, g_preview_accessory);
    if (added >= 0) {
      cs_sync_to_slot(NUM_DEFAULT_SKINS + added);
      g_sk_screen = SK_SCREEN_CAROUSEL;
    }
  }
  igPopStyleColor(3);
  igEndDisabled();
  igPopStyleVar(1);

  float btn_w = (bar_w - bar_gap * 2.0f) / 3.0f;
  igSetCursorPosX(margin_x);
  igSetCursorPosY(bar_y);
  if (igButton("C", (ImVec2){btn_w, bar_h}) && skin_code_len > 0) {
    usrs->skin_code[skin_code_len - 1] = '\0';
  }
  igSameLine(0, bar_gap);
  if (igButton("Back", (ImVec2){btn_w, bar_h})) {
    restore_skin_code(usrs);
    g_sk_screen = SK_SCREEN_CAROUSEL;
  }
  igSameLine(0, bar_gap);
  if (igButton("OK", (ImVec2){btn_w, bar_h})) {
    if (usrs->skin_code[0] != '\0') {
      usrs->custom_skin = true;
      int added = saved_skins_add(usrs->skin_code, g_preview_accessory);
      if (added >= 0) {
        cs_sync_to_slot(NUM_DEFAULT_SKINS + added);
      }
    } else {
      restore_skin_code(usrs);
    }
    g_sk_screen = SK_SCREEN_CAROUSEL;
  }
}

void ui_skin_editor_init(tenv* env) {
  saved_skins_load();
  g_sk_screen = SK_SCREEN_CAROUSEL;
  g_code_backup[0] = '\0';
  g_preview_accessory = NO_ACCESSORY;
  cs_sync_to_slot(env->usr->usrs.default_skin);
}

void ui_skin_editor_open(tenv* env) {
  user_settings* usrs = &env->usr->usrs;
  saved_skins_load();
  g_sk_screen = SK_SCREEN_CAROUSEL;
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

  switch (g_sk_screen) {
    case SK_SCREEN_CAROUSEL:
      draw_carousel_screen(env, margin_x, margin_y, bar_w, bar_gap,
                           frame_height);
      break;
    case SK_SCREEN_COSMETICS:
      draw_cosmetics_screen(env, margin_x, margin_y, bar_w, bar_gap, bar_h,
                            scale, worm_scale);
      break;
    case SK_SCREEN_BUILD:
      draw_build_screen(env, margin_x, margin_y, bar_w, bar_gap, bar_h, scale,
                        worm_scale);
      break;
  }

  igPopFont();
}

void ui_skin_editor_destroy(tenv* env) {}
