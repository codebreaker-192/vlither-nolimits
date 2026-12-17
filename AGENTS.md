# AGENTS.md

## Testing

Native host unit tests live in `tests/native/` (JNI-boundary logic extracted
from the Android bridge). Full strategy and per-suite coverage:
[docs/testing.md](docs/testing.md).

```bash
cd tests/native
make test        # plain
make test-asan   # ASan + UBSan
make test-tsan   # ThreadSanitizer
```

Android native build check:

```bash
cd android
./gradlew :app:externalNativeBuildDebug --console=plain
```
