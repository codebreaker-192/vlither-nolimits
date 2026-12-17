#ifndef TOUCH_CONTROLS_H
#define TOUCH_CONTROLS_H

#include <stdint.h>
#include <thermite.h>

#include <framework/tmouse.h>

#include "constants.h"

typedef enum touch_finger_role {
  TOUCH_ROLE_NONE = 0,
  TOUCH_ROLE_STEER,
  TOUCH_ROLE_BOOST,
  TOUCH_ROLE_SLIDER,
  TOUCH_ROLE_HOTKEY,
  TOUCH_ROLE_PINCH_ANCHOR,
  TOUCH_ROLE_PINCH_ZOOM,
} touch_finger_role;

typedef enum touch_control_mode {
  TOUCH_CONTROL_CLASSIC = 0,  // anywhere: aim from screen center to finger
  TOUCH_CONTROL_JOYSTICK = 1, // fixed base, drag the knob
  TOUCH_CONTROL_ARROW = 2,    // drag from the touch origin (arrow)
} touch_control_mode;

typedef struct touch_controls {
  vec2 aim;  // screen-space aim vector, already in pixels
  bool boost;
  bool tracking;
  vec2 origin;
  vec2 current;
  vec2 joystick_base;

  bool edit_mode;
  // -1 none, 0 joystick, 1 boost, 2 zoom widget, 3 minimap, 4 leaderboard,
  // 5 stats, 6 kills/rank/score, 10+i hotkey.
  int drag_target;
  int selected_target;  // persists after a tap, for size/opacity and Girar
  int64_t drag_finger_id;  // finger owning the drag, -1 for mouse
  vec2 drag_widget_pos;   // widget position when the drag started
  bool zoom_selected;
  // HUD editor: hide the control column to see the whole HUD.
  bool editor_collapsed;
  // Rects of the editor's own controls, so a touch on them never reaches the
  // HUD widget underneath (e.g. the leaderboard behind "Hide controls").
  struct {
    vec2 min;
    vec2 max;
  } ui_rects[16];
  int ui_rect_count;
  // Zoom +/- buttons: per-finger press edge and hold-to-repeat.
  bool zoom_plus_held;
  bool zoom_minus_held;
  float zoom_repeat_tm;
  float zoom_minus_tm;
  vec2 drag_start;
  bool drag_moved;
  vec2 arrow_pos;
  bool arrow_pos_valid;
  float arrow_accel;
  // Sticky multitouch roles: assigned when a finger goes down and kept
  // until it lifts, so a steering finger never turns into a zoom finger.
  int roles[TMAX_FINGERS];
  int64_t role_ids[TMAX_FINGERS];
  // Slider drag follows the specific finger that started it.
  vec2 slider_pos;
  bool slider_down;
  // Pinch zoom: one finger on the minimapa + a second one elsewhere.
  int64_t pinch_anchor_id;  // -1 when not pinching
  int64_t pinch_zoom_id;    // -1 when not pinching
  float pinch_dist0;
  float pinch_zoom0;
  bool hotkey_held[NUM_HOTKEYS];
  bool hotkey_prev[NUM_HOTKEYS];
  uint64_t arrow_update_ns;
  bool arrow_deadzone_hit;
} touch_controls;

void touch_controls_init(touch_controls* controls);
// Reads the current touch/mouse state and updates aim/boost.
void touch_controls_update(touch_controls* controls, tenv* env);
// Draws the on-screen widgets for the current mode.
void touch_controls_draw(touch_controls* controls, tenv* env);
// Draws the zoom widget (slider or +/- buttons) selected in settings.
void touch_controls_draw_zoom(tenv* env);
// HUD editor: drag widgets around, rotate the zoom slider.
void touch_controls_edit_update(touch_controls* controls, tenv* env);
void touch_controls_edit_draw(touch_controls* controls, tenv* env);
// Draws the user-placed hotkey buttons and applies their actions.
void touch_controls_draw_hotkeys(touch_controls* controls, tenv* env);

#endif
