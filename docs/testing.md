# Testing strategy

## Project analysis

Vlither No Limits is a native Android game: C/C++ with Vulkan and ImGui, plus a
minimal Java layer (`GameMainActivity`, the JNI bridge that also saves kill
photos). There is no business logic on the JVM, so JUnit, Robolectric, Espresso
or Hilt do not apply. The right layer to verify the JNI boundary is **native C
unit tests running on the Linux host**.

The harness lives in `tests/native/`:

- `test_framework.h` / `test_main.c`: dependency-free mini runner. Every test
  self-registers with `TEST(name)`, and a watchdog (`alarm`) aborts the run if a
  concurrency test deadlocks.
- `fake_jni.h` / `fake_jni.c`: fake `JNIEnv` and `JavaVM` built on the real
  `jni.h` function tables, with call counters and argument capture.

## Running

```bash
cd tests/native
make test        # plain build
make test-asan   # AddressSanitizer + UndefinedBehaviorSanitizer
make test-tsan   # ThreadSanitizer (races and synchronization)
make clean
```

`jni.h` is taken from the NDK (only that header, via `-idirafter`, so the host
libc headers are not shadowed). If the NDK lives somewhere else:

```bash
make test NDK=/path/to/ndk
```

By default it uses `$ANDROID_NDK_HOME`, or the newest NDK under
`$HOME/Android/Sdk/ndk`.

## What each suite covers

| File | Module under test | What it verifies |
|---|---|---|
| `test_mutf8.c` | `app/src/util/mutf8.c` | UTF-8 to Modified UTF-8 conversion: ASCII, 2- and 3-byte sequences, emojis (surrogate pair), mixed input, invalid/truncated/overlong/lone-surrogate sequences, truncation with `cap`, size-only measurement and `NULL` input. |
| `test_text_submit.c` | `app/src/game/text_submit.c` | Cross-thread text queue: roundtrip, latest value wins, truncation to `TEXT_SUBMIT_MAX`, small output buffer, `NULL` arguments, and a concurrent stress test (4 producers x 20,000 submissions + consumer) validated with TSan. |
| `test_jni_env.c` | `app/src/platform/jni_env.c` | `AttachCurrentThread`/`DetachCurrentThread` lifecycle: attach only when the thread is detached, detach exactly once, no detach for already-attached threads, attach/GetEnv failures, null `vm`, and 8 concurrent threads with symmetric attach/detach counters. |
| `test_kill_photo_jni.c` | `app/src/game/kill_photo_jni.c` | Photo handoff to Java with a fake `JNIEnv`: null `cls`, null `GetMethodID` with a pending exception (cleared), null `NewByteArray` at each call, null `NewFloatArray` at each call, no further calls after a failure, all local references released, correct payload on the happy path, `name_count` clamping and a callback exception cleared. |

## Where artifacts live

- Test binaries: `tests/native/build/` (generated; not versioned).
- There are no screenshot tests or image references: the UI is drawn in
  Vulkan/ImGui from C and is out of scope for this suite.

## Android build verification

The refactors keep the app's native build working; verify it with:

```bash
cd android
./gradlew :app:externalNativeBuildDebug --console=plain
```

New `.c` files are picked up automatically because
`android/app/jni/CMakeLists.txt` uses
`file(GLOB_RECURSE ... CONFIGURE_DEPENDS)`.
