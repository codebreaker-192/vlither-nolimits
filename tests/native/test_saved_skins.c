#include <string.h>

#include "game/saved_skins.h"
#include "test_framework.h"

static void b64_encode(const char* src, size_t len, char* dst) {
  static const char tbl[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  size_t i = 0, o = 0;
  while (i < len) {
    unsigned int a = (unsigned char)src[i++];
    unsigned int b = i < len ? (unsigned char)src[i++] : 0;
    unsigned int c = i < len ? (unsigned char)src[i++] : 0;
    unsigned int triple = (a << 16) | (b << 8) | c;
    dst[o++] = tbl[(triple >> 18) & 0x3F];
    dst[o++] = tbl[(triple >> 12) & 0x3F];
    dst[o++] = (i - 1 > len) ? '=' : tbl[(triple >> 6) & 0x3F];
    dst[o++] = (i > len) ? '=' : tbl[triple & 0x3F];
  }
  dst[o] = '\0';
}

TEST(saved_skins_parse_plain_json) {
  const char* json = "[{\"s\":\"aaabbb\",\"t\":1,\"c\":3},{\"s\":\"cccddd\",\"t\":2,\"c\":-1}]";
  saved_skin out[4];
  int n = saved_skins_parse_ntlmod(json, strlen(json), out, 4);
  ASSERT_EQ_INT(2, n);
  ASSERT_STR_EQ("aaabbb", out[0].code);
  ASSERT_EQ_INT(3, out[0].accessory);
  ASSERT_STR_EQ("cccddd", out[1].code);
  ASSERT_EQ_INT(NO_ACCESSORY, out[1].accessory);
}

TEST(saved_skins_parse_b64_urlencoded) {
  const char* enc =
      "%5B%7B%22s%22%3A%22255%2C255%2C255%2C0%2C0%2C0%2C12%2C34%2C2%2C0%2C3%2C1%22%2C%22t%22%3A-1%2C%22c%22%3A5%7D%5D";
  char b64[256];
  b64_encode(enc, strlen(enc), b64);
  saved_skin out[4];
  int n = saved_skins_parse_ntlmod(b64, strlen(b64), out, 4);
  ASSERT_EQ_INT(1, n);
  ASSERT_STR_EQ("zzxxx", out[0].code);
  ASSERT_EQ_INT(5, out[0].accessory);
}

TEST(saved_skins_add_dedup_and_remove) {
  int i1 = saved_skins_add("abc111", 2);
  int i2 = saved_skins_add("abc111", 2);
  int i3 = saved_skins_add("def222", NO_ACCESSORY);
  ASSERT_TRUE(i1 >= 0);
  ASSERT_EQ_INT(i1, i2);
  ASSERT_TRUE(i3 > i1);
  ASSERT_TRUE(saved_skins_remove(i3));
  ASSERT_TRUE(saved_skins_remove(i1));
}

TEST(saved_skins_set_accessory_updates_and_validates) {
  int idx = saved_skins_add("zzz123", NO_ACCESSORY);
  ASSERT_TRUE(idx >= 0);
  ASSERT_TRUE(saved_skins_set_accessory(idx, 7));
  const saved_skin* sv = saved_skins_get(idx);
  ASSERT_TRUE(sv != NULL);
  ASSERT_EQ_INT(7, sv->accessory);
  ASSERT_TRUE(saved_skins_set_accessory(idx, NUM_ACCESSORIES));
  sv = saved_skins_get(idx);
  ASSERT_EQ_INT(NO_ACCESSORY, sv->accessory);
  ASSERT_TRUE(!saved_skins_set_accessory(-1, 1));
  ASSERT_TRUE(!saved_skins_set_accessory(idx + 10, 1));
  ASSERT_TRUE(saved_skins_remove(idx));
}
