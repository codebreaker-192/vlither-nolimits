#ifndef REDRAW_H
#define REDRAW_H

#include <thermite.h>

#include "../rendering/bp_renderer.h"

void redraw(tenv* env);
extern const vec4s SEST_UV;
void draw_one_eye(bp_renderer* r, float ex, float ey, float px, float py,
                  float ssc, float gsc, float alpha);

#endif