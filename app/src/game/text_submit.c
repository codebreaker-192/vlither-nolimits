#include "game/text_submit.h"

#include <pthread.h>
#include <string.h>

typedef struct pending_text_submit {
  bool valid;
  int field;
  char text[TEXT_SUBMIT_MAX];
} pending_text_submit;

static pthread_mutex_t pending_mutex = PTHREAD_MUTEX_INITIALIZER;
static pending_text_submit pending;

void text_submit_queue(int field, const char* text) {
  if (!text) text = "";
  pthread_mutex_lock(&pending_mutex);
  pending.field = field;
  strncpy(pending.text, text, sizeof(pending.text) - 1);
  pending.text[sizeof(pending.text) - 1] = 0;
  pending.valid = true;
  pthread_mutex_unlock(&pending_mutex);
}

bool text_submit_drain(int* field, char* out, size_t cap) {
  pending_text_submit snapshot;
  pthread_mutex_lock(&pending_mutex);
  snapshot = pending;
  pending.valid = false;
  pthread_mutex_unlock(&pending_mutex);
  if (!snapshot.valid) return false;
  if (field) *field = snapshot.field;
  if (out && cap > 0) {
    strncpy(out, snapshot.text, cap - 1);
    out[cap - 1] = 0;
  }
  return true;
}
