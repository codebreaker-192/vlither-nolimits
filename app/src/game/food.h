#ifndef FOOD_H
#define FOOD_H

#include <stdint.h>
#include <stdbool.h>

typedef struct food {
  // Hot fields first: culling reads rx/ry, the instance build reads
  // rad/fr/gfr/gr/cv/cv2 and oef animates gfr/gr/rx/ry/wsp/eaten_fr.
  float rx;
  float ry;
  float rad;
  float fr;
  float gfr;
  float gr;
  float wsp;
  float eaten_fr;
  int cv;
  int cv2;
  bool eaten;

  // Cold: only used when a food is created or in edge cases.
  int id;
  int ebid;
  int sx;
  int sy;
  float xx;
  float yy;
  float rsp;
  float lrrad;
  float sz;

  // Slot-pool bookkeeping (cold).
  bool alive;
  int alive_index;
  int cell;       // grid bucket, -1 when not indexed
  int cell_slot;  // position inside the bucket
} food;

#endif
