#include "server_bootstrap.h"

#include <stdio.h>
#include <string.h>

int server_bootstrap_parse_envelope(const char* raw, size_t len,
                                    const char** out_ip_file,
                                    size_t* out_len) {
  if (!raw || !out_ip_file || !out_len) return 0;
  size_t i = 0;
  size_t chunk_len = 0;
  int chunk_idx = 0;
  while (i < len) {
    unsigned char ch = (unsigned char)raw[i];
    if (ch == '|') {
      chunk_idx++;
      if (i + 1 + chunk_len > len) return 0;
      if (chunk_idx == 3) {
        *out_ip_file = raw + i + 1;
        *out_len = chunk_len;
        return 1;
      }
      i += chunk_len + 1;
      chunk_len = 0;
    } else if (ch >= '0' && ch <= '9') {
      if (chunk_len > (len - (size_t)(ch - '0')) / 10) return 0;
      chunk_len = chunk_len * 10 + (size_t)(ch - '0');
      i++;
    } else {
      return 0;
    }
  }
  return 0;
}

int server_bootstrap_decode_ipfile(const char* s, size_t len,
                                   bootstrap_server* out, int max_out,
                                   bool only_active) {
  if (!s || !out || max_out <= 0 || len <= 1) return 0;

  size_t j = 1;
  int m = 0;
  int n = 0;
  int cv = 0;
  int cav = 0;
  unsigned char ia[4] = {0};
  int ia_len = 0;
  int i6a_len = 0;
  unsigned char pa[2] = {0};
  int pa_len = 0;
  unsigned char aa[2] = {0};
  int aa_len = 0;
  unsigned char clu = 0;
  unsigned char sida[2] = {0};
  int sida_len = 0;
  bool active = false;
  int count = 0;

  while (j < len && count < max_out) {
    int v = ((int)(unsigned char)s[j++] - 97 - cav) % 26;
    if (v < 0) v += 26;
    cv = cv * 16 + v;
    cav = (cav + 7) % 26;
    if (n == 1) {
      if (m == 0) {
        active = cv <= 26;
        m++;
      } else if (m == 1) {
        ia[ia_len++] = (unsigned char)cv;
        if (ia_len == 4) m++;
      } else if (m == 2) {
        i6a_len++;
        if (i6a_len == 16) m++;
      } else if (m == 3) {
        pa[pa_len++] = (unsigned char)cv;
        if (pa_len == 2) m++;
      } else if (m == 4) {
        aa[aa_len++] = (unsigned char)cv;
        if (aa_len == 2) m++;
      } else if (m == 5) {
        clu = (unsigned char)cv;
        m++;
      } else if (m == 6) {
        sida[sida_len++] = (unsigned char)cv;
        if (sida_len == 2) {
          int port = ((int)pa[0] << 8) | (int)pa[1];
          int ac = ((int)aa[0] << 8) | (int)aa[1];
          int sid = ((int)sida[0] << 8) | (int)sida[1];
          if ((!only_active || active) && port > 0 && port <= 65535) {
            bootstrap_server* dst = &out[count++];
            memset(dst, 0, sizeof(*dst));
            dst->id = sid;
            dst->port = port;
            dst->cluster = (int)clu;
            dst->ac = ac;
            dst->active = active;
            snprintf(dst->ip, sizeof(dst->ip), "%u.%u.%u.%u",
                     (unsigned)ia[0], (unsigned)ia[1],
                     (unsigned)ia[2], (unsigned)ia[3]);
          }
          ia_len = 0;
          i6a_len = 0;
          pa_len = 0;
          aa_len = 0;
          sida_len = 0;
          clu = 0;
          m = 0;
        }
      }
      cv = 0;
      n = 0;
    } else {
      n++;
    }
  }
  return count;
}

int server_bootstrap_parse(const char* raw, size_t len, bootstrap_server* out,
                           int max_out, bool only_active) {
  const char* ip_file = NULL;
  size_t ip_file_len = 0;
  if (!server_bootstrap_parse_envelope(raw, len, &ip_file, &ip_file_len))
    return 0;
  return server_bootstrap_decode_ipfile(ip_file, ip_file_len, out, max_out,
                                        only_active);
}
