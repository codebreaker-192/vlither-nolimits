#ifndef GAME_TEXT_SUBMIT_H
#define GAME_TEXT_SUBMIT_H

#include <stdbool.h>
#include <stddef.h>

#define TEXT_SUBMIT_MAX 512

void text_submit_queue(int field, const char* text);

bool text_submit_drain(int* field, char* out, size_t cap);

#endif
