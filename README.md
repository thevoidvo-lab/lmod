# lmod — Hello Log

Native mod Minecraft Bedrock untuk **LeviLauncher for Android**, dibangun dengan
[Preloader SDK](https://github.com/LiteLDev/preloader-android) (`pl::` API) dan
dipackaging sebagai `.levipack`.

Mod ini sengaja minimal: lifecycle `load → enable → disable → unload` yang menulis
baris log ke Android logcat (tag mengikuti nama mod). Ini fondasi untuk fitur
hooking di langkah berikutnya.

## Struktur

```text
lmod/
├── CMakeLists.txt          # build .so (arm64-v8a) + packaging .levipack
├── manifest.json.in        # template manifest (configure_file saat build)
├── config/config.json      # config default yang ikut dipackaging
├── src/
│   ├── main.cpp            # PL_REGISTER_MOD(lmod::LMod, ...)
│   └── mod/
│       ├── MyMod.h
│       └── MyMod.cpp       # lifecycle + log
└── .github/workflows/build.yml  # CI: build + package + upload artifact
```

## Build lokal

Butuh Android SDK + NDK `28.2.13676358`, CMake ≥ 3.22, Ninja.

```bash
export ANDROID_HOME=$HOME/Android/Sdk

cmake -S . -B build-arm64-v8a -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_HOME/ndk/28.2.13676358/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-28 \
  -DANDROID_STL=c++_shared

cmake --build build-arm64-v8a --target lmod_package
```

Hasil: `build-arm64-v8a/lmod-0.1.0-arm64-v8a.levipack`.

## Format `.levipack`

ZIP berisi folder `lmod/`:

```text
lmod/
├── manifest.json     # type: preload-native, entry: liblmod.so
├── liblmod.so
└── config/config.json
```

Impor lewat LeviLauncher for Android: **Mods → Add Mod → pilih `.levipack`**.

## Baca log

```bash
adb logcat | grep -i "Hello Log"
```

Ekspektasi: `Hello Log loaded` saat mod load, `Hello Log enabled/disable/unloaded`
sesuai status toggle.

## Catatan

- ABI saat ini hanya `arm64-v8a`; platform minimum `android-28`.
- Flag link `-Wl,-z,max-page-size=16384` wajib untuk device 16K page.
- SDK di-pin ke `preloader-android` tag `0.2.2` via CMake FetchContent.
- Langkah berikutnya (belum digabung): integrasi Minsa untuk hooking (`open()` libc, dst).
