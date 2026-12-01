# LMMS Web — browser workstation

This is the web implementation inside **this fork**: `bodriodroid/lmms`. The goal is an LMMS-style browser DAW interface with a separate web runtime, while the original desktop Qt project remains intact.

## Stack

- **Vite + React + TypeScript** — application shell, UI components, development server, and production bundling.
- **Tailwind CSS v4** — utility styling, alongside a desktop-inspired LMMS theme.
- **Web Audio API + AudioWorklet** — browser audio graph and low-latency instrument voice processing on the audio rendering thread.
- **IndexedDB** — local project database; sessions remain in the user's browser.
- **Web MIDI API** — optional MIDI input devices where the browser supports the API and the user grants permission.
- **GitHub Pages + GitHub Actions** — build `web/` and publish the generated `web/dist/` directory.

## UI

The interface follows the familiar LMMS workstation organization: application menus and transport at the top, instrument/preset/project browser on the left, and central Song Editor, Beat+Bassline, Piano Roll, and FX Mixer work areas. The web UI uses its own CSS and original icon treatment; it does not copy desktop binary resources.

## Current features

- Song Editor with four-bar clip toggles.
- Piano Roll: add/remove notes by clicking pitch/time cells.
- Beat+Bassline: 16-step kick, snare, and hi-hat lanes.
- FX Mixer: per-track level, pan, and mute.
- Web Audio playback with AudioWorklet synth voices.
- IndexedDB save/load/delete for local projects.
- JSON project import/export (`.lmmsw.json`).
- Web MIDI input connection where supported.
- Responsive layout for desktop and smaller screens.
- PWA app shell caching after first successful load.

## Limitations

This is still an experimental web workstation, not the complete LMMS desktop engine. It does not yet load desktop `.mmp` projects, samples, SoundFonts, VST/LV2 plugins, or native LMMS effect chains. Browser MIDI support varies by browser and device; Web MIDI also requires a secure context such as HTTPS. The current audio engine is a small browser-native synthesizer, not a WebAssembly port of the LMMS DSP engine.

## Run locally

Use Node.js 20.19+ (or a compatible newer release):

```bash
cd web
npm install
npm run dev
```

Production build:

```bash
npm run build
npm run preview
```

## GitHub Pages

The workflow `.github/workflows/deploy-web.yml` builds the Vite app and uploads only `web/dist`. In the repository's **Settings → Pages**, set the Pages source to **GitHub Actions**. The workflow deploys from `web-port-bootstrap`; the expected project site is `https://bodriodroid.github.io/lmms/`.

## License

The source project is GPL-2.0. Preserve the applicable notices and review every dependency license before distributing a derivative or bundled build.
