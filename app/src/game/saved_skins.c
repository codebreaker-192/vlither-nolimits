#include "saved_skins.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef TJNI_HOST_TEST
#include <framework/twindow.h>
#endif

#define SAVED_SKINS_FILE "saved_skins.dat"
#define SAVED_SKINS_MAGIC 0x534B4E56u
#define SAVED_SKINS_VERSION 3u

static const char NTL_CG_MAP[NUM_COLOR_GROUPS] = {
    'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', 'a', 's', 'd', 'f', 'g', 'h',
    'j', 'k', 'l', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '1',
    '2', '3', '4', '5', '6', '7', '8', '9', '*', '0', '*', '-', '*', '*'};

static bool is_csv_digits(const char* s) {
  bool has_comma = false;
  bool has_digit = false;
  for (const char* p = s; *p; p++) {
    if (*p == ',')
      has_comma = true;
    else if (*p >= '0' && *p <= '9')
      has_digit = true;
    else
      return false;
  }
  return has_comma && has_digit;
}

static void convert_csv_ids_to_code(const char* src, char* dst, size_t cap) {
  int vals[1024];
  int nvals = 0;
  const char* p = src;
  while (*p && nvals < 1024) {
    if (*p == ',') {
      p++;
      continue;
    }
    int v = 0;
    while (*p >= '0' && *p <= '9') {
      if (v < 1000) v = v * 10 + (*p - '0');
      p++;
    }
    vals[nvals++] = v;
    if (*p == ',') p++;
  }

  size_t out = 0;
  if (nvals >= 10 && vals[0] == 255 && vals[1] == 255 && vals[2] == 255) {
    for (int j = 8; j + 1 < nvals && out + 1 < cap; j += 2) {
      int run = vals[j];
      int cg = vals[j + 1];
      if (run <= 0 || run > 255) continue;
      if (cg < 0 || cg >= NUM_COLOR_GROUPS || NTL_CG_MAP[cg] == '*') continue;
      char ch = NTL_CG_MAP[cg];
      for (int r = 0; r < run && out + 1 < cap; r++) {
        dst[out++] = ch;
      }
    }
  } else {
    for (int j = 0; j < nvals && out + 1 < cap; j++) {
      int cg = vals[j];
      if (cg >= 0 && cg < NUM_COLOR_GROUPS && NTL_CG_MAP[cg] != '*') {
        dst[out++] = NTL_CG_MAP[cg];
      }
    }
  }
  dst[out] = '\0';
}

typedef struct saved_skins_header {
  uint32_t magic;
  uint32_t version;
  uint32_t count;
} saved_skins_header;

static saved_skin g_skins[MAX_SAVED_SKINS];
static int g_count = 0;
static bool g_loaded = false;
#ifndef TJNI_HOST_TEST
static char g_path[512];
#endif

static int b64_val(unsigned char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

static size_t b64_decode(const char* src, size_t len, char* dst,
                         size_t dst_cap) {
  size_t out = 0;
  unsigned int buf = 0;
  int bits = 0;
  for (size_t i = 0; i < len; i++) {
    unsigned char c = (unsigned char)src[i];
    if (c == '=') break;
    int v = b64_val(c);
    if (v < 0) continue;
    buf = (buf << 6) | (unsigned int)v;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      if (out + 1 >= dst_cap) break;
      dst[out++] = (char)((buf >> bits) & 0xFF);
    }
  }
  dst[out] = '\0';
  return out;
}

static int hex_val(unsigned char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static size_t percent_decode(const char* src, size_t len, char* dst,
                             size_t dst_cap) {
  size_t out = 0;
  for (size_t i = 0; i < len && out + 1 < dst_cap; i++) {
    if (src[i] == '%' && i + 2 < len) {
      int hi = hex_val((unsigned char)src[i + 1]);
      int lo = hex_val((unsigned char)src[i + 2]);
      if (hi >= 0 && lo >= 0) {
        dst[out++] = (char)((hi << 4) | lo);
        i += 2;
        continue;
      }
    }
    dst[out++] = src[i];
  }
  dst[out] = '\0';
  return out;
}

static const char* skip_ws(const char* p, const char* end) {
  while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'))
    p++;
  return p;
}

static const char* parse_json_str(const char* p, const char* end, char* out,
                                  size_t cap) {
  if (p >= end || *p != '"') return NULL;
  p++;
  size_t n = 0;
  while (p < end && *p != '"') {
    char ch = *p++;
    if (ch == '\\' && p < end) {
      char esc = *p++;
      if (esc == '"' || esc == '\\' || esc == '/')
        ch = esc;
      else if (esc == 'n')
        ch = '\n';
      else if (esc == 'r')
        ch = '\r';
      else if (esc == 't')
        ch = '\t';
      else
        ch = esc;
    }
    if (out && n + 1 < cap) out[n++] = ch;
  }
  if (p >= end || *p != '"') return NULL;
  if (out) out[n] = '\0';
  return p + 1;
}

static const char* parse_json_int(const char* p, const char* end, int* out) {
  int sign = 1;
  if (p < end && *p == '-') {
    sign = -1;
    p++;
  }
  if (p >= end || *p < '0' || *p > '9') return NULL;
  long long v = 0;
  while (p < end && *p >= '0' && *p <= '9') {
    if (v < 1000000000LL) v = v * 10 + (*p - '0');
    p++;
  }
  if (out) *out = (int)(v * sign);
  return p;
}

static int parse_json_skins(const char* json, size_t len, saved_skin* out,
                            int max_out) {
  const char* p = json;
  const char* end = json + len;
  p = skip_ws(p, end);
  if (p >= end || *p != '[') return 0;
  p++;
  int count = 0;
  while (p < end && count < max_out) {
    p = skip_ws(p, end);
    if (p >= end || *p == ']') break;
    if (*p == ',') {
      p++;
      continue;
    }
    if (*p != '{') break;
    p++;
    saved_skin item;
    memset(&item, 0, sizeof(item));
    item.accessory = NO_ACCESSORY;
    bool has_code = false;
    while (p < end) {
      p = skip_ws(p, end);
      if (p >= end || *p == '}') {
        if (p < end) p++;
        break;
      }
      if (*p == ',') {
        p++;
        continue;
      }
      char key[32];
      p = parse_json_str(p, end, key, sizeof(key));
      if (!p) return count;
      p = skip_ws(p, end);
      if (p >= end || *p != ':') return count;
      p = skip_ws(p + 1, end);
      if (strcmp(key, "s") == 0) {
        char raw_s[2048];
        p = parse_json_str(p, end, raw_s, sizeof(raw_s));
        if (!p) return count;
        if (is_csv_digits(raw_s)) {
          convert_csv_ids_to_code(raw_s, item.code, sizeof(item.code));
        } else {
          strncpy(item.code, raw_s, MAX_SKIN_CODE_LEN);
          item.code[MAX_SKIN_CODE_LEN] = '\0';
        }
        has_code = item.code[0] != '\0';
      } else if (strcmp(key, "c") == 0) {
        int c = -1;
        p = parse_json_int(p, end, &c);
        if (!p) return count;
        item.accessory =
            (c >= 0 && c < NUM_ACCESSORIES) ? (uint8_t)c : NO_ACCESSORY;
      } else if (*p == '"') {
        p = parse_json_str(p, end, NULL, 0);
        if (!p) return count;
      } else {
        while (p < end && *p != ',' && *p != '}') p++;
      }
    }
    if (has_code) out[count++] = item;
  }
  return count;
}

int saved_skins_parse_ntlmod(const char* data, size_t len, saved_skin* out,
                             int max_out) {
  if (!data || len == 0 || !out || max_out <= 0) return 0;
  const char* p = data;
  const char* end = data + len;
  p = skip_ws(p, end);
  if (p >= end) return 0;
  if (*p == '[') return parse_json_skins(p, (size_t)(end - p), out, max_out);

  size_t rem = (size_t)(end - p);
  size_t cap = rem + 1;
  char* buf1 = malloc(cap);
  char* buf2 = malloc(cap);
  int count = 0;
  if (buf1 && buf2) {
    size_t n1 = b64_decode(p, rem, buf1, cap);
    if (n1 > 0 && buf1[0] == '[') {
      count = parse_json_skins(buf1, n1, out, max_out);
    } else if (n1 > 0) {
      size_t n2 = percent_decode(buf1, n1, buf2, cap);
      if (n2 > 0) count = parse_json_skins(buf2, n2, out, max_out);
    }
  }
  free(buf1);
  free(buf2);
  return count;
}

#ifndef TJNI_HOST_TEST
static const char* saved_skins_path(void) {
  if (g_path[0] != '\0') return g_path;
  char* pref = tget_pref_path("vlither", "nolimits");
  if (!pref) return NULL;
  snprintf(g_path, sizeof(g_path), "%s%s", pref, SAVED_SKINS_FILE);
  tfree_file(pref);
  return g_path;
}

static void saved_skins_save(void) {
  const char* path = saved_skins_path();
  if (!path) return;
  size_t size =
      sizeof(saved_skins_header) + (size_t)g_count * sizeof(saved_skin);
  saved_skins_header* hdr = malloc(size);
  if (!hdr) return;
  hdr->magic = SAVED_SKINS_MAGIC;
  hdr->version = SAVED_SKINS_VERSION;
  hdr->count = (uint32_t)g_count;
  if (g_count > 0) {
    memcpy(hdr + 1, g_skins, (size_t)g_count * sizeof(saved_skin));
  }
  tsave_file(path, hdr, size);
  free(hdr);
}

void saved_skins_load(void) {
  if (g_loaded) return;
  g_loaded = true;
  const char* path = saved_skins_path();
  if (!path) return;
  size_t size = 0;
  void* data = tload_file(path, &size);
  if (!data) return;
  if (size >= sizeof(saved_skins_header)) {
    saved_skins_header hdr;
    memcpy(&hdr, data, sizeof(hdr));
    if (hdr.magic == SAVED_SKINS_MAGIC && hdr.version == SAVED_SKINS_VERSION &&
        hdr.count <= MAX_SAVED_SKINS) {
      size_t needed =
          sizeof(hdr) + (size_t)hdr.count * sizeof(saved_skin);
      if (size >= needed) {
        g_count = (int)hdr.count;
        if (g_count > 0) {
          memcpy(g_skins, (const uint8_t*)data + sizeof(hdr),
                 (size_t)g_count * sizeof(saved_skin));
          for (int i = 0; i < g_count; i++) {
            g_skins[i].code[MAX_SKIN_CODE_LEN] = '\0';
          }
        }
      }
    }
  }
  tfree_file(data);
}
#else
static void saved_skins_save(void) {}
void saved_skins_load(void) { g_loaded = true; }
#endif

int saved_skins_count(void) {
  if (!g_loaded) saved_skins_load();
  return g_count;
}

const saved_skin* saved_skins_get(int index) {
  if (!g_loaded) saved_skins_load();
  if (index < 0 || index >= g_count) return NULL;
  return &g_skins[index];
}

int saved_skins_add(const char* code, uint8_t accessory) {
  if (!g_loaded) saved_skins_load();
  if (!code || code[0] == '\0') return -1;
  uint8_t acc = accessory < NUM_ACCESSORIES ? accessory : NO_ACCESSORY;
  for (int i = 0; i < g_count; i++) {
    if (g_skins[i].accessory == acc &&
        strncmp(g_skins[i].code, code, MAX_SKIN_CODE_LEN) == 0) {
      return i;
    }
  }
  if (g_count >= MAX_SAVED_SKINS) return -1;
  int idx = g_count++;
  strncpy(g_skins[idx].code, code, MAX_SKIN_CODE_LEN);
  g_skins[idx].code[MAX_SKIN_CODE_LEN] = '\0';
  g_skins[idx].accessory = acc;
  saved_skins_save();
  return idx;
}

bool saved_skins_set_accessory(int index, uint8_t accessory) {
  if (!g_loaded) saved_skins_load();
  if (index < 0 || index >= g_count) return false;
  uint8_t acc = accessory < NUM_ACCESSORIES ? accessory : NO_ACCESSORY;
  if (g_skins[index].accessory != acc) {
    g_skins[index].accessory = acc;
    saved_skins_save();
  }
  return true;
}

bool saved_skins_remove(int index) {
  if (!g_loaded) saved_skins_load();
  if (index < 0 || index >= g_count) return false;
  for (int i = index; i < g_count - 1; i++) g_skins[i] = g_skins[i + 1];
  g_count--;
  saved_skins_save();
  return true;
}

int saved_skins_import_bytes(const char* data, size_t len) {
  if (!g_loaded) saved_skins_load();
  saved_skin* tmp = malloc((size_t)MAX_SAVED_SKINS * sizeof(saved_skin));
  if (!tmp) return 0;
  int parsed = saved_skins_parse_ntlmod(data, len, tmp, MAX_SAVED_SKINS);
  int added = 0;
  for (int i = 0; i < parsed; i++) {
    int before = g_count;
    if (saved_skins_add(tmp[i].code, tmp[i].accessory) >= 0 &&
        g_count > before) {
      added++;
    }
  }
  free(tmp);
  return added;
}
