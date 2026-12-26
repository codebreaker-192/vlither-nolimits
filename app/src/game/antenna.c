#include "antenna.h"

#include <math.h>

const antenna_skin_data antenna_skins[NUM_DEFAULT_SKINS] = {
    [24] = {{0.125732422f, 0.572265625f, 0.123535156f, 0.141183036f}, 20, 20, -10, -10, 6605031, 1.0f, 0.75f, 0.35f, false, 8},
    [25] = {{0.269775391f, 0.589006696f, 0.085937500f, 0.111328125f}, 20, 20, -5, -10, 5648599, 1.2f, 1.0f, 1.0f, true, 9},
    [37] = {{0.376464844f, 0.604073661f, 0.122070312f, 0.078404018f}, 130, 71, -18, -42, 16738323, 0.42f, 1.0f, 0.5f, true, 9},
    [39] = {{0.501464844f, 0.573939732f, 0.122314453f, 0.137834821f}, 148, 146, -15, -79, 4510975, 0.25f, 1.0f, 0.43f, true, 9},
    [42] = {{0.630126953f, 0.573381696f, 0.113769531f, 0.138950893f}, 100, 107, -8, -53, 8442064, 0.36f, 1.0f, 0.5f, true, 9},
    [45] = {{0.760742188f, 0.573381696f, 0.103759766f, 0.138950893f}, 101, 119, -11.11f, -60, 16728128, 0.33f, 1.0f, 0.6f, true, 9},
    [46] = {{0.876953125f, 0.573660714f, 0.121093750f, 0.138392857f}, 98, 98, -10.78f, -49, 16728128, 0.285f, 1.0f, 0.6f, true, 9},
    [47] = {{0.001708984f, 0.730747768f, 0.121582031f, 0.111049107f}, 120, 95, -13.2f, -48, 6316287, 0.33f, 1.0f, 0.6f, true, 9},
    [48] = {{0.130371094f, 0.716517857f, 0.115478516f, 0.138392857f}, 95, 100, -10.45f, -50, 16728128, 0.3f, 1.0f, 0.8f, true, 9},
    [49] = {{0.251708984f, 0.716238839f, 0.121582031f, 0.138950893f}, 110, 110, -12.1f, -55, 8707327, 0.3f, 1.0f, 0.7f, true, 11},
    [59] = {{0.388183594f, 0.719308036f, 0.097656250f, 0.133928571f}, 100, 121, -20, -70, 16769088, 0.3f, 1.0f, 0.55f, true, 11},
    [62] = {{0.504150391f, 0.715959821f, 0.117675781f, 0.139508929f}, 131, 136, -8, -68, 16761359, 0.25f, 1.0f, 0.43f, true, 9},
    [65] = {{0.658691406f, 0.714843750f, 0.057617188f, 0.138950893f}, 76, 160, -7.6f, -80, 16777215, 0.33f, 1.0f, 0.7f, true, 11},
};

const float ANTENNA_SEG_UV[4] = {0.009277344f, 0.619977679f, 0.106445312f, 0.045758929f};

static float antenna_noise(antenna_chain* c) {
  uint32_t x = c->rng;
  if (!x) x = 0x9e3779b9u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  c->rng = x;
  return (float)(x & 0xFFFFFFu) * (2.0f / 16777216.0f) - 1.0f;
}

void antenna_step(antenna_chain* c, float hx, float hy, float fang, float ssc,
                  int jc, bool wiggle, float phase) {
  float ca = cosf(fang);
  float sa = sinf(fang);
  int last = jc - 1;
  if (last < 1) return;
  if (!c->init) {
    for (int j = 0; j <= last; j++) {
      c->x[j] = hx - ca * (8 + j * 4) * ssc;
      c->y[j] = hy - sa * (8 + j * 4) * ssc;
      c->vx[j] = 0;
      c->vy[j] = 0;
    }
    uint32_t s = ((uint32_t)(int)hx * 73856093u) ^
                 ((uint32_t)(int)hy * 19349663u);
    c->rng = s ? s : 0x9e3779b9u;
    c->init = true;
  }
  c->x[0] = hx - ca * 8 * ssc;
  c->y[0] = hy - sa * 8 * ssc;
  if (wiggle) {
    for (int j = 1; j <= last; j++) {
      c->vx[j] -= 0.3f;
      c->vy[j] += cosf(phase / 23.0f - 7.0f * j / last) * 0.14f;
    }
  }
  for (int j = 1; j <= last; j++) {
    float xx = c->x[j - 1] + antenna_noise(c);
    float yy = c->y[j - 1] + antenna_noise(c);
    float dx = c->x[j] - xx;
    float dy = c->y[j] - yy;
    float len = sqrtf(dx * dx + dy * dy);
    if (len > 0.001f) {
      xx += dx / len * 4 * ssc;
      yy += dy / len * 4 * ssc;
    }
    c->vx[j] += (xx - c->x[j]) * 0.1f;
    c->vy[j] += (yy - c->y[j]) * 0.1f;
    c->x[j] += c->vx[j];
    c->y[j] += c->vy[j];
    c->vx[j] *= 0.88f;
    c->vy[j] *= 0.88f;
    dx = c->x[j] - c->x[j - 1];
    dy = c->y[j] - c->y[j - 1];
    len = sqrtf(dx * dx + dy * dy);
    if (len > 4 * ssc) {
      c->x[j] = c->x[j - 1] + dx / len * 4 * ssc;
      c->y[j] = c->y[j - 1] + dy / len * 4 * ssc;
    }
  }
}

void antenna_draw(bp_renderer* r, antenna_chain* c,
                  const antenna_skin_data* ant, float ox, float oy,
                  float view_x, float view_y, float gsc, float ssc,
                  float alpha) {
  uint32_t sc = ant->seg_color;
  float sr = (sc >> 16 & 255) / 255.0f;
  float sg = (sc >> 8 & 255) / 255.0f;
  float sb = (sc & 255) / 255.0f;
  float seg_h = 20.5f * 0.2f * ssc * gsc;
  int last = ant->jc - 1;
  if (last < 1) return;
  for (int j = 1; j <= last; j++) {
    float x1 = ox + (c->x[j - 1] - view_x) * gsc;
    float y1 = oy + (c->y[j - 1] - view_y) * gsc;
    float x2 = ox + (c->x[j] - view_x) * gsc;
    float y2 = oy + (c->y[j] - view_y) * gsc;
    float dx = x2 - x1;
    float dy = y2 - y1;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 0.001f) continue;
    float ang = atan2f(dy, dx);
    float w = (54.5f / 33.0f) * len;
    float cx = (x1 + x2) * 0.5f;
    float cy = (y1 + y2) * 0.5f;
    bp_renderer_push(
        r, &(bp_instance){{cx - w / 2, cy - seg_h / 2, 0, ang},
                          {ANTENNA_SEG_UV[0], ANTENNA_SEG_UV[1],
                           ANTENNA_SEG_UV[2], ANTENNA_SEG_UV[3]},
                          {sr, sg, sb, alpha * ant->blba},
                          {w, seg_h, 0, 0},
                          1.0f});
  }
  float bx = ox + (c->x[last] - view_x) * gsc;
  float by = oy + (c->y[last] - view_y) * gsc;
  float m = ssc * gsc;
  float w = ant->bulb_w * ant->bsc * m;
  float h = ant->bulb_h * ant->bsc * m;
  if (w <= 0 || h <= 0) return;
  float lx = ant->bulb_ox * ant->bsc * m;
  float ly = ant->bulb_oy * ant->bsc * m;
  float clx = lx + w * 0.5f;
  float cly = ly + h * 0.5f;
  float bang = 0;
  if (ant->abrot) {
    float chain_ang =
        atan2f(c->y[last] - c->y[last - 1], c->x[last] - c->x[last - 1]);
    float vang = chain_ang - c->atba;
    if (vang < 0 || vang >= 2 * PI) vang = fmodf(vang, 2 * PI);
    if (vang < -PI) vang += 2 * PI;
    else if (vang > PI) vang -= 2 * PI;
    c->atba = fmodf(c->atba + vang * 0.15f, 2 * PI);
    bang = c->atba;
  }
  float cs = cosf(bang);
  float sn = sinf(bang);
  float ccx = bx + clx * cs - cly * sn;
  float ccy = by + clx * sn + cly * cs;
  bp_renderer_push(
      r, &(bp_instance){{ccx - w * 0.5f, ccy - h * 0.5f, w, bang},
                        {ant->bulb_uv[0], ant->bulb_uv[1], ant->bulb_uv[2],
                         ant->bulb_uv[3]},
                        {1, 1, 1, alpha * ant->blba},
                        {w, h, 0, 0},
                        1.0f});
}
