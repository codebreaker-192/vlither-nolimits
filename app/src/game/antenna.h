#ifndef GAME_ANTENNA_H
#define GAME_ANTENNA_H

#include <stdbool.h>
#include <stdint.h>

#include "../constants.h"
#include "../rendering/bp_renderer.h"

#define ANTENNA_MAX_POINTS 12

typedef struct antenna_chain {
  float x[ANTENNA_MAX_POINTS];
  float y[ANTENNA_MAX_POINTS];
  float vx[ANTENNA_MAX_POINTS];
  float vy[ANTENNA_MAX_POINTS];
  float atba;
  uint32_t rng;
  bool init;
} antenna_chain;

typedef struct antenna_skin_data {
  float bulb_uv[4];
  float bulb_w;
  float bulb_h;
  float bulb_ox;
  float bulb_oy;
  uint32_t seg_color;
  float bsc;
  float blba;
  float atia;
  bool abrot;
  int jc;
} antenna_skin_data;

extern const antenna_skin_data antenna_skins[NUM_DEFAULT_SKINS];
extern const float ANTENNA_SEG_UV[4];

void antenna_step(antenna_chain* c, float hx, float hy, float fang, float ssc,
                  int jc, bool wiggle, float phase);
void antenna_draw(bp_renderer* r, antenna_chain* c,
                  const antenna_skin_data* ant, float ox, float oy,
                  float view_x, float view_y, float gsc, float ssc,
                  float alpha);

#endif
