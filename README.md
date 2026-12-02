# Songloft for Switch (.nro)

Nintendo Switch homebrew client for a self-hosted **Songloft** server
(https://github.com/songloft-org/songloft). Re-implementation in C++ / libnx / Borealis,
written against the server's Swagger spec v2.12.0 (`/api/v1`).

> ⚠️ **Status: first draft, never compiled.** It was written without a devkitPro toolchain.
> Expect a few compile errors, mostly Borealis API name differences. See "Known risks".

## Features
- Login (JWT access + refresh, auto refresh, tokens saved to `sdmc:/config/songloft/config.json`)
- Home = normal playlists, Radio = radio playlists, Library = all songs (search, local/remote filter, paging)
- Player: play/pause, prev/next, seek ±10 s, repeat-list / repeat-one / shuffle, cover art, synced LRC lyrics
- Reports play events (`POST /songs/{id}/played`) so server play history keeps working
- Settings: MP3 quality (128/192/320), dark/light theme, TLS verification toggle, logout

Not implemented: Bundle (embedded backend) mode, DLNA, JS plugin management, in-app upgrade,
playlist editing, EQ. 

## How audio works
The Switch only decodes **MP3** (minimp3). The server transcodes everything via
`/songs/{id}/play?format=mp3&quality=N` (radio: `radio_transcode=mp3`). **The server needs ffmpeg**
for non-MP3 sources.

## Build
1. Install devkitPro + Switch portlibs, or just use the GitHub Actions workflow
   (push this repo; download the `SongloftSwitch-nro` artifact).
2. `bash scripts/fetch-deps.sh`   # json.hpp, minimp3.h, cacert.pem, Borealis submodule
3. ```
   export DEVKITPRO=/opt/devkitpro
   $DEVKITPRO/portlibs/switch/bin/aarch64-none-elf-cmake -B build -DPLATFORM_SWITCH=ON
   cmake --build build
   ```
4. Copy `build/SongloftSwitch.nro` to `sdmc:/switch/`.

Desktop debug build (UI only): `cmake -B build-pc && cmake --build build-pc`.

## Controls
A select · B back · Y play/pause · L/R prev/next · X play all (lists) · ZL/ZR seek ∓/±10 s (Now Playing)

## Known risks
- Borealis API: `Activity::createContentView`, `setImageFromMem`, `Swkbd::openForText`,
  `Platform::setThemeVariant` are written from memory of the xfangfang fork; adjust to your checkout.
- List responses are parsed tolerantly (`songs`/`playlists`/`items`/`data`); verify against your server.
- Ring buffer / device reopen on sample-rate change is untested on real hardware.
- Licenses: Songloft client is Apache-2.0 (this is an independent reimplementation); minimp3 CC0, json MIT, Borealis Apache-2.0.
