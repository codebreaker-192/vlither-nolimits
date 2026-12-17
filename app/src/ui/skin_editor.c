#include "skin_editor.h"

#include <string.h>

#include "../user.h"

void ui_skin_editor_init(tenv* env) {}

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
  // Use the empty space: grow the color/accessory grids as much as the
  // screen allows while keeping the worm and the action bar visible.
  float max_w_col = (ctx->size[0] * 0.90f - style->ItemSpacing.x * 6) / 7.0f;
  // Accessories are a 2x16 grid, wider than the 7-column color block.
  float max_w_acc =
      (ctx->size[0] * 0.90f - style->ItemSpacing.x * 15) / 16.0f;
  // Pyramid row of 14 cells, stretched 2.5x spacing.
  float max_w_pyr =
      (ctx->size[0] * 0.90f - style->ItemSpacing.x * 2.5f * 13) / 14.0f;
  float max_w = GLM_MIN(GLM_MIN(max_w_col, max_w_acc), max_w_pyr);
  // 3 color rows + 2 accessory rows.
  float fixed_h = style->ItemSpacing.y * 8 + frame_height * 3 +
                  2 * worm_scale;
  // Leave room for the bottom action bar.
  float bar_total = ctx->size[1] * 0.02f + frame_height * 2.0f + 8;
  float max_h = (ctx->size[1] * 0.95f - bar_total - fixed_h) / 5.0f;
  scale = GLM_MIN(GLM_MIN(max_w, max_h), 96.0f);
  if (scale < 48) scale = 48;
#endif

  vec2 tot_size = {style->ItemSpacing.x * 6 + 7 * scale,
                   style->ItemSpacing.y * 2 + 3 * scale};

  float worm_h = 2 * worm_scale + style->ItemSpacing.y;
  float base_y;
  float worm_top;
  float input_y = 0;
  float bar_y = -1;
  float bar_top = ctx->size[1] - ctx->size[1] * 0.02f - frame_height * 2.0f;
  if (usrs->custom_skin) {
    // Top to bottom: worm, color pyramid, accessories, skin code, bar.
    // One single gap is used everywhere (including the screen edges) so the
    // spacing above and below every element is identical.
    float acc_scale = scale * 1.15f;
    float pyramid_h = 3 * scale + 2 * style->ItemSpacing.y;
    float acc_h = (scale + style->ItemSpacing.y) + acc_scale;
    float input_pad_y = style->FramePadding.y * 3.0f;
    float input_h = igGetFontSize() + input_pad_y * 2.0f;
    float bar_h = frame_height * 2.6f;
    float content_h = worm_h + pyramid_h + acc_h + input_h + bar_h;
    float gap = (ctx->size[1] - content_h) / 6.0f;
    if (gap < style->ItemSpacing.y) gap = style->ItemSpacing.y;

    worm_top = gap;
    base_y = worm_top + worm_h + gap;
    input_y = base_y + pyramid_h + gap + acc_h + gap;
    bar_y = input_y + input_h + gap;
  } else {
    base_y = ctx->size[1] * 0.5f - tot_size[1] * 0.5f;
    worm_top = (bar_top + style->WindowPadding.y) * 0.5f - worm_h * 0.5f;
  }

  float sk_w = worm_scale + (8 * (worm_scale / 48)) * ((MAX_SKIN_CODE_LEN / 2.0f) - 1);

  igSetCursorPosX(ctx->size[0] * 0.5 - sk_w * 0.5f);
  igSetCursorPosY(worm_top + worm_scale + style->ItemSpacing.y);

  for (int i = strlen(usrs->skin_code); i < MAX_SKIN_CODE_LEN + 1; i++)
    usrs->skin_code[i] = 0;

  for (int i = (MAX_SKIN_CODE_LEN / 2) - 1; i >= 0; i--) {
    bp_renderer_push(
        usr->r->bpr,
        &(bp_instance){
            {(igGetCursorPosX() + i * (8 * (worm_scale / 48))) - 10 * (worm_scale / 48),
             igGetCursorPosY() - 10 * (worm_scale / 48), 68 * (worm_scale / 48)},
            gdata->SHADOW_UV,
            {0, 0, 0, 0.2f}});
  }

  int cbp = 0;
  for (int i = (MAX_SKIN_CODE_LEN / 2) - 1; i >= 0; i--) {
    int cg_id;
    if (usrs->custom_skin) {
      cg_id =
          get_cg_id(&usr->gdata, usrs->skin_code[MAX_SKIN_CODE_LEN - 1 - cbp]);
    } else {
      int sk_len = gdata->default_skins[usrs->default_skin][0];
      cg_id =
          gdata->default_skins[usrs->default_skin]
                              [1 + ((MAX_SKIN_CODE_LEN - 1 - cbp) % sk_len)];
    }

    if (cg_id != -1) {
      float we =
          gdata->worm_effect[(MAX_SKIN_CODE_LEN - 1 - cbp) % WORM_EFFECT_LEN] *
              (!usrs->custom_skin) +
          usrs->custom_skin;
      bp_renderer_push(usr->r->bpr, &(bp_instance){{igGetCursorPosX() +
                                                        i * (8 * (worm_scale / 48)),
                                                    igGetCursorPosY(), worm_scale},
                                                   gdata->cg_uvs[cg_id],
                                                   {we, we, we, 1}});
    }

    cbp++;
  }

  igSetCursorPosX(ctx->size[0] * 0.5 - sk_w * 0.5f);
  igSetCursorPosY(worm_top);

  for (int i = 0; i < MAX_SKIN_CODE_LEN / 2; i++) {
    bp_renderer_push(
        usr->r->bpr,
        &(bp_instance){
            {(igGetCursorPosX() + i * (8 * (worm_scale / 48))) - 10 * (worm_scale / 48),
             igGetCursorPosY() - 10 * (worm_scale / 48), 68 * (worm_scale / 48)},
            gdata->SHADOW_UV,
            {0, 0, 0, 0.2f}});
  }

  vec2 last_bp_pos;

  for (int i = 0; i < MAX_SKIN_CODE_LEN / 2; i++) {
    int cg_id;
    if (usrs->custom_skin) {
      cg_id =
          get_cg_id(&usr->gdata, usrs->skin_code[MAX_SKIN_CODE_LEN - 1 - cbp]);
    } else {
      int sk_len = gdata->default_skins[usrs->default_skin][0];
      cg_id =
          gdata->default_skins[usrs->default_skin]
                              [1 + ((MAX_SKIN_CODE_LEN - 1 - cbp) % sk_len)];
    }

    last_bp_pos[0] = igGetCursorPosX() + i * (8 * (worm_scale / 48));
    last_bp_pos[1] = igGetCursorPosY();

    if (cg_id != -1) {
      float we =
          gdata->worm_effect[(MAX_SKIN_CODE_LEN - 1 - cbp) % WORM_EFFECT_LEN] *
              (!usrs->custom_skin) +
          usrs->custom_skin;
      bp_renderer_push(usr->r->bpr, &(bp_instance){{last_bp_pos[0],
                                                    last_bp_pos[1], worm_scale, PI},
                                                   gdata->cg_uvs[cg_id],
                                                   {we, we, we, 1}});
    }

    cbp++;
  }

  float ssc = worm_scale / 29;
  float ed = 6 * ssc;   // o->ed
  float esp = 6 * ssc;  // o->esp
  float er = 6;         // o->er
  default_skin_data* dfs =
      gdata->dfs + ((1 - usrs->custom_skin) * (1 + usrs->default_skin));
  float pr = dfs->pr;
  float iris_r = er * ssc;
  float pupil_r = pr * ssc;

  float ex = ed;
  float ey = -esp - .5;

  bp_renderer_push(
      usr->r->bpr,
      &(bp_instance){{((last_bp_pos[0] + worm_scale / 2) + ex) - iris_r,
                      ((last_bp_pos[1] + worm_scale / 2) + ey) - iris_r, iris_r * 2},
                     gdata->cg_uvs[BLANK_UV],
                     {dfs->ec.r, dfs->ec.g, dfs->ec.b, 1}});

  ex = ed;
  ey = esp + .5;

  bp_renderer_push(
      usr->r->bpr,
      &(bp_instance){{((last_bp_pos[0] + worm_scale / 2) + ex) - iris_r,
                      ((last_bp_pos[1] + worm_scale / 2) + ey) - iris_r, iris_r * 2},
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

  ex = (ed + .5) + 2 * ssc;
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
        &(bp_instance){{acx - m, acy - m, m * 2, 0}, acc->uv, {1, 1, 1, 1}});
  }

  if (usrs->custom_skin) {
    float input_w = ctx->size[0] * 0.55f;
    igSetCursorPosX(ctx->size[0] * 0.5f - input_w * 0.5f);
    igSetCursorPosY(input_y);
    igPushStyleVar_Vec2(ImGuiStyleVar_FramePadding,
                        (ImVec2){style->FramePadding.x * 1.2f,
                                 style->FramePadding.y * 3.0f});
    if (igButton(usrs->skin_code[0] ? usrs->skin_code : "Skin code",
                 (ImVec2){input_w, 0}))
      app_open_text_dialog(2, "Skin code", usrs->skin_code);
    igPopStyleVar(1);
  }

  if (usrs->custom_skin) {
    igSetCursorPosX(ctx->size[0] * 0.5 - tot_size[0] * 0.5f);
    igSetCursorPosY(base_y);
    float cx = igGetCursorPosX();
    float cy = igGetCursorPosY();

    int skin_code_len = strlen(usrs->skin_code);

    // Short 3-row pyramid: 12, 14 and 16 cells = 42 colors.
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

    igSetCursorPosX(ctx->size[0] * 0.5 - tot_size[0] * 0.5f);
    igSetCursorPosY(base_y);
    cx = igGetCursorPosX();
    cy = igGetCursorPosY();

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
    // Accessories: 2 rows x 16 columns (all 32), centered on the screen,
    // slightly bigger than the color cells. Tapping the selected one
    // removes it.
    float acc_scale = scale * 1.15f;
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
          usrs->accessory =
              usrs->accessory == aid ? NO_ACCESSORY : aid;
        }
        bool active = igIsItemActive();
        bool hovered = igIsItemHovered(ImGuiHoveredFlags_None);

        if (hovered) a = 1;
        if (active) a = 0;
        if (usrs->accessory == aid) a = 1;

        bp_renderer_push(
            usr->r->bpr,
            &(bp_instance){
                {ncx, ncy, acc_scale}, gdata->accessories[aid].uv, {1, 1, 1, a}});
        aid++;
      }
    }
  }

  // Bottom action bar: the four main buttons side by side, like the
  // settings tabs.
  float bar_h = frame_height * 2.6f;
  float bar_margin = ctx->size[1] * 0.02f;
  float bar_w = ctx->size[0] * 0.90f;
  float btn_w = bar_w / 4.0f;
  igSetCursorPosX((ctx->size[0] - bar_w) * 0.5f);
  igSetCursorPosY(bar_y >= 0 ? bar_y : ctx->size[1] - bar_margin - bar_h);

  if (usrs->custom_skin) {
    if (igButton("C", (ImVec2){btn_w, bar_h}) && strlen(usrs->skin_code) > 0)
      usrs->skin_code[strlen(usrs->skin_code) - 1] = 0;
    igSameLine(0, 0);
    if (igButton("\ue9ac", (ImVec2){btn_w, bar_h})) usrs->skin_code[0] = 0;
    igSameLine(0, 0);
    if (igButton("\uea40 Default", (ImVec2){btn_w, bar_h}))
      usrs->custom_skin = false;
    igSameLine(0, 0);
    if (igButton("OK", (ImVec2){btn_w, bar_h})) {
      if (usrs->skin_code[0] == 0) usrs->custom_skin = false;
      gdata->curr_screen = TITLE_SCREEN;
      save_user_settings(usrs);
    }
  } else {
    // Order: | < | Custom | OK | > |
    if (igButton("\uea38", (ImVec2){btn_w, bar_h}))
      usrs->default_skin =
          (usrs->default_skin + (NUM_DEFAULT_SKINS - 1)) % NUM_DEFAULT_SKINS;
    igSameLine(0, 0);
    if (igButton("\ue905 Custom", (ImVec2){btn_w, bar_h}))
      usrs->custom_skin = true;
    igSameLine(0, 0);
    if (igButton("OK", (ImVec2){btn_w, bar_h})) {
      if (usrs->skin_code[0] == 0) usrs->custom_skin = false;
      gdata->curr_screen = TITLE_SCREEN;
      save_user_settings(usrs);
    }
    igSameLine(0, 0);
    if (igButton("\uea34", (ImVec2){btn_w, bar_h}))
      usrs->default_skin = (usrs->default_skin + 1) % NUM_DEFAULT_SKINS;
  }

  igPopFont();
}

void ui_skin_editor_destroy(tenv* env) {}
