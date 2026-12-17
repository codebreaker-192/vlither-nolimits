#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "game/text_submit.h"
#include "test_framework.h"

TEST(text_submit_empty_drain) {
  int field = -1;
  char out[8];
  ASSERT_FALSE(text_submit_drain(&field, out, sizeof(out)));
}

TEST(text_submit_roundtrip) {
  text_submit_queue(1, "15.204.212.200:444");
  int field = -1;
  char out[TEXT_SUBMIT_MAX];
  ASSERT_TRUE(text_submit_drain(&field, out, sizeof(out)));
  ASSERT_EQ_INT(1, field);
  ASSERT_STR_EQ("15.204.212.200:444", out);
  ASSERT_FALSE(text_submit_drain(&field, out, sizeof(out)));
}

TEST(text_submit_latest_wins) {
  text_submit_queue(0, "first");
  text_submit_queue(0, "second");
  int field;
  char out[TEXT_SUBMIT_MAX];
  ASSERT_TRUE(text_submit_drain(&field, out, sizeof(out)));
  ASSERT_STR_EQ("second", out);
}

TEST(text_submit_truncates_to_max) {
  char big[TEXT_SUBMIT_MAX + 100];
  memset(big, 'x', sizeof(big) - 1);
  big[sizeof(big) - 1] = 0;
  text_submit_queue(2, big);
  int field;
  char out[TEXT_SUBMIT_MAX];
  ASSERT_TRUE(text_submit_drain(&field, out, sizeof(out)));
  ASSERT_EQ_SIZE(TEXT_SUBMIT_MAX - 1, strlen(out));
}

TEST(text_submit_small_out_buffer) {
  text_submit_queue(2, "abcdef");
  int field;
  char out[4];
  ASSERT_TRUE(text_submit_drain(&field, out, sizeof(out)));
  ASSERT_STR_EQ("abc", out);
}

TEST(text_submit_null_text) {
  text_submit_queue(0, NULL);
  int field;
  char out[8];
  ASSERT_TRUE(text_submit_drain(&field, out, sizeof(out)));
  ASSERT_STR_EQ("", out);
}

TEST(text_submit_null_out) {
  text_submit_queue(1, "x");
  int field = -1;
  ASSERT_TRUE(text_submit_drain(&field, NULL, 0));
  ASSERT_EQ_INT(1, field);
}

// ---------------------------------------------------------------------------
// Concurrency: producers hammer the queue while a consumer drains it. Under
// -fsanitize=thread this proves the handoff is properly synchronized; the
// watchdog in test_main proves it cannot deadlock.
// ---------------------------------------------------------------------------

#define PRODUCERS 4
#define ITEMS_PER_PRODUCER 20000

static atomic_int producers_left;
static atomic_int consumer_stop;
static atomic_int bad_field;
static atomic_int bad_text;
static atomic_int bad_length;

static void validate(int field, const char* text) {
  if (field < 0 || field >= PRODUCERS) atomic_store(&bad_field, 1);
  if (strncmp(text, "p", 1) != 0) atomic_store(&bad_text, 1);
  if (strlen(text) >= TEXT_SUBMIT_MAX) atomic_store(&bad_length, 1);
}

static void* producer_thread(void* arg) {
  long id = (long)arg;
  char buf[32];
  for (int i = 0; i < ITEMS_PER_PRODUCER; i++) {
    snprintf(buf, sizeof(buf), "p%ld-%d", id, i);
    text_submit_queue((int)id, buf);
  }
  atomic_fetch_sub(&producers_left, 1);
  return NULL;
}

static void* consumer_thread(void* unused) {
  (void)unused;
  int field;
  char out[TEXT_SUBMIT_MAX];
  while (!atomic_load(&consumer_stop)) {
    if (text_submit_drain(&field, out, sizeof(out))) validate(field, out);
    else sched_yield();
  }
  return NULL;
}

TEST(text_submit_concurrent_no_race_no_deadlock) {
  pthread_t producers[PRODUCERS];
  pthread_t consumer;
  atomic_store(&producers_left, PRODUCERS);
  atomic_store(&consumer_stop, 0);
  atomic_store(&bad_field, 0);
  atomic_store(&bad_text, 0);
  atomic_store(&bad_length, 0);

  ASSERT_EQ_INT(0, pthread_create(&consumer, NULL, consumer_thread, NULL));
  for (long i = 0; i < PRODUCERS; i++)
    ASSERT_EQ_INT(0, pthread_create(&producers[i], NULL, producer_thread,
                                    (void*)i));
  for (int i = 0; i < PRODUCERS; i++) pthread_join(producers[i], NULL);

  // Drain whatever is left while the consumer keeps running, then stop it.
  int field;
  char out[TEXT_SUBMIT_MAX];
  while (text_submit_drain(&field, out, sizeof(out))) validate(field, out);
  atomic_store(&consumer_stop, 1);
  pthread_join(consumer, NULL);

  ASSERT_EQ_INT(0, atomic_load(&bad_field));
  ASSERT_EQ_INT(0, atomic_load(&bad_text));
  ASSERT_EQ_INT(0, atomic_load(&bad_length));
}
