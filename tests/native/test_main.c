#include <signal.h>
#include <stdio.h>
#include <unistd.h>

#include "test_framework.h"

#define TF_MAX_TESTS 128

static tf_test tests[TF_MAX_TESTS];
static int test_count = 0;

const char* tf_current_test = "";
int tf_failures = 0;

void tf_register_test(const char* name, void (*fn)(void)) {
  if (test_count < TF_MAX_TESTS) tests[test_count++] = (tf_test){name, fn};
}

int main(void) {
  // Watchdog: a deadlock in a stress test aborts instead of hanging forever.
  alarm(120);
  int passed = 0;
  for (int i = 0; i < test_count; i++) {
    tf_current_test = tests[i].name;
    int before = tf_failures;
    tests[i].fn();
    if (tf_failures == before) {
      passed++;
      fprintf(stderr, "PASS %s\n", tests[i].name);
    } else {
      fprintf(stderr, "FAIL %s\n", tests[i].name);
    }
  }
  fprintf(stderr, "\n%d/%d tests passed\n", passed, test_count);
  return passed == test_count ? 0 : 1;
}
