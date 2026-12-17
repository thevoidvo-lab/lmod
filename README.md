# lmod — Hello Log

Native mod Minecraft Bedrock untuk **LeviLauncher for Android** dengan dua layer:

- **[Preloader SDK](https://github.com/LiteLDev/preloader-android)** (`pl::` API) — lifecycle mod
  (`load → enable → disable → unload`) yang dikenali LeviLauncher, plus logger logcat.
- **[Minsa](https://github.com/nexcaise/minsa)** — SDK hooking native (inline/PLT/GOT hook,
  signature scan, vtable, event bus). Dipakai sebagai proof-of-concept: hook `open()` di
  `libc.so` saat mod dimuat.

Dipackaging sebagai `.levipack` dan di-build otomatis oleh GitHub Actions.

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
│       └── MyMod.cpp       # lifecycle + log + MINSA_AUTO_STATIC_HOOK open()
└── .github/workflows/build.yml  # CI: build + package + upload artifact
```

Isi `.levipack` (ZIP):

```text
lmod/
├── manifest.json     # type: preload-native, entry: liblmod.so
├── liblmod.so        # mod kita (RPATH $ORIGIN)
├── libminsa.so       # runtime Minsa, dibundel di folder yang sama
└── config/config.json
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

## Cara kerja hook Minsa

- `MINSA_AUTO_STATIC_HOOK(OpenHook, ...)` membuat registrar static: hook `open()` di
  `libc.so` **terpasang otomatis saat `liblmod.so` di-dlopen** (sebelum `load()` jalan)
  dan **dilepas saat unload**.
- Detour hanya menghitung jumlah panggilan (`gOpenCallCount`) lalu meneruskan ke
  `origin(path, flags)`. Jumlahnya di-log saat `enable()`/`disable()`.
- Logger Minsa (`minsa::io::Logger`) menulis ke **logcat** lewat `ConsoleSink`.

## Baca log

```bash
adb logcat | grep -iE "Hello Log|Minsa"
```

Ekspektasi:
- `Hello Log loaded` + `Minsa mod loaded (libminsa <versi>, arch aarch64)` saat load.
- `open() hook active, N calls intercepted so far` saat enable (N bertambah terus
  karena game banyak memanggil `open()`).

## Catatan & batasan

- ABI saat ini hanya `arm64-v8a`; platform minimum `android-28`.
- Flag link `-Wl,-z,max-page-size=16384` wajib untuk device 16K page.
- SDK di-pin: `preloader-android` tag `0.2.2`, `nexcaise/minsa` commit
  `f1966b88d18725d6a5ffedbba901532771aadc5d` (repo Minsa belum punya tag/release).
- `libminsa.so` dibundel di `.levipack` dan ditemukan lewat RPATH `$ORIGIN`.
  `libminsa.so` hanya bergantung pada libc/liblog/libdl/libm (tanpa libc++), aman di-bundle.
- Hook `open()` di sini **smoke test**: bionic `open()` variadic, detour hanya
  mendeklarasikan `(path, flags)` seperti contoh resmi Minsa. Jangan pakai pola
  ini untuk hook produksi tanpa memahami variadic-nya.
- Minsa tidak men-suspend thread lain saat patching; hook sebaiknya dipasang saat
  target idle (load mod biasanya aman).
- Repo Minsa belum punya LICENSE — aman untuk eksperimen pribadi, berisiko untuk
  distribusi publik.
