# Vlither No Limits

Android port of [Vlither](https://github.com/for-loop9/vlither), the Slither.io
client written in C with Vulkan. It adds touch controls, Android-specific
settings and frame pacing tuned for the Android compositor.

This is an unofficial fork: not the official Vlither and not affiliated with
Slither.io.

## Screenshots

![Vlither No Limits](gallery/showcase.jpg)

## Differences from desktop Vlither

- Android platform layer built on GameActivity (SDL was dropped).
- Touch controls: Classic, Joystick and Arrow.
- Skin/HUD editor and Android-focused settings.
- ASTC textures and 50% render scale by default.
- Android frame pacing.

The Thermite engine, the Vulkan renderer and the game protocol are the same as
upstream.

## Building (Android)

Requirements: Android SDK, NDK, JDK 17+, a Vulkan-capable arm64 device.

```bash
cd android
./gradlew :app:assembleRelease
```

Host-side texture packing lives in `tools/` (`texpack` produces the ASTC/BC7
KTX files). Shaders are precompiled into `app/res/shaders/bin` and copied to the
Android assets.

### Textures (manual step)

The KTX files are generated and not tracked; the PNG sources stay in
`app/res/textures`. Build the packer against astcenc (`astcenc` and
`libastcenc-dev` are packaged on Debian/Ubuntu, or build astcenc from source):

```bash
g++ -O2 -std=c++17 -march=native tools/texpack.cpp \
  -I thermite/src/external/stb -I /usr/include \
  -lastcenc -lpthread -lm -o texpack
```

Then pack a texture and copy the result to the Android assets:

```bash
./texpack app/res/textures/icon_bot.png app/res/textures/icon_bot 4x4
cp app/res/textures/icon_bot.astc.ktx \
   android/app/src/main/assets/app/res/textures/
```

Block sizes used in this project: 4x4 for icons and the zoom knob, 6x6 for the
zoom backgrounds, 8x8 for `hotkey_bg` and the big atlas/background. Without the
KTX files the Android build has no textures: the APK assets are ASTC-only.

## Releases

APKs are published on the
[Releases page](https://github.com/codebreaker-192/vlither-nolimits/releases).
The current version is 2.6.6.

## License

Vlither is licensed under the **GNU General Public License v3.0**. This fork
keeps the same license; see [LICENSE](./LICENSE).

Original project: <https://github.com/for-loop9/vlither>

Because this is GPL-3.0, if you distribute the APK you must also make the
corresponding source code available under the same license.

## Disclaimer

All Slither.io game assets, artwork, trademarks and game content are property
of their respective owners. This project is not affiliated with or endorsed by
Slither.io.
