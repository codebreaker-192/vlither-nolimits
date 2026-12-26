#include <stdio.h>
#include <string.h>

#include "network/server_bootstrap.h"
#include "test_framework.h"

static void encode_byte(unsigned char b, char* out, int* pos, int* cav) {
  unsigned char nibbles[2] = {(unsigned char)((b >> 4) & 0xF),
                              (unsigned char)(b & 0xF)};
  for (int i = 0; i < 2; i++) {
    int c = (nibbles[i] + *cav) % 26;
    out[(*pos)++] = (char)('a' + c);
    *cav = (*cav + 7) % 26;
  }
}

static int encode_record(unsigned char active_byte, const unsigned char ip[4],
                         int port, int ac, unsigned char cluster, int sid,
                         char* out, int pos, int* cav) {
  unsigned char rec[28];
  memset(rec, 0, sizeof(rec));
  rec[0] = active_byte;
  rec[1] = ip[0];
  rec[2] = ip[1];
  rec[3] = ip[2];
  rec[4] = ip[3];
  rec[21] = (unsigned char)((port >> 8) & 0xFF);
  rec[22] = (unsigned char)(port & 0xFF);
  rec[23] = (unsigned char)((ac >> 8) & 0xFF);
  rec[24] = (unsigned char)(ac & 0xFF);
  rec[25] = cluster;
  rec[26] = (unsigned char)((sid >> 8) & 0xFF);
  rec[27] = (unsigned char)(sid & 0xFF);
  for (int i = 0; i < 28; i++) encode_byte(rec[i], out, &pos, cav);
  return pos;
}

TEST(server_bootstrap_envelope_extracts_chunk3) {
  const char* raw = "3|abc2|xy5|aBCDE";
  const char* chunk = NULL;
  size_t len = 0;
  ASSERT_EQ_INT(1, server_bootstrap_parse_envelope(raw, strlen(raw), &chunk, &len));
  ASSERT_EQ_SIZE(5, len);
  ASSERT_TRUE(memcmp(chunk, "aBCDE", 5) == 0);
}

TEST(server_bootstrap_envelope_rejects_bad_input) {
  const char* chunk = NULL;
  size_t len = 0;
  ASSERT_EQ_INT(0, server_bootstrap_parse_envelope(NULL, 0, &chunk, &len));
  ASSERT_EQ_INT(0, server_bootstrap_parse_envelope("3|abc2|xy", 9, &chunk, &len));
  ASSERT_EQ_INT(0, server_bootstrap_parse_envelope("9|abc", 5, &chunk, &len));
  ASSERT_EQ_INT(0, server_bootstrap_parse_envelope("x|abc", 5, &chunk, &len));
}

TEST(server_bootstrap_decode_filters_active_and_inactive) {
  char payload[256];
  int pos = 0;
  int cav = 0;
  payload[pos++] = 'a';
  const unsigned char ip1[4] = {15, 204, 212, 200};
  const unsigned char ip2[4] = {57, 128, 20, 155};
  pos = encode_record(10, ip1, 444, 50, 3, 7870, payload, pos, &cav);
  pos = encode_record(30, ip2, 475, 10, 7, 3603, payload, pos, &cav);
  payload[pos] = '\0';

  bootstrap_server servers[4];
  int active_count = server_bootstrap_decode_ipfile(payload, (size_t)pos,
                                                    servers, 4, true);
  ASSERT_EQ_INT(1, active_count);
  ASSERT_EQ_INT(7870, servers[0].id);
  ASSERT_EQ_INT(444, servers[0].port);
  ASSERT_EQ_INT(3, servers[0].cluster);
  ASSERT_EQ_INT(50, servers[0].ac);
  ASSERT_TRUE(servers[0].active);
  ASSERT_STR_EQ("15.204.212.200", servers[0].ip);

  int all_count = server_bootstrap_decode_ipfile(payload, (size_t)pos, servers,
                                                 4, false);
  ASSERT_EQ_INT(2, all_count);
  ASSERT_EQ_INT(3603, servers[1].id);
  ASSERT_EQ_INT(475, servers[1].port);
  ASSERT_EQ_INT(7, servers[1].cluster);
  ASSERT_FALSE(servers[1].active);
  ASSERT_STR_EQ("57.128.20.155", servers[1].ip);
}

TEST(server_bootstrap_parse_end_to_end) {
  char payload[128];
  int pos = 0;
  int cav = 0;
  payload[pos++] = 'b';
  const unsigned char ip[4] = {23, 29, 125, 178};
  pos = encode_record(26, ip, 443, 12, 1, 9259, payload, pos, &cav);
  payload[pos] = '\0';

  char envelope[256];
  int n = snprintf(envelope, sizeof(envelope), "1|x1|y%d|%s", pos, payload);
  bootstrap_server servers[2];
  int count = server_bootstrap_parse(envelope, (size_t)n, servers, 2, true);
  ASSERT_EQ_INT(1, count);
  ASSERT_EQ_INT(9259, servers[0].id);
  ASSERT_EQ_INT(443, servers[0].port);
  ASSERT_EQ_INT(1, servers[0].cluster);
  ASSERT_STR_EQ("23.29.125.178", servers[0].ip);
}
