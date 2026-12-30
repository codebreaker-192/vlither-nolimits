#ifndef SAVED_SKINS_H
#define SAVED_SKINS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../constants.h"

#define MAX_SAVED_SKINS 128

typedef struct saved_skin {
  char code[MAX_SKIN_CODE_LEN + 1];
  uint8_t accessory;
} saved_skin;

void saved_skins_load(void);
int saved_skins_count(void);
const saved_skin* saved_skins_get(int index);
int saved_skins_add(const char* code, uint8_t accessory);
bool saved_skins_set_accessory(int index, uint8_t accessory);
bool saved_skins_remove(int index);
int saved_skins_parse_ntlmod(const char* data, size_t len, saved_skin* out,
                             int max_out);
int saved_skins_import_bytes(const char* data, size_t len);

#endif
