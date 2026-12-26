# Host unit tests for the JNI-boundary logic.
#
# The units under test are the small, JVM-free modules extracted from the
# Android bridge, so they run on a plain Linux host with gcc. jni.h comes from
# the NDK sysroot (override NDK=... if it lives elsewhere).
#
#   make test        # plain build
#   make test-asan   # AddressSanitizer + UndefinedBehaviorSanitizer
#   make test-tsan   # ThreadSanitizer (text_submit and jni_env races)

CC ?= gcc
# jni.h comes from the NDK sysroot. Override with NDK=/path/to/ndk or export
# ANDROID_NDK_HOME; otherwise the newest NDK under ~/Android/Sdk/ndk is used.
NDK ?= $(or $(ANDROID_NDK_HOME),$(lastword $(sort $(wildcard $(HOME)/Android/Sdk/ndk/*))))
JNI_INC := $(NDK)/toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/include

APP_SRC := ../../app/src

# -idirafter: resolve jni.h from the NDK but keep the host libc headers.
CFLAGS := -std=gnu17 -g -O1 -Wall -Wextra -Werror -pthread \
          -DTJNI_HOST_TEST -idirafter $(JNI_INC) \
          -I. -I$(APP_SRC)
LDFLAGS := -pthread
SAN_FLAGS ?=

UNIT_SRC := \
  $(APP_SRC)/util/mutf8.c \
  $(APP_SRC)/game/text_submit.c \
  $(APP_SRC)/platform/jni_env.c \
  $(APP_SRC)/game/kill_photo_jni.c \
  $(APP_SRC)/network/server_bootstrap.c \
  $(APP_SRC)/game/saved_skins.c

TEST_SRC := \
  test_main.c \
  fake_jni.c \
  test_mutf8.c \
  test_text_submit.c \
  test_jni_env.c \
  test_kill_photo_jni.c \
  test_server_bootstrap.c \
  test_saved_skins.c

SRC := $(UNIT_SRC) $(TEST_SRC)
BIN ?= build/vlither_tests

.PHONY: all test test-asan test-tsan clean

all: test

$(BIN): $(SRC)
	@test -f "$(JNI_INC)/jni.h" || { \
	  echo "jni.h not found: set NDK=/path/to/ndk or ANDROID_NDK_HOME" >&2; exit 1; }
	@mkdir -p $(dir $(BIN))
	$(CC) $(CFLAGS) $(SAN_FLAGS) $(SRC) -o $@ $(LDFLAGS) $(SAN_FLAGS)

test: $(BIN)
	./$(BIN)

test-asan:
	$(MAKE) BIN=build/vlither_tests_asan \
	  SAN_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" test

test-tsan:
	$(MAKE) BIN=build/vlither_tests_tsan SAN_FLAGS="-fsanitize=thread" test

clean:
	rm -rf build
