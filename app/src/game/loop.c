#include "loop.h"

#include <core/tprof.h>

#include "../network/server.h"
#include "../user.h"
#include "input.h"
#include "oef.h"
#include "redraw.h"
#include "ui_overlay.h"

#ifdef __ANDROID__
#if VLITHER_DEBUG_LOGS
#include <android/log.h>
#endif
#endif

void game_loop(tenv* env) {
  tuser_data* usr = env->usr;
  tcontext* ctx = env->ctx;
  game_data* gdata = &usr->gdata;
  user_settings* usrs = &usr->usrs;

  if (!env->config.running) gdata->conn = DISCONNECTED;

#ifdef __ANDROID__
  static bool hud_edit_reconnected = false;
  if (!usr->tcontrols.edit_mode) hud_edit_reconnected = false;
#endif

  switch (gdata->conn) {
    case CONNECTING: {
      usr->r->global.bg_opacity = 0;
      usr->r->global.bd_opacity = 0;
      usr->r->global.minimap_opacity = 0;

      if (gdata->connection && glfwGetTime() > TIMEOUT) {
        gdata->connection->is_closing = true;
      }

      server_poll(env);

      vec2 loading_bar = {500, 12};
      igSetCursorPosX(ctx->size[0] * 0.5f - loading_bar[0] * 0.5f);
      igSetCursorPosY(ctx->size[1] * 0.5f - loading_bar[1] * 0.5f);

      igPushStyleColor_Vec4(ImGuiCol_PlotHistogram,
                            (ImVec4){0.168f, 0.668f, 0.375f, 1});
      igProgressBar(-glfwGetTime(), (ImVec2){loading_bar[0], loading_bar[1]},
                    NULL);
      igPopStyleColor(1);

      if (gdata->closed || !gdata->connection) {
        gdata->conn = DISCONNECTED;
        gdata->closed = false;
      }
      break;
    }
    case CONNECTED:
      time_step(env);
#ifdef __ANDROID__
      if (usr->tcontrols.edit_mode) {
        touch_controls_edit_update(&usr->tcontrols, env);
      } else {
        touch_controls_update(&usr->tcontrols, env);
      }
#endif
      tprof_begin(TPROF_GAME_INPUT);
      input(env);
      tprof_end(TPROF_GAME_INPUT);
      tprof_begin(TPROF_GAME_DRAW);
      tprof_begin(TPROF_GAME_POLL);
      server_poll(env);
      tprof_end(TPROF_GAME_POLL);
      tprof_begin(TPROF_GAME_OEF);
      oef(env);
      tprof_end(TPROF_GAME_OEF);
      tprof_begin(TPROF_GAME_REDRAW);
      redraw(env);
      tprof_end(TPROF_GAME_REDRAW);
      tprof_begin(TPROF_GAME_HUD);
      ui_overlay(env);
      tprof_end(TPROF_GAME_HUD);
      tprof_end(TPROF_GAME_DRAW);

      if (usrs->hotkeys[HOTKEY_QUIT].active ||
          (usrs->quit_mc &&
           tmouse_button_pressed(env->ms, GLFW_MOUSE_BUTTON_MIDDLE))) {
        gdata->connection->is_closing = true;
      } else if (usrs->hotkeys[HOTKEY_RESTART].active ||
                 (usrs->restart_rc &&
                  tmouse_button_pressed(env->ms, GLFW_MOUSE_BUTTON_RIGHT))) {
        gdata->connection->is_closing = true;
        gdata->restart_req = true;
      }

      if (gdata->closed) {
        game_data_reset(env);

        bool auto_reconnect = gdata->restart_req;
#ifdef __ANDROID__
        if (usr->tcontrols.edit_mode && !auto_reconnect &&
            !hud_edit_reconnected) {
          auto_reconnect = true;
          hud_edit_reconnected = true;
        }
#endif
        if (auto_reconnect) {
          usr->gdata.conn = CONNECTING;
          glfwSetTime(0);
          server_connect(env);
          gdata->restart_req = false;
        } else {
          usr->gdata.conn = DISCONNECTED;
        }
        gdata->closed = false;
      }

#if defined(__ANDROID__) && VLITHER_DEBUG_LOGS
      // Cheap covariate for captures: BattleDome is not reproducible.
      static int entity_window;
      if (++entity_window >= 240) {
        entity_window = 0;
        __android_log_print(ANDROID_LOG_INFO, "VlitherEntities",
                            "snakes=%d visible=%d foods=%d drawn=%d visited=%d "
                            "preys=%d pdrawn=%d draws=%d",
                            (int)tdarray_length(gdata->data.snakes),
                            gdata->dbg_snakes_visible,
                            (int)tdarray_length(gdata->data.alive_food_slots),
                            gdata->dbg_foods_drawn,
                            gdata->dbg_foods_visited,
                            (int)tdarray_length(gdata->data.preys),
                            gdata->dbg_preys_drawn, env->ctx->draw_calls);
        if (!game_food_check(gdata))
          __android_log_print(ANDROID_LOG_ERROR, "VlitherEntities",
                              "FOOD SLOT INVARIANT FAILED alive=%d pool=%d free=%d",
                              (int)tdarray_length(gdata->data.alive_food_slots),
                              (int)tdarray_length(gdata->data.foods),
                              (int)tdarray_length(gdata->data.free_food_slots));
      }
#endif

      break;
    case DISCONNECTED:
      usr->r->global.bg_opacity = 0;
      usr->r->global.bd_opacity = 0;
      usr->r->global.minimap_opacity = 0;

      gdata->curr_screen = TITLE_SCREEN;
      game_data_reset(env);
      server_poll(env);

      break;
  }
}
