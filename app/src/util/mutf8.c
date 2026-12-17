#include "util/mutf8.h"

#include <stdint.h>
#include <string.h>

size_t mutf8_encode(const char* in, char* out, size_t cap) {
  if (!in) in = "";
  const unsigned char* s = (const unsigned char*)in;
  size_t len = strlen(in);
  size_t needed = 0;
  size_t o = 0;

  for (size_t i = 0; i < len;) {
    unsigned char b = s[i];
    uint32_t cp = 0xFFFD;
    size_t n = 1;
    if (b < 0x80) {
      cp = b;
    } else if ((b & 0xE0) == 0xC0 && i + 1 < len && (s[i + 1] & 0xC0) == 0x80) {
      cp = ((uint32_t)(b & 0x1F) << 6) | (s[i + 1] & 0x3F);
      n = 2;
      if (cp < 0x80) cp = 0xFFFD;
    } else if ((b & 0xF0) == 0xE0 && i + 2 < len &&
               (s[i + 1] & 0xC0) == 0x80 && (s[i + 2] & 0xC0) == 0x80) {
      cp = ((uint32_t)(b & 0x0F) << 12) |
           ((uint32_t)(s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F);
      n = 3;
      if (cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF)) cp = 0xFFFD;
    } else if ((b & 0xF8) == 0xF0 && i + 3 < len &&
               (s[i + 1] & 0xC0) == 0x80 && (s[i + 2] & 0xC0) == 0x80 &&
               (s[i + 3] & 0xC0) == 0x80) {
      cp = ((uint32_t)(b & 0x07) << 18) |
           ((uint32_t)(s[i + 1] & 0x3F) << 12) |
           ((uint32_t)(s[i + 2] & 0x3F) << 6) | (s[i + 3] & 0x3F);
      n = 4;
      if (cp < 0x10000 || cp > 0x10FFFF) cp = 0xFFFD;
    }
    i += n;

    char encoded[6];
    size_t encoded_len;
    if (cp == 0) {
      encoded[0] = (char)0xC0;
      encoded[1] = (char)0x80;
      encoded_len = 2;
    } else if (cp <= 0x7F) {
      encoded[0] = (char)cp;
      encoded_len = 1;
    } else if (cp <= 0x7FF) {
      encoded[0] = (char)(0xC0 | (cp >> 6));
      encoded[1] = (char)(0x80 | (cp & 0x3F));
      encoded_len = 2;
    } else if (cp <= 0xFFFF) {
      encoded[0] = (char)(0xE0 | (cp >> 12));
      encoded[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
      encoded[2] = (char)(0x80 | (cp & 0x3F));
      encoded_len = 3;
    } else {
      uint32_t v = cp - 0x10000;
      uint32_t units[2] = {0xD800 + (v >> 10), 0xDC00 + (v & 0x3FF)};
      for (int u = 0; u < 2; u++) {
        encoded[u * 3 + 0] = (char)(0xE0 | (units[u] >> 12));
        encoded[u * 3 + 1] = (char)(0x80 | ((units[u] >> 6) & 0x3F));
        encoded[u * 3 + 2] = (char)(0x80 | (units[u] & 0x3F));
      }
      encoded_len = 6;
    }

    if (out && o + encoded_len < cap) {
      memcpy(out + o, encoded, encoded_len);
      o += encoded_len;
    }
    needed += encoded_len;
  }

  if (out && cap > 0) out[o] = 0;
  return needed;
}
