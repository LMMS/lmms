# LMMS Web — experimental browser workstation

This web target lives in **this fork**, inside `web/`. It is an independent browser implementation track; it does not replace the desktop Qt application or claim to be a complete LMMS port.

## Try it

After GitHub Pages is enabled for this repository, the app is published at:

`https://bodriodroid.github.io/lmms/`

The deployment workflow is `.github/workflows/deploy-web.yml`. It publishes only the contents of `web/` from the `web-port-bootstrap` branch. The root desktop project and its existing build workflows are not used as the Pages artifact.

## Current browser features

- Responsive DAW-style workspace with Song Editor, Piano Roll, Beat + Bassline, and Mixer views.
- Four-bar arrangement with per-track pattern clips.
- Browser-native synth and drum voices through the Web Audio API.
- Tempo, play/stop transport, mute/solo, channel level, and pan.
- Piano Roll note drawing and removal; 16-step drum sequencer.
- Native project save/open as `.lmmsw.json` and Standard MIDI export.
- PWA manifest and service worker for a cached offline app shell after the first visit.

## Current limitations

This is a useful web prototype, **not the full LMMS engine**. It does not yet load desktop `.mmp` projects, samples, SoundFonts, VST/LV2 plugins, or LMMS effect chains. The current browser voices are simple synthesizers. MIDI export contains note/tempo events for the current patterns; it is not audio rendering.

## Architecture and next milestones

1. Keep the browser UI and project model separate from desktop Qt widgets.
2. Add sample loading, automation, richer piano-roll editing, and audio export.
3. Define a compatibility layer and test real `.mmp` parsing before claiming project compatibility.
4. Port only portable DSP components to WebAssembly/Emscripten after dependency and license review.
5. Design a browser-safe plugin interface; desktop VST/LV2 binaries cannot run directly in a browser.

## GitHub Pages setup

The workflow requires the repository's Pages source to be set to **GitHub Actions** in Settings → Pages. The GitHub connector can commit workflow files but does not expose the Pages administration setting. After selecting GitHub Actions once, pushes to `web-port-bootstrap` that touch `web/**` will deploy automatically. The workflow can also be started manually from the Actions tab.

## License

The source project is GPL-2.0. Preserve the applicable license notices and review dependency licenses before distributing a derivative or bundled build.
