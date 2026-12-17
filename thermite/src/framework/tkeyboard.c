#include "../core/tenv.h"
#include "../util/tdarray.h"
#include "twindow.h"


tkeyboard* tkeyboard_create(twindow* window) {
  (void)window;
  tkeyboard* r = malloc(sizeof(tkeyboard));
  r->keys_pressed = tdarray_create(int);
  r->keys_released = tdarray_create(int);
  r->char_pressed = 0;
  return r;
}

void tkeyboard_update(tkeyboard* keyboard) {
  tdarray_clear(keyboard->keys_pressed);
  tdarray_clear(keyboard->keys_released);
  keyboard->char_pressed = 0;
}

int tkeyboard_key_pressed(tkeyboard* keyboard, int key) {
  return tdarray_find(keyboard->keys_pressed, &key) != -1;
}

void tkeyboard_destroy(tkeyboard* keyboard) {
  tdarray_destroy(keyboard->keys_released);
  tdarray_destroy(keyboard->keys_pressed);
  free(keyboard);
}
