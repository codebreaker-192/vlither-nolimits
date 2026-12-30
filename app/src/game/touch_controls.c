#include "touch_controls.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../network/ntl_team.h"
#include "../ui/ui_atlas_rects.h"
#include "../user.h"

#ifdef __ANDROID__
#include <jni.h>
#endif

static bool _inside(vec2 p, vec2 min, vec2 max) {
  return p[0] >= min[0] && p[0] <= max[0] && p[1] >= min[1] && p[1] <= max[1];
}

static float _dist(vec2 a, vec2 b) {
  float dx = a[0] - b[0];
  float dy = a[1] - b[1];
  return sqrtf(dx * dx + dy * dy);
}

static void _boost_rect(tenv* env, vec2 min, vec2 max) {
  user_settings* usrs = &env->usr->usrs;
  float button = env->ctx->size[1] * 0.18f * usrs->hud.boost_scale;
  float cx = usrs->hud.boost_pos[0] * env->ctx->size[0];
  float cy = usrs->hud.boost_pos[1] * env->ctx->size[1];
  min[0] = cx - button * 0.5f;
  min[1] = cy - button * 0.5f;
  max[0] = cx + button * 0.5f;
  max[1] = cy + button * 0.5f;
}


// Visual size of the boost button: fixed. Size +/- only grows its touch
// area (see _boost_rect).
static void _boost_rect_visual(tenv* env, vec2 min, vec2 max) {
  float button = env->ctx->size[1] * 0.18f;
  float cx = env->usr->usrs.hud.boost_pos[0] * env->ctx->size[0];
  float cy = env->usr->usrs.hud.boost_pos[1] * env->ctx->size[1];
  min[0] = cx - button * 0.5f;
  min[1] = cy - button * 0.5f;
  max[0] = cx + button * 0.5f;
  max[1] = cy + button * 0.5f;
}
static void _joystick_base(tenv* env, vec2 base) {
  user_settings* usrs = &env->usr->usrs;
  base[0] = usrs->hud.joystick_pos[0] * env->ctx->size[0];
  base[1] = usrs->hud.joystick_pos[1] * env->ctx->size[1];
}

static void _hotkey_rect(tenv* env, int index, vec2 min, vec2 max) {
  user_settings* usrs = &env->usr->usrs;
  float scale = usrs->hud.hotkey_scale[index];
  float width = env->ctx->size[0] * 0.08f * scale;
  float height = env->ctx->size[1] * 0.07f * scale;
  float cx = usrs->hud.hotkey_pos[index][0] * env->ctx->size[0];
  float cy = usrs->hud.hotkey_pos[index][1] * env->ctx->size[1];
  min[0] = cx - width * 0.5f;
  min[1] = cy - height * 0.5f;
  max[0] = cx + width * 0.5f;
  max[1] = cy + height * 0.5f;
}

static bool _on_hotkey(tenv* env, vec2 point) {
  user_settings* usrs = &env->usr->usrs;
  for (int i = 0; i < NUM_HOTKEYS; i++) {
    if (!usrs->hud.hotkey_shown[i]) continue;
    vec2 min, max;
    _hotkey_rect(env, i, min, max);
    if (_inside(point, min, max)) return true;
  }
  return false;
}

static int _role_index(touch_controls* controls, int64_t id) {
  for (int i = 0; i < TMAX_FINGERS; i++) {
    if (controls->roles[i] != TOUCH_ROLE_NONE && controls->role_ids[i] == id)
      return i;
  }
  return -1;
}

static bool _has_role(touch_controls* controls, int role) {
  for (int i = 0; i < TMAX_FINGERS; i++) {
    if (controls->roles[i] == role) return true;
  }
  return false;
}

static void _assign_role(touch_controls* controls, int64_t id, int role) {
  for (int i = 0; i < TMAX_FINGERS; i++) {
    if (controls->roles[i] == TOUCH_ROLE_NONE) {
      controls->roles[i] = role;
      controls->role_ids[i] = id;
      return;
    }
  }
}

static void _clear_role(touch_controls* controls, int role) {
  for (int i = 0; i < TMAX_FINGERS; i++) {
    if (controls->roles[i] == role) {
      controls->roles[i] = TOUCH_ROLE_NONE;
      controls->role_ids[i] = -1;
    }
  }
}

static const char* _hotkey_short_label(int index) {
  switch (index) {
    case HOTKEY_HUD: return "HUD";
    case HOTKEY_SHOW_NAMES: return "NAMES";
    case HOTKEY_BIG_FOOD: return "FOOD";
    case HOTKEY_ASSIST: return "ASSIST";
    case HOTKEY_BOT: return "BOT";
    case HOTKEY_MENU: return "MENU";
    case HOTKEY_RESTART: return "RESTART";
    case HOTKEY_QUIT: return "QUIT";
    default: return "KEY";
  }
}

static float _slider_length(tenv* env) {
  float thickness = env->ctx->size[1] * 0.02f * env->usr->usrs.hud.zoom_scale;
  return thickness * 2.5f * 4.0f;
}
static float _slider_thickness(tenv* env) {
  return env->ctx->size[1] * 0.03f * env->usr->usrs.hud.zoom_scale;
}

static float _joystick_radius(tenv* env) {
  return env->ctx->size[1] * 0.10f * env->usr->usrs.hud.joystick_scale;
}

static void _slider_origin(tenv* env, vec2 origin) {
  user_settings* usrs = &env->usr->usrs;
  origin[0] = usrs->hud.zoom_pos[0] * env->ctx->size[0];
  origin[1] = usrs->hud.zoom_pos[1] * env->ctx->size[1];
}

// Touch point expressed along/across the (possibly rotated) slider.
static void _slider_local(tenv* env, vec2 point, vec2 local) {
  user_settings* usrs = &env->usr->usrs;
  vec2 origin;
  _slider_origin(env, origin);
  float ca = cosf(usrs->hud.zoom_angle);
  float sa = sinf(usrs->hud.zoom_angle);
  float dx = point[0] - origin[0];
  float dy = point[1] - origin[1];
  local[0] = dx * ca + dy * sa;
  local[1] = -dx * sa + dy * ca;
}

static bool _slider_hit(tenv* env, vec2 point) {
  vec2 local;
  _slider_local(env, point, local);
  float length = _slider_length(env);
  float thickness = _slider_thickness(env) * 2.0f;
  return local[0] > -thickness && local[0] < length + thickness &&
         local[1] > -thickness && local[1] < thickness;
}

// + and - buttons of the "buttons" zoom mode, shared by drawing and editing.
static void _zoom_button_rects(tenv* env, vec2 plus_min, vec2 plus_max,
                               vec2 minus_min, vec2 minus_max) {
  user_settings* usrs = &env->usr->usrs;
  float button = env->ctx->size[1] * 0.08f * usrs->hud.zoom_scale;
  // Independent positions: each button is moved on its own in the editor.
  float px = usrs->hud.zoom_pos[0] * env->ctx->size[0];
  float py = usrs->hud.zoom_pos[1] * env->ctx->size[1];
  plus_min[0] = px;
  plus_min[1] = py;
  plus_max[0] = px + button;
  plus_max[1] = py + button;
  float mx = usrs->hud.zoom_minus_pos[0] * env->ctx->size[0];
  float my = usrs->hud.zoom_minus_pos[1] * env->ctx->size[1];
  minus_min[0] = mx;
  minus_min[1] = my;
  minus_max[0] = mx + button;
  minus_max[1] = my + button;
}

static int64_t _finger_near(tenv* env, vec2 pos) {
  // Closest finger, no distance limit: with several fingers down the
  // aggregate pointer may not match any of them exactly, and returning -1
  // made the drag follow whichever finger moved last.
  int64_t best = -1;
  float best_dist = 0;
  for (int i = 0; i < env->ms->finger_count; i++) {
    tfinger* finger = &env->ms->fingers[i];
    if (!finger->down) continue;
    vec2 p = {finger->pos[0], finger->pos[1]};
    float d = _dist(p, pos);
    if (best < 0 || d < best_dist) {
      best = finger->id;
      best_dist = d;
    }
  }
  return best;
}

void touch_controls_init(touch_controls* controls) {
  memset(controls, 0, sizeof(*controls));
  controls->aim[0] = 1.0f;
  controls->drag_target = -1;
  controls->selected_target = -1;
  controls->drag_finger_id = -1;
  for (int i = 0; i < TMAX_FINGERS; i++) controls->role_ids[i] = -1;
  controls->pinch_anchor_id = -1;
  controls->pinch_zoom_id = -1;
}

void touch_controls_update(touch_controls* controls, tenv* env) {
  user_settings* usrs = &env->usr->usrs;
  vec2 size = {env->ctx->size[0], env->ctx->size[1]};
  vec2 mouse = {env->ms->pos[0], env->ms->pos[1]};
  bool mouse_down = twindow_button_down(env->wnd, GLFW_MOUSE_BUTTON_LEFT);

  vec2 boost_min, boost_max;
  _boost_rect(env, boost_min, boost_max);

  // Roles are sticky: assigned when a finger goes down and kept until it
  // lifts, so a steering finger never becomes a pinch/zoom finger mid-game.
  for (int i = 0; i < TMAX_FINGERS; i++) {
    if (controls->roles[i] == TOUCH_ROLE_NONE) continue;
    bool alive = false;
    for (int f = 0; f < env->ms->finger_count; f++) {
      if (env->ms->fingers[f].down &&
          env->ms->fingers[f].id == controls->role_ids[i]) {
        alive = true;
        break;
      }
    }
    if (!alive) {
      controls->roles[i] = TOUCH_ROLE_NONE;
      controls->role_ids[i] = -1;
    }
  }
  // The pinch partner only exists while there is a steering finger.
  if (!_has_role(controls, TOUCH_ROLE_STEER))
    _clear_role(controls, TOUCH_ROLE_PINCH_ZOOM);

  vec2 zplus_min, zplus_max, zminus_min, zminus_max;
  _zoom_button_rects(env, zplus_min, zplus_max, zminus_min, zminus_max);

  for (int f = 0; f < env->ms->finger_count; f++) {
    tfinger* finger = &env->ms->fingers[f];
    if (!finger->down || _role_index(controls, finger->id) >= 0) continue;
    vec2 pos = {finger->pos[0], finger->pos[1]};
    int role = TOUCH_ROLE_NONE;
    if (_inside(pos, boost_min, boost_max)) {
      role = TOUCH_ROLE_BOOST;
    } else if (usrs->zoom_mode == 1 &&
               (_inside(pos, zplus_min, zplus_max) ||
                _inside(pos, zminus_min, zminus_max))) {
      role = TOUCH_ROLE_SLIDER;
    } else if (usrs->zoom_mode != 2 && _slider_hit(env, pos)) {
      role = TOUCH_ROLE_SLIDER;
    } else if (_on_hotkey(env, pos)) {
      role = TOUCH_ROLE_HOTKEY;
    } else if (!_has_role(controls, TOUCH_ROLE_STEER)) {
      role = TOUCH_ROLE_STEER;
    } else if (usrs->zoom_mode == 2 &&
               !_has_role(controls, TOUCH_ROLE_PINCH_ZOOM)) {
      // Any second free finger pinches with the steering one.
      role = TOUCH_ROLE_PINCH_ZOOM;
    }
    if (role != TOUCH_ROLE_NONE) _assign_role(controls, finger->id, role);
  }

  bool on_boost = false;
  bool has_steer = false;
  vec2 steer = {mouse[0], mouse[1]};
  controls->slider_down = false;
  int64_t steer_id = -1, zoom_id = -1;
  vec2 zoom_pos = {0.0f, 0.0f};
  for (int f = 0; f < env->ms->finger_count; f++) {
    tfinger* finger = &env->ms->fingers[f];
    if (!finger->down) continue;
    int idx = _role_index(controls, finger->id);
    if (idx < 0) continue;
    vec2 pos = {finger->pos[0], finger->pos[1]};
    switch (controls->roles[idx]) {
      case TOUCH_ROLE_BOOST:
        on_boost = true;
        break;
      case TOUCH_ROLE_STEER:
        steer[0] = pos[0];
        steer[1] = pos[1];
        steer_id = finger->id;
        has_steer = true;
        break;
      case TOUCH_ROLE_SLIDER:
        controls->slider_pos[0] = pos[0];
        controls->slider_pos[1] = pos[1];
        controls->slider_down = true;
        break;
      case TOUCH_ROLE_PINCH_ZOOM:
        zoom_id = finger->id;
        zoom_pos[0] = pos[0];
        zoom_pos[1] = pos[1];
        break;
      default:
        break;
    }
  }
  if (env->ms->finger_count == 0) {
    // No touch events (desktop or synthesized pointer): fall back to mouse.
    on_boost = mouse_down && _inside(mouse, boost_min, boost_max);
    has_steer = mouse_down && !on_boost &&
                (usrs->zoom_mode != 2 || !_slider_hit(env, mouse));
    steer[0] = mouse[0];
    steer[1] = mouse[1];
    controls->slider_down =
        mouse_down && usrs->zoom_mode != 2 && _slider_hit(env, mouse);
    controls->slider_pos[0] = mouse[0];
    controls->slider_pos[1] = mouse[1];
  }

  // Pinch zoom anywhere: the steering finger plus any second free finger.
  // While pinching the aim is frozen, so the worm does not turn.
  bool pinching = has_steer && zoom_id >= 0;
  if (pinching) {
    game_data* gdata = &env->usr->gdata;
    float dist = _dist(zoom_pos, steer);
    if (controls->pinch_anchor_id != steer_id ||
        controls->pinch_zoom_id != zoom_id) {
      controls->pinch_anchor_id = steer_id;
      controls->pinch_zoom_id = zoom_id;
      controls->pinch_dist0 = dist;
      controls->pinch_zoom0 = gdata->data.ms_zoom;
    } else if (dist > 8.0f && controls->pinch_dist0 > 8.0f) {
      // zoom_step also drives pinch sensitivity: default 0.10 -> exponent 2.
      float sensitivity = 1.0f + usrs->zoom_step * 10.0f;
      float ratio = dist / controls->pinch_dist0;
      float target = controls->pinch_zoom0 * powf(ratio, sensitivity);
      gdata->data.ms_zoom =
          GLM_MAX(MAX_ZOOM_OUT, GLM_MIN(target, MAX_ZOOM_IN));
    }
  } else {
    controls->pinch_anchor_id = -1;
    controls->pinch_zoom_id = -1;
  }

  controls->boost = on_boost;

  switch (usrs->control_mode) {
    case TOUCH_CONTROL_JOYSTICK: {
      _joystick_base(env, controls->joystick_base);
      float max_radius = _joystick_radius(env);
      if (controls->current[0] == 0 && controls->current[1] == 0) {
        controls->current[0] = controls->joystick_base[0] + max_radius;
        controls->current[1] = controls->joystick_base[1];
      }
      if (has_steer) {
        vec2 delta = {steer[0] - controls->joystick_base[0],
                      steer[1] - controls->joystick_base[1]};
        float length = sqrtf(delta[0] * delta[0] + delta[1] * delta[1]);
        if (length > 1.0f) {
          delta[0] /= length;
          delta[1] /= length;
          controls->aim[0] = delta[0] * max_radius;
          controls->aim[1] = delta[1] * max_radius;
          controls->current[0] =
              controls->joystick_base[0] + delta[0] * max_radius;
          controls->current[1] =
              controls->joystick_base[1] + delta[1] * max_radius;
        }
      }
      // The knob travels only along the circumference, and never returns
      // to the center.
      vec2 offset = {controls->current[0] - controls->joystick_base[0],
                     controls->current[1] - controls->joystick_base[1]};
      float offset_length = sqrtf(offset[0] * offset[0] + offset[1] * offset[1]);
      if (offset_length > 0.001f) {
        controls->current[0] =
            controls->joystick_base[0] + offset[0] * max_radius / offset_length;
        controls->current[1] =
            controls->joystick_base[1] + offset[1] * max_radius / offset_length;
      }
      controls->tracking = has_steer;
      break;
    }
    case TOUCH_CONTROL_ARROW: {
      if (has_steer) {
        if (!controls->tracking) {
          game_data* gdata = &env->usr->gdata;
          snake* me = get_snake(gdata, gdata->data.snake_id);
          vec2 dir = {controls->aim[0], controls->aim[1]};
          float radius = size[1] * 0.06f;
          if (me) {
            dir[0] = cosf(me->eang);
            dir[1] = sinf(me->eang);
            radius = 58.0f * me->sc * gdata->data.gsc;
          } else {
            float len = sqrtf(dir[0] * dir[0] + dir[1] * dir[1]);
            if (len > 0.001f) {
              dir[0] /= len;
              dir[1] /= len;
            } else {
              dir[0] = 1.0f;
              dir[1] = 0.0f;
            }
          }
          controls->origin[0] = steer[0] - dir[0] * radius;
          controls->origin[1] = steer[1] - dir[1] * radius;
        }
        controls->current[0] = steer[0];
        controls->current[1] = steer[1];
        float dx = steer[0] - controls->origin[0];
        float dy = steer[1] - controls->origin[1];
        if (sqrtf(dx * dx + dy * dy) > 6.0f) {
          controls->aim[0] = dx;
          controls->aim[1] = dy;
          controls->arrow_deadzone_hit = false;
        } else {
          // Short drag: keep the last direction so the arrow stays visible
          // from the moment of the touch.
          controls->arrow_deadzone_hit = true;
        }
        controls->tracking = true;
      } else {
        controls->tracking = false;
        controls->arrow_pos_valid = false;
        controls->arrow_deadzone_hit = false;
      }
      break;
    }
    default: {  // classic: aim from screen center to the finger
      if (has_steer) {
        controls->aim[0] = steer[0] - size[0] * 0.5f;
        controls->aim[1] = steer[1] - size[1] * 0.5f;
      }
      controls->tracking = has_steer;
      break;
    }
  }

  if (controls->edit_mode) {
    // The bot drives the snake while editing.
    controls->boost = false;
  }
  controls->arrow_update_ns = ttime_ns();
}

void touch_controls_draw_zoom(tenv* env) {
  user_settings* usrs = &env->usr->usrs;
  game_data* gdata = &env->usr->gdata;

  if (usrs->zoom_mode == 2) {
    // Pinch mode: no zoom widget on screen, only the gesture.
    return;
  }

  if (usrs->zoom_mode == 0) {
    // Custom (rotatable) logarithmic slider.
    vec2 origin;
    _slider_origin(env, origin);
    float length = _slider_length(env);
    float thickness = _slider_thickness(env);
    float ca = cosf(usrs->hud.zoom_angle);
    float sa = sinf(usrs->hud.zoom_angle);

    float log_min = logf(MAX_ZOOM_OUT);
    float log_max = logf(MAX_ZOOM_IN);
    float value = (logf(gdata->data.ms_zoom) - log_min) / (log_max - log_min);
    if (value < 0) value = 0;
    if (value > 1) value = 1;

    touch_controls* controls = &env->usr->tcontrols;
    if (!controls->edit_mode && controls->slider_down) {
      vec2 pos = {controls->slider_pos[0], controls->slider_pos[1]};
      if (_slider_hit(env, pos)) {
        vec2 local;
        _slider_local(env, pos, local);
        value = local[0] / length;
        if (value < 0) value = 0;
        if (value > 1) value = 1;
        // Snap to the same multiplicative steps used by buttons and wheel,
        // so zoom_step applies to this mode too.
        float log_zoom = log_min + value * (log_max - log_min);
        float step = usrs->zoom_step > 0.001f ? usrs->zoom_step : 0.1f;
        log_zoom = roundf(log_zoom / step) * step;
        if (log_zoom < log_min) log_zoom = log_min;
        if (log_zoom > log_max) log_zoom = log_max;
        gdata->data.ms_zoom = expf(log_zoom);
      }
    }

    ImDrawList* draw = igGetWindowDrawList();
    ImVec4 track_c = {1, 1, 1, usrs->hud.zoom_opacity};
    ImVec4 fill_c = {1, 1, 1, 0.5f};
    ImU32 track = igColorConvertFloat4ToU32(track_c);
    ImU32 fill = igColorConvertFloat4ToU32(fill_c);
    ImVec2 a = {origin[0], origin[1]};
    ImVec2 b = {origin[0] + ca * length, origin[1] + sa * length};
    ImVec2 perp = {-sa, ca};
    float tw = thickness * 1.25f;
    // Two passes: the track texture is very translucent on its own.
    const ui_icon_rect tr = UI_ATLAS_RECTS[UI_ICON_ZOOM_BG_TRACK];
    const ui_icon_rect kr = UI_ATLAS_RECTS[UI_ICON_ZOOM_KNOB];
    ImTextureRef ui_tex = {NULL, (ImTextureID)env->usr->viewport_widget.ui_atlas};
    for (int repeat = 0; repeat < 2; repeat++)
      ImDrawList_AddImageQuad(
        draw,
        ui_tex,
        (ImVec2){a.x - perp.x * tw, a.y - perp.y * tw},
        (ImVec2){b.x - perp.x * tw, b.y - perp.y * tw},
        (ImVec2){b.x + perp.x * tw, b.y + perp.y * tw},
        (ImVec2){a.x + perp.x * tw, a.y + perp.y * tw}, (ImVec2){tr.u0, tr.v0},
        (ImVec2){tr.u1, tr.v0}, (ImVec2){tr.u1, tr.v1}, (ImVec2){tr.u0, tr.v1},
        track);
    ImVec2 knob = {origin[0] + ca * length * value,
                   origin[1] + sa * length * value};
    float knob_r = thickness * 1.25f;
    ImDrawList_AddImage(
        draw,
        ui_tex,
        (ImVec2){knob.x - knob_r, knob.y - knob_r},
        (ImVec2){knob.x + knob_r, knob.y + knob_r}, (ImVec2){kr.u0, kr.v0},
        (ImVec2){kr.u1, kr.v1}, fill);

    // Current zoom value inside the knob.
    ImVec4 knob_color = igGetStyle()->Colors[ImGuiCol_SliderGrab];
    float luminance =
        0.299f * knob_color.x + 0.587f * knob_color.y + 0.114f * knob_color.z;
    ImVec4 text_color =
        luminance > 0.5f ? (ImVec4){0.1f, 0.1f, 0.1f, 0.9f}
                         : (ImVec4){1, 1, 1, 0.9f};
    char value_text[16];
    snprintf(value_text, sizeof(value_text), "%.2f", gdata->data.ms_zoom);
    igPushFont(env->usr->imgui_data.mono_font[FONT_SIZE_SMALL],
               env->usr->imgui_data.mono_font[FONT_SIZE_SMALL]->LegacySize);
    ImVec2 text_size;
    igCalcTextSize(&text_size, value_text, NULL, false, -1);
    ImDrawList_AddText_Vec2(
        draw, (ImVec2){knob.x - text_size.x * 0.5f,
                       knob.y - text_size.y * 0.5f},
        igColorConvertFloat4ToU32(text_color), value_text, NULL);
    igPopFont();
  } else {
    vec2 plus_min, plus_max, minus_min, minus_max;
    _zoom_button_rects(env, plus_min, plus_max, minus_min, minus_max);
    touch_controls* controls = &env->usr->tcontrols;

    // Raw finger hitboxes: ImGui buttons only see the aggregate pointer, so
    // a second finger pressing +/- while another steers would be ignored.
    bool plus = false, minus = false;
    for (int f = 0; f < env->ms->finger_count; f++) {
      tfinger* finger = &env->ms->fingers[f];
      if (!finger->down) continue;
      vec2 p = {finger->pos[0], finger->pos[1]};
      if (_inside(p, plus_min, plus_max))
        plus = true;
      else if (_inside(p, minus_min, minus_max))
        minus = true;
    }
    if (env->ms->finger_count == 0) {
      vec2 p = {env->ms->pos[0], env->ms->pos[1]};
      if (twindow_button_down(env->wnd, GLFW_MOUSE_BUTTON_LEFT)) {
        if (_inside(p, plus_min, plus_max))
          plus = true;
        else if (_inside(p, minus_min, minus_max))
          minus = true;
      }
    }

    if (!controls->edit_mode) {
      float now = (float)glfwGetTime();
      float step = usrs->zoom_step > 0.001f ? usrs->zoom_step : 0.1f;
      if (plus) {
        if (!controls->zoom_plus_held) {
          gdata->data.ms_zoom *= expf(step);
          controls->zoom_repeat_tm = now + 0.4f;
        } else if (now >= controls->zoom_repeat_tm) {
          gdata->data.ms_zoom *= expf(step);
          controls->zoom_repeat_tm = now + 0.12f;
        }
      }
      controls->zoom_plus_held = plus;
      if (minus) {
        if (!controls->zoom_minus_held) {
          gdata->data.ms_zoom *= expf(-step);
          controls->zoom_minus_tm = now + 0.4f;
        } else if (now >= controls->zoom_minus_tm) {
          gdata->data.ms_zoom *= expf(-step);
          controls->zoom_minus_tm = now + 0.12f;
        }
      }
      controls->zoom_minus_held = minus;
    }

    ImDrawList* draw = igGetWindowDrawList();
    float a_plus = plus ? 0.8f : 0.5f;
    float a_minus = minus ? 0.8f : 0.5f;
    ImU32 zoom_bg_col =
        igColorConvertFloat4ToU32((ImVec4){1, 1, 1, 0.9f});

    // Background follows the opacity slider; the icon keeps a fixed alpha.
    const ui_icon_rect bgr = UI_ATLAS_RECTS[UI_ICON_ZOOM_BG_BUTTON];
    const ui_icon_rect inr = UI_ATLAS_RECTS[UI_ICON_ZOOM_IN_PLUS];
    const ui_icon_rect outr = UI_ATLAS_RECTS[UI_ICON_ZOOM_OUT_MINUS];
    ImTextureRef ui_tex = {NULL, (ImTextureID)env->usr->viewport_widget.ui_atlas};
    ImDrawList_AddImage(
        draw,
        ui_tex,
        (ImVec2){plus_min[0], plus_min[1]},
        (ImVec2){plus_max[0], plus_max[1]}, (ImVec2){bgr.u0, bgr.v0},
        (ImVec2){bgr.u1, bgr.v1}, zoom_bg_col);
    ImDrawList_AddImage(
        draw,
        ui_tex,
        (ImVec2){minus_min[0], minus_min[1]},
        (ImVec2){minus_max[0], minus_max[1]}, (ImVec2){bgr.u0, bgr.v0},
        (ImVec2){bgr.u1, bgr.v1}, zoom_bg_col);

    float plus_pad = (plus_max[0] - plus_min[0]) * 0.12f;
    float minus_pad = (minus_max[0] - minus_min[0]) * 0.12f;
    ImDrawList_AddImage(
        draw,
        ui_tex,
        (ImVec2){plus_min[0] + plus_pad, plus_min[1] + plus_pad},
        (ImVec2){plus_max[0] - plus_pad, plus_max[1] - plus_pad},
        (ImVec2){inr.u0, inr.v0}, (ImVec2){inr.u1, inr.v1},
        igColorConvertFloat4ToU32((ImVec4){1, 1, 1, a_plus}));
    ImDrawList_AddImage(
        draw,
        ui_tex,
        (ImVec2){minus_min[0] + minus_pad, minus_min[1] + minus_pad},
        (ImVec2){minus_max[0] - minus_pad, minus_max[1] - minus_pad},
        (ImVec2){outr.u0, outr.v0}, (ImVec2){outr.u1, outr.v1},
        igColorConvertFloat4ToU32((ImVec4){1, 1, 1, a_minus}));
  }

  gdata->data.ms_zoom =
      GLM_MAX(MAX_ZOOM_OUT, GLM_MIN(gdata->data.ms_zoom, MAX_ZOOM_IN));
}

void touch_controls_draw(touch_controls* controls, tenv* env) {
  user_settings* usrs = &env->usr->usrs;
  ImDrawList* draw = igGetWindowDrawList();
  float size = env->ctx->size[1];

  float joy_a = usrs->hud.joystick_opacity;
  if (usrs->control_mode == TOUCH_CONTROL_JOYSTICK) {
    float radius = _joystick_radius(env);
    vec2 base_v;
    _joystick_base(env, base_v);
    ImVec2 base = {base_v[0], base_v[1]};
    ImU32 joy_col = igColorConvertFloat4ToU32((ImVec4){1, 1, 1, joy_a});
    const ui_icon_rect jbr = UI_ATLAS_RECTS[UI_ICON_NEW_JOYSTICK_BASE];
    const ui_icon_rect jkr = UI_ATLAS_RECTS[UI_ICON_JOYSTICK_KNOB];
    ImTextureRef ui_tex = {NULL, (ImTextureID)env->usr->viewport_widget.ui_atlas};
    ImDrawList_AddImage(
        draw, ui_tex,
        (ImVec2){base.x - radius, base.y - radius},
        (ImVec2){base.x + radius, base.y + radius}, (ImVec2){jbr.u0, jbr.v0},
        (ImVec2){jbr.u1, jbr.v1}, joy_col);
    float knob_r = size * 0.05f;
    ImVec2 knob = {controls->current[0], controls->current[1]};
    if (!controls->tracking) {
      // Not being dragged (editor): park the knob on the base.
      knob = (ImVec2){base.x + radius * 0.5f, base.y};
    }
    // Keep the knob fully inside the base ring.
    float kdx = knob.x - base.x;
    float kdy = knob.y - base.y;
    float klen = sqrtf(kdx * kdx + kdy * kdy);
    float kmax = radius - knob_r;
    if (kmax < 0) kmax = 0;
    if (klen > kmax && klen > 0.001f) {
      knob.x = base.x + kdx / klen * kmax;
      knob.y = base.y + kdy / klen * kmax;
    }
    ImDrawList_AddImage(
        draw, ui_tex,
        (ImVec2){knob.x - knob_r, knob.y - knob_r},
        (ImVec2){knob.x + knob_r, knob.y + knob_r}, (ImVec2){jkr.u0, jkr.v0},
        (ImVec2){jkr.u1, jkr.v1}, joy_col);
  } else if (usrs->control_mode == TOUCH_CONTROL_ARROW && controls->tracking) {
    game_data* gdata = &env->usr->gdata;
    float dx = controls->aim[0];
    float dy = controls->aim[1];
    float length = sqrtf(dx * dx + dy * dy);
    if (length > 1.0f) {
      dx /= length;
      dy /= length;

      // E: smoothed direction with the original's 0.6 factor.
      if (!controls->arrow_pos_valid) {
        controls->arrow_pos[0] = controls->aim[0];
        controls->arrow_pos[1] = controls->aim[1];
        controls->arrow_pos_valid = true;
      }
      controls->arrow_pos[0] +=
          (controls->aim[0] - controls->arrow_pos[0]) * 0.6f;
      controls->arrow_pos[1] +=
          (controls->aim[1] - controls->arrow_pos[1]) * 0.6f;

      float color_r = 1, color_g = 1, color_b = 1;
      int snakes_len = tdarray_length(gdata->data.snakes);
      if (snakes_len > 0) {
        snake* me = gdata->data.snakes + (snakes_len - 1);
        for (int i = 0; i < snakes_len; i++) {
          if (gdata->data.snakes[i].id == gdata->data.snake_id) {
            me = gdata->data.snakes + i;
            break;
          }
        }
        int cg_id = (me->cusk && me->cusk_len > 0)
                        ? me->cusk_data[0]
                        : gdata->default_skins[me->cv][1];
        if (cg_id >= 0 && cg_id < NUM_COLOR_GROUPS) {
          vec3s* skin_color = &gdata->cg_colors[cg_id];
          color_r = skin_color->x;
          color_g = skin_color->y;
          color_b = skin_color->z;
        }
      }

      float accel_target = gdata->data.md ? 1.0f : 0.0f;
      controls->arrow_accel +=
          (accel_target - controls->arrow_accel) * 0.2f;
      float scale = 1.0f + 0.5f * controls->arrow_accel;

      // Same direction as the assist line, with a constant forward offset so
      // the arrow never sits on the head. Offset instead of clamping the
      // distance: the arrow keeps moving 1:1 with the finger (no rubber band).
      float offset = env->ctx->size[1] * 0.06f;
      ImVec2 at = {env->ctx->size[0] * 0.5f + controls->aim[0] + dx * offset,
                   env->ctx->size[1] * 0.5f + controls->aim[1] + dy * offset};
      // "Arrow size" in Settings reuses the cursor size value (48 = 1x).
      float size_mul = usrs->cursor_size / 48.0f;
      float len = 24.0f * scale * size_mul;
      float wid = 18.0f * scale * size_mul;
      ImU32 arrow_col = igColorConvertFloat4ToU32(
          (ImVec4){color_r, color_g, color_b, 0.95f});
      // The sprite is white with a black outline: tinting it keeps the
      // outline black and paints the fill with the skin color.
      const ui_icon_rect ar = UI_ATLAS_RECTS[UI_ICON_ARROW_RIGHT];
      ImDrawList_AddImageQuad(
          draw, (ImTextureRef){NULL,
                              (ImTextureID)env->usr->viewport_widget.ui_atlas},
          (ImVec2){at.x - dx * len - dy * wid, at.y - dy * len + dx * wid},
          (ImVec2){at.x + dx * len - dy * wid, at.y + dy * len + dx * wid},
          (ImVec2){at.x + dx * len + dy * wid, at.y + dy * len - dx * wid},
          (ImVec2){at.x - dx * len + dy * wid, at.y - dy * len - dx * wid},
          (ImVec2){ar.u0, ar.v0}, (ImVec2){ar.u1, ar.v0},
          (ImVec2){ar.u1, ar.v1}, (ImVec2){ar.u0, ar.v1},
          arrow_col);
    }
  }

  // Boost: textured button (same effect as holding Space).
  vec2 boost_min, boost_max;
  _boost_rect_visual(env, boost_min, boost_max);
  bool held = controls->boost;
  float boost_a = usrs->hud.boost_opacity * (held ? 1.0f : 0.85f);
  const ui_icon_rect br = UI_ATLAS_RECTS[UI_ICON_BOOST_BUTTON];
  ImDrawList_AddImage(
      draw, (ImTextureRef){NULL,
                          (ImTextureID)env->usr->viewport_widget.ui_atlas},
      (ImVec2){boost_min[0], boost_min[1]},
      (ImVec2){boost_max[0], boost_max[1]}, (ImVec2){br.u0, br.v0},
      (ImVec2){br.u1, br.v1},
      igColorConvertFloat4ToU32((ImVec4){1, 1, 1, boost_a}));
}

static void _begin_drag(touch_controls* controls, int target, vec2 pos) {
  controls->drag_target = target;
  controls->selected_target = target;
  controls->zoom_selected = target == 2;
  controls->drag_start[0] = pos[0];
  controls->drag_start[1] = pos[1];
  controls->drag_moved = false;
}

static vec2* _target_pos(touch_controls* controls, user_settings* usrs) {
  int t = controls->selected_target;
  if (t == 0) return &usrs->hud.joystick_pos;
  if (t == 1) return &usrs->hud.boost_pos;
  if (t == 2) return &usrs->hud.zoom_pos;
  if (t == 3) return &usrs->hud.minimap_pos;
  if (t == 4) return &usrs->hud.lb_pos;
  if (t == 5) return &usrs->hud.stats_pos;
  if (t == 6) return &usrs->hud.krs_pos;
  if (t == 7) return &usrs->hud.zoom_minus_pos;
  if (t == 8) return &usrs->team_list_pos;
  if (t == 9) return &usrs->team_chat_pos;
  if (t >= 10 && t - 10 < NUM_HOTKEYS) return &usrs->hud.hotkey_pos[t - 10];
  return NULL;
}

static void _start_drag(touch_controls* controls, tenv* env, int target,
                        vec2 pos) {
  _begin_drag(controls, target, pos);
  vec2* widget = _target_pos(controls, &env->usr->usrs);
  if (widget) {
    controls->drag_widget_pos[0] = (*widget)[0];
    controls->drag_widget_pos[1] = (*widget)[1];
  }
  controls->drag_finger_id = _finger_near(env, pos);
}

static void _lb_rect(tenv* env, vec2 min, vec2 max) {
  tuser_data* usr = env->usr;
  user_settings* usrs = &usr->usrs;
  game_data* gdata = &usr->gdata;
  ImGuiStyle* style = igGetStyle();
  min[0] = usrs->hud.lb_pos[0] * env->ctx->size[0];
  min[1] = usrs->hud.lb_pos[1] * env->ctx->size[1];
  if (!gdata->data.gotlb) {
    max[0] = min[0] + env->ctx->size[0] * 0.28f;
    max[1] = min[1] + env->ctx->size[1] * 0.32f;
    return;
  }
  ImFont* font = usr->imgui_data.mono_font[usrs->lb_font_size];
  igPushFont(font, font->LegacySize * 1.25f * usrs->hud.lb_scale);
  ImVec2 psize, nksize, scsize;
  igCalcTextSize(&psize, "10.", NULL, false, -1);
  char tmp[MAX_NICKNAME_LEN + 1] = {0};
  memset(tmp, (int)'a', MAX_NICKNAME_LEN);
  igCalcTextSize(&nksize, tmp, NULL, false, -1);
  nksize.x *= 1.25f;
  igCalcTextSize(&scsize, "999999", NULL, false, -1);
  float row_h = igGetTextLineHeightWithSpacing();
  igPopFont();
  float width = psize.x + nksize.x + scsize.x + style->CellPadding.x * 2 * 3;
  float height = row_h * NUM_LEADERBOARD_ENTRIES + style->CellPadding.y * 2;
  max[0] = min[0] + width;
  max[1] = min[1] + height;
}

static void _stats_rect(tenv* env, vec2 min, vec2 max) {
  tuser_data* usr = env->usr;
  user_settings* usrs = &usr->usrs;
  game_data* gdata = &usr->gdata;
  ImGuiStyle* style = igGetStyle();
  ImFont* font = usr->imgui_data.mono_font[usrs->stats_font_size];
  igPushFont(font, font->LegacySize * usrs->hud.stats_scale);
  char stat_nick[MAX_NICKNAME_LEN + 8];
  char stat_server[MAX_IPV4_LEN + 8];
  char stat_ping[32], stat_fps[64], stat_time[32];
  snprintf(stat_nick, sizeof(stat_nick), "\ue971 %s", usrs->nickname);
  snprintf(stat_server, sizeof(stat_server), "\ueaec %s", usrs->ipv4);
  snprintf(stat_ping, sizeof(stat_ping), "\ue91b %d ms", gdata->data.ping);
  snprintf(stat_fps, sizeof(stat_fps), "\ue99c %d FPS", gdata->data.fps);
  int tot_sec = (int)gdata->data.play_etm;
  snprintf(stat_time, sizeof(stat_time), "\ue952 %02d:%02d:%02d",
           tot_sec / 3600, (tot_sec % 3600) / 60, tot_sec % 60);
  const char* stats[5] = {stat_nick, stat_server, stat_ping, stat_fps, stat_time};
  float total = style->ItemSpacing.x * 4;
  for (int i = 0; i < 5; i++) {
    ImVec2 sz;
    igCalcTextSize(&sz, stats[i], NULL, false, -1);
    total += sz.x;
  }
  ImVec2 line;
  igCalcTextSize(&line, "Ag", NULL, false, -1);
  igPopFont();
  min[0] = usrs->hud.stats_pos[0] * env->ctx->size[0] - total * 0.5f;
  min[1] = usrs->hud.stats_pos[1] * env->ctx->size[1];
  max[0] = min[0] + total;
  max[1] = min[1] + line.y;
  // Touch padding: the text row is too thin to grab comfortably.
  float pad_x = env->ctx->size[0] * 0.02f;
  float pad_y = env->ctx->size[1] * 0.015f;
  min[0] -= pad_x;
  max[0] += pad_x;
  min[1] -= pad_y;
  max[1] += pad_y;
}

static void _krs_rect(tenv* env, vec2 min, vec2 max) {
  tuser_data* usr = env->usr;
  user_settings* usrs = &usr->usrs;
  game_data* gdata = &usr->gdata;
  ImGuiStyle* style = igGetStyle();
  ImFont* font = usr->imgui_data.mono_font[usrs->stats_font_size];
  igPushFont(font, font->LegacySize * usrs->hud.krs_scale * 1.3f);
  char kill_text[24], rank_text[24], score_text[24];
  snprintf(kill_text, sizeof(kill_text), "%d", gdata->data.kills);
  snprintf(rank_text, sizeof(rank_text), "%d / %d", gdata->data.rank,
           gdata->data.slither_count);
  snprintf(score_text, sizeof(score_text), "%d", gdata->data.score);
  float row_width = style->ItemSpacing.x * 6;
  ImVec2 ts;
  igCalcTextSize(&ts, "\ueaeb", NULL, false, -1); row_width += ts.x;
  igCalcTextSize(&ts, kill_text, NULL, false, -1); row_width += ts.x;
  igCalcTextSize(&ts, "\ue9d9", NULL, false, -1); row_width += ts.x;
  igCalcTextSize(&ts, rank_text, NULL, false, -1); row_width += ts.x;
  igCalcTextSize(&ts, "\ue99e", NULL, false, -1); row_width += ts.x;
  igCalcTextSize(&ts, score_text, NULL, false, -1); row_width += ts.x;
  ImVec2 line;
  igCalcTextSize(&line, "Ag", NULL, false, -1);
  igPopFont();
  min[0] = usrs->hud.krs_pos[0] * env->ctx->size[0] - row_width * 0.5f;
  min[1] = usrs->hud.krs_pos[1] * env->ctx->size[1];
  max[0] = min[0] + row_width;
  max[1] = min[1] + line.y;
}

static void _team_list_rect(tenv* env, vec2 min, vec2 max) {
  tuser_data* usr = env->usr;
  user_settings* usrs = &usr->usrs;
  min[0] = usrs->team_list_pos[0] * env->ctx->size[0];
  min[1] = usrs->team_list_pos[1] * env->ctx->size[1];
  float tl_font_px =
      usr->imgui_data.mono_font[usrs->lb_font_size]->LegacySize * 1.05f *
      usrs->team_list_scale;
  igPushFont(usr->imgui_data.mono_font[usrs->lb_font_size], tl_font_px);
  ImVec2 sample_sz;
  igCalcTextSize(&sample_sz, "FPS: 120 @ 99(99) ms @ 9.9 K/m", NULL, false, -1);
  float lh = igGetTextLineHeight();
  float line_step = lh * 1.15f;
  float max_w = sample_sz.x + lh * 0.44f + 14.0f;
  int lines = 0;
  ntl_team_member team[NTL_TEAM_MAX];
  int team_n = ntl_team_get_members(team, NTL_TEAM_MAX);
  for (int i = 0; i < team_n; i++) {
    if (usrs->ipv4[0] == '\0' || strcmp(team[i].srv, usrs->ipv4) != 0) continue;
    lines += (team[i].dt[0] != '\0') ? 2 : 1;
  }
  if (lines < 3) lines = 3;
  igPopFont();
  max[0] = min[0] + max_w;
  max[1] = min[1] + line_step * (float)lines;
}

static void _team_chat_rect(tenv* env, vec2 min, vec2 max) {
  tuser_data* usr = env->usr;
  user_settings* usrs = &usr->usrs;
  min[0] = usrs->team_chat_pos[0] * env->ctx->size[0];
  min[1] = usrs->team_chat_pos[1] * env->ctx->size[1];
  float tc_font_px =
      usr->imgui_data.mono_font[usrs->lb_font_size]->LegacySize * 1.0f *
      usrs->team_chat_scale;
  igPushFont(usr->imgui_data.mono_font[usrs->lb_font_size], tc_font_px);
  ImVec2 sample_sz;
  igCalcTextSize(&sample_sz, "Player: sample chat message", NULL, false, -1);
  float line_step = igGetTextLineHeight() * 1.15f;
  int msg_n = ntl_team_get_chat(NULL, 0);
  (void)msg_n;
  ntl_team_chat_msg msgs[NTL_CHAT_MAX];
  int show_n = ntl_team_get_chat(msgs, NTL_CHAT_MAX);
  if (show_n > 6) show_n = 6;
  if (show_n < 2) show_n = 2;
  igPopFont();
  max[0] = min[0] + sample_sz.x;
  max[1] = min[1] + line_step * (float)(show_n + 1);
}

// Bounding box of the selectable HUD blocks, used by the editor.
static void _block_rect(tenv* env, int target, vec2 min, vec2 max) {
  user_settings* usrs = &env->usr->usrs;
  float width = env->ctx->size[0];
  float height = env->ctx->size[1];
  if (target == 3) {
    float map_size = usrs->minimap_size * usrs->hud.minimap_scale;
    min[0] = usrs->hud.minimap_pos[0] * width;
    min[1] = usrs->hud.minimap_pos[1] * height;
    max[0] = min[0] + map_size;
    max[1] = min[1] + map_size;
  } else if (target == 4) {
    _lb_rect(env, min, max);
  } else if (target == 5) {
    _stats_rect(env, min, max);
  } else if (target == 6) {
    _krs_rect(env, min, max);
  } else if (target == 8) {
    _team_list_rect(env, min, max);
  } else if (target == 9) {
    _team_chat_rect(env, min, max);
  } else {
    min[0] = min[1] = max[0] = max[1] = 0;
  }
}

void touch_controls_edit_update(touch_controls* controls, tenv* env) {
  user_settings* usrs = &env->usr->usrs;
  float width = env->ctx->size[0];
  float height = env->ctx->size[1];
  vec2 pos = {env->ms->pos[0], env->ms->pos[1]};
  bool down = twindow_button_down(env->wnd, GLFW_MOUSE_BUTTON_LEFT);

  controls->boost = false;
  controls->tracking = false;

  if (!down) {
    controls->drag_target = -1;
    controls->drag_moved = false;
    controls->drag_finger_id = -1;
    return;
  }

  // A touch on an editor control must not also select/drag a HUD widget
  // underneath it. Uses the rects recorded last frame (the editor draws after
  // this update in the frame).
  if (controls->drag_target < 0) {
    float pad = height * 0.015f;
    for (int i = 0; i < controls->ui_rect_count; i++) {
      vec2 mn = {controls->ui_rects[i].min[0] - pad,
                 controls->ui_rects[i].min[1] - pad};
      vec2 mx = {controls->ui_rects[i].max[0] + pad,
                 controls->ui_rects[i].max[1] + pad};
      if (_inside(pos, mn, mx)) return;
    }
    // While an editor button is held, don't start a widget drag either.
    if (igIsAnyItemActive()) return;
  }

  if (controls->drag_target >= 0) {
    // Follow the finger that started the drag, not the aggregate pointer:
    // a second finger pressing a button must not teleport the widget.
    if (controls->drag_finger_id >= 0) {
      bool found = false;
      for (int i = 0; i < env->ms->finger_count; i++) {
        tfinger* finger = &env->ms->fingers[i];
        if (finger->down && finger->id == controls->drag_finger_id) {
          pos[0] = finger->pos[0];
          pos[1] = finger->pos[1];
          found = true;
          break;
        }
      }
      if (!found) {
        controls->drag_target = -1;
        controls->drag_moved = false;
        controls->drag_finger_id = -1;
        return;
      }
    }
    if (!controls->drag_moved) {
      // A tap only selects; the widget moves after a real drag.
      if (_dist(pos, controls->drag_start) < height * 0.02f) return;
      controls->drag_moved = true;
    }
    // Move relative to the drag start instead of snapping the widget's
    // origin under the finger (that made it jump on small slides).
    vec2* widget = _target_pos(controls, usrs);
    if (widget) {
      float nx = controls->drag_widget_pos[0] +
                 (pos[0] - controls->drag_start[0]) / width;
      float ny = controls->drag_widget_pos[1] +
                 (pos[1] - controls->drag_start[1]) / height;
      if (nx < 0) nx = 0;
      if (nx > 1) nx = 1;
      if (ny < 0) ny = 0;
      if (ny > 1) ny = 1;
      (*widget)[0] = nx;
      (*widget)[1] = ny;
    }
    return;
  }

  for (int i = 0; i < NUM_HOTKEYS; i++) {
    if (!usrs->hud.hotkey_shown[i]) continue;
    vec2 min, max;
    _hotkey_rect(env, i, min, max);
    // The button keeps its size but the touch area is padded, so small
    // buttons are still easy to grab.
    float pad = height * 0.03f;
    min[0] -= pad;
    min[1] -= pad;
    max[0] += pad;
    max[1] += pad;
    if (_inside(pos, min, max)) {
      _start_drag(controls, env, 10 + i, pos);
      return;
    }
  }

  if (usrs->ntl_team_enabled) {
    for (int tb = 8; tb <= 9; tb++) {
      vec2 min, max;
      _block_rect(env, tb, min, max);
      if (_inside(pos, min, max)) {
        _start_drag(controls, env, tb, pos);
        return;
      }
    }
  }

  for (int b = 3; b <= 6; b++) {
    vec2 min, max;
    _block_rect(env, b, min, max);
    if (_inside(pos, min, max)) {
      _start_drag(controls, env, b, pos);
      return;
    }
  }

  vec2 boost_min, boost_max;
  _boost_rect(env, boost_min, boost_max);
  vec2 base;
  _joystick_base(env, base);
  float radius = _joystick_radius(env);

  vec2 plus_min, plus_max, minus_min, minus_max;
  _zoom_button_rects(env, plus_min, plus_max, minus_min, minus_max);

  int target = -1;
  if (_inside(pos, boost_min, boost_max)) {
    target = 1;
  } else if (usrs->zoom_mode == 0 && _slider_hit(env, pos)) {
    target = 2;
  } else if (usrs->zoom_mode == 1 && _inside(pos, plus_min, plus_max)) {
    target = 2;
  } else if (usrs->zoom_mode == 1 && _inside(pos, minus_min, minus_max)) {
    target = 7;
  } else if (usrs->control_mode == TOUCH_CONTROL_JOYSTICK &&
             _dist(pos, base) <= radius) {
    target = 0;
  }
  if (target >= 0) {
    _start_drag(controls, env, target, pos);
  }
}

static float* _selected_scale(touch_controls* controls, user_settings* usrs) {
  int t = controls->selected_target;
  if (t == 0) return &usrs->hud.joystick_scale;
  if (t == 1) return &usrs->hud.boost_scale;
  if (t == 2 || t == 7) return &usrs->hud.zoom_scale;
  if (t == 3) return &usrs->hud.minimap_scale;
  if (t == 4) return &usrs->hud.lb_scale;
  if (t == 5) return &usrs->hud.stats_scale;
  if (t == 6) return &usrs->hud.krs_scale;
  if (t == 8) return &usrs->team_list_scale;
  if (t == 9) return &usrs->team_chat_scale;
  if (t >= 10 && t - 10 < NUM_HOTKEYS)
    return &usrs->hud.hotkey_scale[t - 10];
  return NULL;
}

static float* _selected_opacity(touch_controls* controls, user_settings* usrs) {
  int t = controls->selected_target;
  if (t == 0) return &usrs->hud.joystick_opacity;
  if (t == 1) return &usrs->hud.boost_opacity;
  if (t == 2 || t == 7) return &usrs->hud.zoom_opacity;
  if (t == 3) return &usrs->hud.minimap_opacity;
  if (t == 4) return &usrs->hud.lb_opacity;
  if (t == 5) return &usrs->hud.stats_opacity;
  if (t == 6) return &usrs->hud.krs_opacity;
  if (t == 8) return &usrs->team_list_opacity;
  if (t == 9) return &usrs->team_chat_opacity;
  if (t >= 10 && t - 10 < NUM_HOTKEYS)
    return &usrs->hud.hotkey_opacity[t - 10];
  return NULL;
}

static void _record_ui_rect(touch_controls* controls) {
  if (controls->ui_rect_count >= 16) return;
  ImVec2 mn, mx;
  igGetItemRectMin(&mn);
  igGetItemRectMax(&mx);
  int i = controls->ui_rect_count++;
  controls->ui_rects[i].min[0] = mn.x;
  controls->ui_rects[i].min[1] = mn.y;
  controls->ui_rects[i].max[0] = mx.x;
  controls->ui_rects[i].max[1] = mx.y;
}

void touch_controls_edit_draw(touch_controls* controls, tenv* env) {
  user_settings* usrs = &env->usr->usrs;
  controls->ui_rect_count = 0;
  float width = env->ctx->size[0];
  float height = env->ctx->size[1];
  ImGuiStyle* style = igGetStyle();
  ImDrawList* draw = igGetWindowDrawList();
  ImU32 outline = igColorConvertFloat4ToU32((ImVec4){0.4f, 0.9f, 0.6f, 0.8f});
  ImU32 selected =
      igColorConvertFloat4ToU32((ImVec4){1, 0.5f, 0.5f, 0.9f});

  if (usrs->control_mode == TOUCH_CONTROL_JOYSTICK) {
    vec2 base;
    _joystick_base(env, base);
    ImDrawList_AddCircle(draw, (ImVec2){base[0], base[1]},
                         _joystick_radius(env),
                         controls->selected_target == 0 ? selected : outline,
                         40, 2.0f);
  }

  vec2 boost_min, boost_max;
  _boost_rect(env, boost_min, boost_max);
  ImDrawList_AddRect(draw, (ImVec2){boost_min[0], boost_min[1]},
                     (ImVec2){boost_max[0], boost_max[1]},
                     controls->selected_target == 1 ? selected : outline,
                     4.0f, 0, 2.0f);

  for (int b = 3; b <= 6; b++) {
    vec2 min, max;
    _block_rect(env, b, min, max);
    ImDrawList_AddRect(draw, (ImVec2){min[0], min[1]},
                       (ImVec2){max[0], max[1]},
                       controls->selected_target == b ? selected : outline,
                       4.0f, 0, 2.0f);
  }
  if (usrs->ntl_team_enabled) {
    for (int tb = 8; tb <= 9; tb++) {
      vec2 min, max;
      _block_rect(env, tb, min, max);
      ImDrawList_AddRect(draw, (ImVec2){min[0], min[1]},
                         (ImVec2){max[0], max[1]},
                         controls->selected_target == tb ? selected : outline,
                         4.0f, 0, 2.0f);
    }
  }

  for (int i = 0; i < NUM_HOTKEYS; i++) {
    if (!usrs->hud.hotkey_shown[i]) continue;
    vec2 min, max;
    _hotkey_rect(env, i, min, max);
    ImDrawList_AddRect(draw, (ImVec2){min[0], min[1]},
                       (ImVec2){max[0], max[1]},
                       controls->selected_target == 10 + i ? selected
                                                           : outline,
                       4.0f, 0, 2.0f);
  }

  if (usrs->zoom_mode == 0) {
    vec2 origin;
    _slider_origin(env, origin);
    float length = _slider_length(env);
    float ca = cosf(usrs->hud.zoom_angle);
    float sa = sinf(usrs->hud.zoom_angle);
    ImVec2 slider_a = {origin[0], origin[1]};
    ImVec2 slider_b = {origin[0] + ca * length, origin[1] + sa * length};
    ImDrawList_AddLine(draw, slider_a, slider_b,
                       controls->selected_target == 2 ? selected : outline,
                       3.0f);
    ImDrawList_AddCircle(draw, slider_a, 6.0f, outline, 12, 1.0f);
  } else if (usrs->zoom_mode == 1) {
    vec2 plus_min, plus_max, minus_min, minus_max;
    _zoom_button_rects(env, plus_min, plus_max, minus_min, minus_max);
    ImDrawList_AddRect(draw, (ImVec2){plus_min[0], plus_min[1]},
                       (ImVec2){plus_max[0], plus_max[1]},
                       controls->selected_target == 2 ? selected : outline,
                       4.0f, 0, 2.0f);
    ImDrawList_AddRect(draw, (ImVec2){minus_min[0], minus_min[1]},
                       (ImVec2){minus_max[0], minus_max[1]},
                       controls->selected_target == 7 ? selected : outline,
                       4.0f, 0, 2.0f);
  }

  // Girar only belongs to the slider.
  if (controls->selected_target == 2 && usrs->zoom_mode == 0) {
    float button_w = width * 0.18f;
    igSetCursorPosX(width * 0.5f - button_w * 0.5f);
    igSetCursorPosY(height * 0.02f);
    if (igButton("Rotate", (ImVec2){button_w, height * 0.07f})) {
      usrs->hud.zoom_angle += 1.5707964f;
    }
  }

  // Collapse/expand the editor controls.
  float toggle_w = width * 0.14f;
  float toggle_h = height * 0.06f;
  igSetCursorPosX(width - toggle_w - height * 0.02f);
  igSetCursorPosY(height * 0.02f);
  if (igButton(controls->editor_collapsed ? "Show controls" : "Hide controls",
               (ImVec2){toggle_w, toggle_h}))
    controls->editor_collapsed = !controls->editor_collapsed;
  _record_ui_rect(controls);

  if (!controls->editor_collapsed) {
  float combo_w = width * 0.28f;
  igSetCursorPosX(width * 0.5f - combo_w * 0.5f);
  igSetCursorPosY(height * 0.5f);
  igPushStyleVar_Vec2(ImGuiStyleVar_FramePadding,
                      (ImVec2){style->FramePadding.x,
                               style->FramePadding.y * 2.0f});
  igSetNextItemWidth(combo_w);
  bool combo_open = igBeginCombo("##add_button", "Add button",
                                 ImGuiComboFlags_HeightLarge);
  _record_ui_rect(controls);
  if (combo_open) {
    igPushFont(env->usr->imgui_data.regular_font[FONT_SIZE_LARGE],
               env->usr->imgui_data.regular_font[FONT_SIZE_LARGE]->LegacySize);
    static const int allowed[] = {HOTKEY_ASSIST, HOTKEY_BOT, HOTKEY_RESTART,
                                  HOTKEY_QUIT};
    for (int k = 0; k < 4; k++) {
      int i = allowed[k];
      char label[160];
      snprintf(label, sizeof(label), "%s %s",
               usrs->hud.hotkey_shown[i] ? "[x]" : "[  ]",
               usrs->hotkeys[i].description);
      if (igSelectable_Bool(label, false, ImGuiSelectableFlags_None,
                            (ImVec2){})) {
        usrs->hud.hotkey_shown[i] = !usrs->hud.hotkey_shown[i];
      }
    }
    igPopFont();
    igEndCombo();
  }
  igPopStyleVar(1);

  // Right column: Listo, then Size + and Size - stacked below.
  float done_w = width * 0.12f;
  float btn_h = height * 0.07f;
  float gap = height * 0.015f;
  float x = width - done_w - height * 0.02f;
  // Vertically centered on the right edge.
  float y = (height - (btn_h * 7 + gap * 6)) * 0.5f;
  igSetCursorPosX(x);
  igSetCursorPosY(y);
  if (igButton("Keep playing", (ImVec2){done_w, btn_h})) {
    controls->edit_mode = false;
    controls->zoom_selected = false;
    controls->selected_target = -1;
    usrs->hotkeys[HOTKEY_BOT].active = false;
    save_user_settings(usrs);
  }
  _record_ui_rect(controls);
  y += btn_h + gap;
  igSetCursorPosX(x);
  igSetCursorPosY(y);
  if (igButton("Done", (ImVec2){done_w, btn_h})) {
    controls->edit_mode = false;
    controls->zoom_selected = false;
    controls->selected_target = -1;
    usrs->hotkeys[HOTKEY_BOT].active = false;
    save_user_settings(usrs);
    // End the bot match cleanly before returning to Settings: leaving the
    // socket open would break the next Play.
    game_data* gdata = &env->usr->gdata;
    if (gdata->connection) {
      gdata->connection->is_closing = true;
      mg_mgr_poll(&gdata->network_manager, 0);
      gdata->connection = NULL;
    }
    gdata->conn = DISCONNECTED;
    gdata->closed = false;
    game_data_reset(env);
    gdata->curr_screen = SETTINGS;
  }
  _record_ui_rect(controls);
  y += btn_h + gap;
  float* scale = _selected_scale(controls, usrs);
  igBeginDisabled(scale == NULL);
  igSetCursorPosX(x);
  igSetCursorPosY(y);
  if (igButton("Size +", (ImVec2){done_w, btn_h}) && scale) {
    *scale = GLM_MIN(*scale + 0.1f, 2.5f);
  }
  _record_ui_rect(controls);
  y += btn_h + gap;
  igSetCursorPosX(x);
  igSetCursorPosY(y);
  if (igButton("Size -", (ImVec2){done_w, btn_h}) && scale) {
    *scale = GLM_MAX(*scale - 0.1f, 0.5f);
  }
  _record_ui_rect(controls);
  igEndDisabled();

  y += btn_h + gap;
  float* opacity = _selected_opacity(controls, usrs);
  igBeginDisabled(opacity == NULL);
  igSetCursorPosX(x);
  igSetCursorPosY(y);
  if (igButton("Opacity +", (ImVec2){done_w, btn_h}) && opacity) {
    *opacity = GLM_MIN(*opacity + 0.1f, 1.0f);
  }
  _record_ui_rect(controls);
  y += btn_h + gap;
  igSetCursorPosX(x);
  igSetCursorPosY(y);
  if (igButton("Opacity -", (ImVec2){done_w, btn_h}) && opacity) {
    *opacity = GLM_MAX(*opacity - 0.1f, 0.02f);
  }
  _record_ui_rect(controls);
  igEndDisabled();

  y += btn_h + gap;
  igSetCursorPosX(x);
  igSetCursorPosY(y);
  if (igButton("Reset HUD", (ImVec2){done_w, btn_h})) {
    hud_layout_default(&usrs->hud);
    usrs->team_list_pos[0] = 0.75f;
    usrs->team_list_pos[1] = 0.48f;
    usrs->team_list_scale = 1.0f;
    usrs->team_list_opacity = 1.0f;
    usrs->team_chat_pos[0] = 0.02f;
    usrs->team_chat_pos[1] = 0.50f;
    usrs->team_chat_scale = 1.0f;
    usrs->team_chat_opacity = 0.9f;
    controls->selected_target = -1;
  }
  _record_ui_rect(controls);
  }  // !editor_collapsed
}

void touch_controls_draw_hotkeys(touch_controls* controls, tenv* env) {
  user_settings* usrs = &env->usr->usrs;
  ImDrawList* draw = igGetWindowDrawList();

  igPushFont(env->usr->imgui_data.mono_font[FONT_SIZE_SMALL],
             env->usr->imgui_data.mono_font[FONT_SIZE_SMALL]->LegacySize);

  for (int i = 0; i < NUM_HOTKEYS; i++) {
    bool shown = usrs->hud.hotkey_shown[i];
    // After death (follow_view off) only Quit and Restart stay visible.
    bool visible = shown && (env->usr->gdata.data.follow_view ||
                             i == HOTKEY_QUIT || i == HOTKEY_RESTART);
    vec2 min, max;
    _hotkey_rect(env, i, min, max);

    bool held = false;
    if (visible) {
      for (int f = 0; f < env->ms->finger_count; f++) {
        tfinger* finger = &env->ms->fingers[f];
        if (!finger->down) continue;
        // Only the finger assigned to this button activates it; a steering
        // finger passing over the button must not toggle it.
        int idx = _role_index(controls, finger->id);
        if (idx < 0 || controls->roles[idx] != TOUCH_ROLE_HOTKEY) continue;
        vec2 p = {finger->pos[0], finger->pos[1]};
        if (_inside(p, min, max)) held = true;
      }
      if (env->ms->finger_count == 0) {
        vec2 p = {env->ms->pos[0], env->ms->pos[1]};
        held = twindow_button_down(env->wnd, GLFW_MOUSE_BUTTON_LEFT) &&
               _inside(p, min, max);
      }
    }
    controls->hotkey_held[i] = held;

    if (!visible) {
      controls->hotkey_prev[i] = false;
      continue;
    }

    hotkey* hk = usrs->hotkeys + i;
    if (!controls->edit_mode) {
      if (hk->mode == 1) {
        hk->active = held;
      } else if (held && !controls->hotkey_prev[i]) {
        hk->active = !hk->active;
      }
    }
    controls->hotkey_prev[i] = held;

    ImVec2 mn = {min[0], min[1]};
    ImVec2 mx = {max[0], max[1]};
    float op = usrs->hud.hotkey_opacity[i];
    ImU32 bg_col = igColorConvertFloat4ToU32(
        (ImVec4){1, 1, 1, op * (held ? 1.0f : 0.85f)});
    const ui_icon_rect hbr = UI_ATLAS_RECTS[UI_ICON_HOTKEY_BG];
    ImTextureRef ui_tex = {NULL, (ImTextureID)env->usr->viewport_widget.ui_atlas};
    ImDrawList_AddImage(
        draw, ui_tex,
        mn, mx, (ImVec2){hbr.u0, hbr.v0}, (ImVec2){hbr.u1, hbr.v1}, bg_col);

    int icon_id = -1;
    switch (i) {
      case HOTKEY_ASSIST:
        icon_id = UI_ICON_ICON_ASSIST;
        break;
      case HOTKEY_BOT:
        icon_id = UI_ICON_ICON_BOT;
        break;
      case HOTKEY_RESTART:
        icon_id = UI_ICON_ICON_RESTART;
        break;
      case HOTKEY_QUIT:
        icon_id = UI_ICON_ICON_QUIT;
        break;
      default: break;
    }
    if (icon_id >= 0) {
      const ui_icon_rect ir = UI_ATLAS_RECTS[icon_id];
      float ih = (mx.y - mn.y) * 0.8f;
      ImVec2 ic = {(mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f};
      ImDrawList_AddImage(
          draw, ui_tex,
          (ImVec2){ic.x - ih * 0.5f, ic.y - ih * 0.5f},
          (ImVec2){ic.x + ih * 0.5f, ic.y + ih * 0.5f}, (ImVec2){ir.u0, ir.v0},
          (ImVec2){ir.u1, ir.v1},
          igColorConvertFloat4ToU32((ImVec4){1, 1, 1, 0.5f}));
    }

    // Icon only; the short label is a fallback for hotkeys without sprite.
    if (icon_id < 0) {
      const char* label = _hotkey_short_label(i);
      ImVec2 text_size;
      igCalcTextSize(&text_size, label, NULL, false, -1);
      ImVec2 text_pos = {(mn.x + mx.x - text_size.x) * 0.5f,
                         (mn.y + mx.y - text_size.y) * 0.5f};
      ImDrawList_AddText_Vec2(
          draw, text_pos,
          igColorConvertFloat4ToU32((ImVec4){1, 1, 1, 0.85f}), label, NULL);
    }
  }

  igPopFont();
}
