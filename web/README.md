# LMMS WebAssembly port

This branch targets the original LMMS C++/Qt application. It does not use the separate React DAW prototype.

## Build target

- Original LMMS C++20 sources and Qt Widgets UI.
- Qt 6.8.3 for WebAssembly.
- Emscripten 3.1.56 (wasm32).
- SDL2 Emscripten audio backend, routing the existing LMMS AudioEngine callback to browser audio.
- Minimal native LMMS plugin set for the first cross-build: AudioFileProcessor, Kicker, TripleOscillator.
- Bundled libsamplerate, libsndfile (external codecs disabled), and single-precision FFTW, compiled with the same Emscripten toolchain.
- Emscripten side modules for the existing LMMS plugin entry-point ABI.

## Build automation

Workflow: .github/workflows/wasm-build.yml

The workflow configures the repository root with Qt's qt-cmake, compiles the original lmms target, and uploads an artifact named lmms-webassembly. The generated lmms.html, lmms.js, lmms.wasm, runtime files and selected plugin modules are packaged together.

## First WebAssembly milestone

The first milestone is a real cross-compilation of the desktop LMMS sources and Qt interface. Host-specific audio/MIDI backends and desktop plugin hosts (VST, LV2, LADSPA, Carla, etc.) are disabled on this target. SDL2 is used for browser audio. Native Web MIDI integration and browser-specific file handling are separate follow-up tasks.

A successful CMake configure is not counted as a completed port: the build must produce the Qt-generated HTML shell, JavaScript runtime and WebAssembly module, and then be tested in a browser.

## Run

Serve the artifact over HTTP or HTTPS and open lmms.html. Do not use file://; browser WebAssembly loading and Qt resources require an HTTP(S) origin.

## License

LMMS is GPL-2.0-or-later. Preserve upstream notices and review every bundled dependency's license when redistributing the build.