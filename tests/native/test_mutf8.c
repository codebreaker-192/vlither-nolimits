#include "test_framework.h"

#include "util/mutf8.h"

static void expect_mutf8(const char* in, const char* expected,
                         size_t expected_len) {
  char out[64];
  size_t needed = mutf8_encode(in, out, sizeof(out));
  ASSERT_EQ_SIZE(expected_len, needed);
  ASSERT_STR_EQ(expected, out);

  // An exact-size buffer must also fit (needed bytes + NUL).
  char exact[64];
  ASSERT_EQ_SIZE(expected_len, mutf8_encode(in, exact, needed + 1));
  ASSERT_STR_EQ(expected, exact);
}

TEST(mutf8_ascii) { expect_mutf8("hola", "hola", 4); }

TEST(mutf8_empty) { expect_mutf8("", "", 0); }

TEST(mutf8_two_byte) {
  // U+00F1 (ñ): C3 B1 in both UTF-8 and Modified UTF-8.
  expect_mutf8("\xC3\xB1", "\xC3\xB1", 2);
}

TEST(mutf8_three_byte) {
  // U+20AC (€): E2 82 AC in both UTF-8 and Modified UTF-8.
  expect_mutf8("\xE2\x82\xAC", "\xE2\x82\xAC", 3);
}

TEST(mutf8_emoji_becomes_surrogate_pair) {
  // U+1F600 (😀) UTF-8 F0 9F 98 80 -> Modified UTF-8 ED A0 BD ED B8 80
  // (UTF-16 surrogate pair D83D DE00, each encoded as 3 bytes).
  expect_mutf8("\xF0\x9F\x98\x80", "\xED\xA0\xBD\xED\xB8\x80", 6);
}

TEST(mutf8_mixed_multibyte) {
  // 'a' + 😀 + ñ
  expect_mutf8("a\xF0\x9F\x98\x80\xC3\xB1",
               "a\xED\xA0\xBD\xED\xB8\x80\xC3\xB1", 1 + 6 + 2);
}

TEST(mutf8_invalid_byte_replaced) {
  expect_mutf8("\xFF", "\xEF\xBF\xBD", 3);  // U+FFFD
}

TEST(mutf8_truncated_sequence_replaced) {
  // A 3-byte lead followed by only one continuation: both bytes are invalid.
  expect_mutf8("\xE2\x82", "\xEF\xBF\xBD\xEF\xBF\xBD", 6);
}

TEST(mutf8_overlong_replaced) {
  expect_mutf8("\xC0\xAF", "\xEF\xBF\xBD", 3);
}

TEST(mutf8_lone_surrogate_replaced) {
  // ED A0 80 decodes to the surrogate D800, which is not a valid scalar.
  expect_mutf8("\xED\xA0\x80", "\xEF\xBF\xBD", 3);
}

TEST(mutf8_truncation_keeps_valid_prefix) {
  char out[4];
  size_t needed = mutf8_encode("a\xF0\x9F\x98\x80", out, sizeof(out));
  ASSERT_EQ_SIZE(7, needed);
  // 'a' fits; the 6-byte surrogate pair is atomic and is dropped whole.
  ASSERT_STR_EQ("a", out);
}

TEST(mutf8_measure_only) {
  ASSERT_EQ_SIZE(6, mutf8_encode("\xF0\x9F\x98\x80", NULL, 0));
}

TEST(mutf8_zero_cap_writes_nothing) {
  char out[1] = {'x'};
  ASSERT_EQ_SIZE(6, mutf8_encode("\xF0\x9F\x98\x80", out, 0));
  ASSERT_EQ_INT('x', out[0]);
}

TEST(mutf8_null_input) {
  char out[8];
  ASSERT_EQ_SIZE(0, mutf8_encode(NULL, out, sizeof(out)));
  ASSERT_STR_EQ("", out);
}
