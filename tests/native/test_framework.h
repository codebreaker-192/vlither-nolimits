#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <stdio.h>
#include <string.h>

typedef struct tf_test {
  const char* name;
  void (*fn)(void);
} tf_test;

void tf_register_test(const char* name, void (*fn)(void));

extern const char* tf_current_test;
extern int tf_failures;

// Tests self-register through a constructor, so adding a TEST() to any test
// translation unit is enough.
#define TEST(name)                                                  \
  static void test_##name(void);                                     \
  __attribute__((constructor)) static void tf_register_##name(void) { \
    tf_register_test(#name, test_##name);                            \
  }                                                                 \
  static void test_##name(void)

#define TF_FAIL(fmt, ...)                                           \
  do {                                                              \
    fprintf(stderr, "  FAIL %s (%s:%d): " fmt "\n", tf_current_test, \
            __FILE__, __LINE__, ##__VA_ARGS__);                      \
    tf_failures++;                                                  \
  } while (0)

#define ASSERT_TRUE(cond) \
  do { if (!(cond)) TF_FAIL("expected true: %s", #cond); } while (0)
#define ASSERT_FALSE(cond) \
  do { if (cond) TF_FAIL("expected false: %s", #cond); } while (0)
#define ASSERT_EQ_INT(expected, actual)                                  \
  do {                                                                   \
    long long tf_e_ = (long long)(expected);                              \
    long long tf_a_ = (long long)(actual);                                \
    if (tf_e_ != tf_a_)                                                   \
      TF_FAIL("expected %lld == %lld (%s)", tf_e_, tf_a_, #actual);       \
  } while (0)
#define ASSERT_EQ_SIZE(expected, actual)                                 \
  do {                                                                   \
    size_t tf_e_ = (size_t)(expected);                                    \
    size_t tf_a_ = (size_t)(actual);                                      \
    if (tf_e_ != tf_a_)                                                  \
      TF_FAIL("expected %zu == %zu (%s)", tf_e_, tf_a_, #actual);         \
  } while (0)
#define ASSERT_STR_EQ(expected, actual)                              \
  do {                                                               \
    const char* tf_e_ = (expected);                                   \
    const char* tf_a_ = (actual);                                     \
    if (!tf_e_ || !tf_a_ || strcmp(tf_e_, tf_a_) != 0)                \
      TF_FAIL("expected \"%s\" == \"%s\"", tf_e_ ? tf_e_ : "(null)", \
              tf_a_ ? tf_a_ : "(null)");                              \
  } while (0)

#endif
