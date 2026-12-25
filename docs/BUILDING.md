# Building

You need CMake 3.22 or later, Git and a C++17 compiler: Xcode on macOS, Visual Studio 2022 with C++ on Windows. JUCE is
downloaded at a pinned version during configuration.

## macOS

```sh
cmake -S . -B build -G Xcode "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
packaging/macos.sh build/PLLGlitch_artefacts/Release dist
```

For one architecture only, pass just `arm64` or `x86_64`. Signing and notarisation are described in `packaging/macos.sh`.

## Windows

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
iscc /DAppVersion=0.9.0 packaging\windows.iss
```

The last line needs [Inno Setup 6](https://jrsoftware.org/isinfo.php).

## Linux (development only)

```sh
sudo apt install build-essential cmake ninja-build libasound2-dev libfreetype-dev libfontconfig1-dev \
    libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxi-dev libxinerama-dev libxrandr-dev
cmake -S . -B build -G Ninja && cmake --build build
```

The plugin tests need a display; use `xvfb-run` on a server.

## Options

| | |
|---|---|
| `-DPLLGLITCH_BUILD_PLUGIN=OFF` | DSP library, tests and tools only. No JUCE, builds in seconds |
| `-DPLLGLITCH_BUILD_STANDALONE=ON` | Also build an app for playing without a DAW |
| `-DPLLGLITCH_JUCE_PATH=/path` | Use a JUCE checkout you already have |

The plugin is written to `build/PLLGlitch_artefacts/Release/VST3`.

## Tools

```sh
pllglitch-render in.wav out.wav glitch=0.4 confusion=0.3 lockup=0.2 freq=2
pllglitch-di-report take.wav
```

## Releasing

Set the version in `CMakeLists.txt`, update `CHANGELOG.md`, and push. Then either open Actions >
Build > Run workflow on GitHub and tick **Publish**, or push a matching tag such as `v0.9.0`. CI builds, tests and
publishes. Versions below 1.0 are marked as pre-releases.
