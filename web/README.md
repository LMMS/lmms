# LMMS Web Port (experimental)

This directory is an experimental browser-native implementation track for the `bodriodroid/lmms` fork.

## Status

This is **not yet a port of the complete LMMS application**. It is a first browser prototype used to validate the web interaction and audio path independently of the desktop Qt application.

## Architecture

- UI: semantic HTML, CSS, and JavaScript.
- Audio: Web Audio API, started only after a user gesture.
- Sequencing: browser-side step sequencer prototype.
- Project interchange: JSON prototype format (not LMMS .mmp compatibility yet).
- Future native core: evaluate compiling isolated, portable C++ engine components with Emscripten/WebAssembly.

## Why this is not a direct Qt build

The current upstream tree is a C++20/Qt application with desktop-oriented audio backends and plugin integrations. The current build config also enables platform-specific systems such as ALSA, JACK, PulseAudio, PortAudio, VST, LV2, and SDL. A browser target needs explicit replacements for device I/O, filesystem access, threading, plugin loading, and GUI widgets. Simply adding an Emscripten flag would not produce a working browser DAW.

## Prototype

Open `index.html` from a local HTTP server (recommended) or a static host. Press **Start audio** once to unlock browser audio. The prototype currently provides:

- tempo control;
- 16-step pattern grid;
- play/stop transport;
- basic synthesized kick, snare, and hat voices;
- JSON project export/import.

## Planned milestones

1. Browser audio and sequencing proof of concept.
2. Piano Roll, note events, velocity, and song arrangement model.
3. Mixer graph, gain/pan, and native Web Audio effects.
4. Sample loading and project persistence.
5. Evaluate .mmp import/export compatibility.
6. Selectively port portable C++ DSP modules to WASM.
7. Define a browser-safe plugin ABI; desktop VST/LV2 binaries cannot run directly in a browser.

## Licensing

LMMS is GPL-2.0. Any distributed derivative work based on LMMS must comply with the applicable GPL obligations. Keep notices and attribution intact, mark modifications, and provide corresponding source when distributing binaries. Review each bundled dependency and plugin's own license before including it in a web build.
