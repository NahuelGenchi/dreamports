# Dreamports native launcher

This folder holds the browserless C launcher ([`docs/NATIVE-LAUNCHER.md`](../docs/NATIVE-LAUNCHER.md)), starting with the versioned C game module ABI header and loader.

Code in `launcher/` is under the [MIT License](LICENSE), matching the Dreamports website. Compiled game modules and console kits in `kit/` and `games/` remain under GPL-3.0-or-later, loaded as separate shared libraries across [`module.h`](module.h). Repository locations and mirror targets live in [`forge.json`](../forge.json) and port progress lives under [`docs/progress/`](../docs/progress/).

## What is in here

| File | Purpose |
| :--- | :--- |
| [`module.h`](module.h) | Versioned C ABI (`DP_MODULE_ABI_VERSION`, currently `2`) shared by direct C modules and `wasm2c`-compiled modules |
| [`loader.h`](loader.h), [`loader.c`](loader.c) | Cross-platform dynamic loader (`dlopen`/`dlsym`/`dlclose` on POSIX, `LoadLibraryA`/`GetProcAddress`/`FreeLibrary` on Windows) with strict ABI version and handshake validation |
| [`gpu.h`](gpu.h), [`gpu.c`](gpu.c) | Console-agnostic 3D draw-list decoder (bounded PS2 GS stream parser and structured GPU frames), primitive expansion, and deterministic perspective-correct C11 software rasterizer |
| [`host/host.h`](host/host.h), [`host/sdl3.c`](host/sdl3.c), [`host/sdl3_gpu.c`](host/sdl3_gpu.c), [`host/gles2.c`](host/gles2.c) | Isolated platform host interface, SDL3 2D/audio/input backend, SDL3 GPU API 3D backend (embedded SPIR-V + MSL), and OpenGL ES 2.0 / handheld backend (`--gpu auto|sdl3|gles2|software`) |
| [`audio.h`](audio.h), [`audio.c`](audio.c) | Standalone lock-free SPSC ring buffer, linear resampler, bounded +/-0.5% dynamic rate controller (~50 ms target, ~200 ms overrun cap), smooth underrun fade/recovery, and gain/mute controls |
| [`disc_hash.h`](disc_hash.h), [`disc_hash.c`](disc_hash.c) | Standalone streaming SHA-1 and disc image hashing (.cue, CSO/ZSO, CHD v3-v5 codecs, ISO, BIN, GCM) matching dreamports.net verification |
| [`copies.h`](copies.h), [`copies.c`](copies.c) | Copy slot verification, multi-file auto-matching, disabled-extras reporting when an optional copy is missing, and atomic remembered-path storage |
| [`profile.h`](profile.h), [`profile.c`](profile.c) | Self-contained profile folder (`saves/`, `copies.tsv`, `controls.tsv`, atomic `settings.tsv`, mode `0600` origin-bound `auth.tsv`), OS path resolution (`--profile`, `DREAMPORTS_PROFILE`, OS defaults), URL validation, legacy copy-store migration, and external save `.sav.bak` guard |
| [`net.h`](net.h), [`net.c`](net.c) | Pure C11 HTTPS client (OpenSSL on Linux, WinHTTP on Windows, `libcurl` on macOS, plain HTTP on loopback only, bounded unauthenticated GET redirects without HTTPS downgrade, 64 MiB cap), non-blocking `127.0.0.1` loopback listener, FIPS 180-4 SHA-256, and OS CSPRNG helpers |
| [`ed25519.h`](ed25519.h), [`ed25519.c`](ed25519.c) | Standalone pure C11 FIPS 180-4 SHA-512 and strict RFC 8032 Ed25519 signature verification (zero external crypto libraries) |
| [`verify.h`](verify.h), [`verify.c`](verify.c) | Built-in Dreamports release public key (`DP_RELEASE_PUBKEY`), verification policy (`--allow-unsigned`, `--trust-pubkey`), and pre-`dlopen` module & pre-parse manifest Ed25519 verification |
| [`downloads.h`](downloads.h), [`downloads.c`](downloads.c) | Account-free signed module downloader with no source it needs: web addresses and plain folders in the player's order (`--source`, kept in the profile's `sources.tsv`), GitHub, Codeberg and `dreamports.net/releases` when none is given, each game's file read from the source that served the signed list, staging into `.staging/`, verifying size + SHA-256 + Ed25519 before atomic install |
| [`downloads_ui.h`](downloads_ui.h), [`downloads_ui.c`](downloads_ui.c) | Pixel-font Get Games screen (`G` / `Get` chip in catalog, `--get-games`) showing `Get`, `Update`, and `Installed` status in Light and Dark themes |
| [`report.h`](report.h), [`report.c`](report.c) | Problem report recorder (pre-session `.sav` snapshot, per-frame button transitions, pure-C11 RFC 1951 `deflate-raw` + Base64 packer, base-36 `held` encoding), atomic `<profile>/reports/` replayable files, and explicit player-triggered `POST /api/reports` sender |
| [`report_ui.h`](report_ui.h), [`report_ui.c`](report_ui.c) | Pixel-font Report a problem screen (`F9` during play, `R`/Report chip in catalog) with the four fixed reasons, plain privacy promise, Save as file, Send report, and Back |
| [`viewer.h`](viewer.h), [`viewer.c`](viewer.c) | Pure-C11 in-memory copy decoder for console headers, tile sheets (2bpp/4bpp/8bpp with scanned BGR555 palettes), PS1 TIM textures, VAG/BRR/CD-DA/PCM audio, and optional `dp_module_assets` without writing assets to disk |
| [`viewer_ui.h`](viewer_ui.h), [`viewer_ui.c`](viewer_ui.c) | Pixel-font split-pane Asset Viewer (`V`/Assets from catalog or setup, `F10` during play) with scrollable Facts, zoomable/pannable Pictures, and playable Sound clips |
| [`media.h`](media.h), [`media.c`](media.c) | Pure-C11 PNG decoder (all 5 color types and scanline filters, CRC-32 and Adler-32 verified) and real capture still/clip loader (numbered frames, strips, `--media-dir` share stills; never draws fake game art) |
| [`mark.h`](mark.h), [`mark.c`](mark.c) | La Plata dolphin mark rasterizer (`Leap`/`Jump`/`Sleep` poses × `Deep`/`Soft`/`Lagoon` colours in Light and Dark palettes), the `Pixels`/`Power`/`Dive` transitions and Calm's fade, each move at the site's length, shapes and curves: the menu's half as whole frames (`dp_transition_render()`) and the game's half as a layer with alpha (`dp_transition_layer()`), which the host lays over a running game as its cover (`dp_host_set_cover()`, checked by [`test_cover.c`](test_cover.c) in a hidden window), and UI menu chime synthesis |
| [`touch_ui.h`](touch_ui.h), [`touch_ui.c`](touch_ui.c) | On-screen Android/touch Xbox controller overlay (exact Dreamports palette, solid-then-alpha compositing with `.covers` fading, safe-area and portrait integer game fitting, 60°/30°/10% D-pad, 16-finger tracking, `Select + Start` Menu combo, controller step-aside, and NDS lower-screen coexistence) |
| [`sync.h`](sync.h), [`sync.c`](sync.c) | Off-by-default profile sync: loopback PKCE browser sign-in, device-code sign-in, bidirectional earliest-timestamp `achievements.jsonl` union sync, `401` token clearing, and zero-network guarantees when disabled |
| [`profile_archive.h`](profile_archive.h), [`profile_archive.c`](profile_archive.c) | Portable single-file `.dpprofile` archive export and security-hardened non-destructive import (strict privacy allowlist excluding `copies.tsv`/backups/`auth.tsv`/tokens/symlinks, whole-archive SHA-1 digest, `.sav.bak` save preservation, and `achievements.jsonl` union-merge) |
| [`controls.h`](controls.h), [`controls.c`](controls.c) | Remappable per-console keyboard and Xbox-layout gamepad bindings matching `kit/consoles.js` defaults, conflict swapping, reset to defaults, and atomic `<profile>/controls.tsv` persistence |
| [`theme.h`](theme.h), [`theme.c`](theme.c) | Dreamports Light and Dark RGBA palettes matching `src/styles/global.css` (`--page`, `--paper`, `--hover`, `--line`, `--sky`, `--blue`, `--ink`, `--dim`, `--act`) and `System`/`Light`/`Dark` resolution against the OS preference |
| [`font.h`](font.h), [`font.c`](font.c), [`ui_draw.h`](ui_draw.h), [`ui_draw.c`](ui_draw.c), [`labels_bg.h`](labels_bg.h), [`labels_bg.c`](labels_bg.c) | Native-resolution Monocraft pixel typography (`monocraft_font.h`: the four sizes every screen began with, each letter a whole number of pixels wide, and after them the sizes of the screens brought over from the site, each letter's width kept to a 64th of a pixel, with each size's ascent and descent as a browser lays a line out, so `dp_font_line_top` puts a line where the site's stands), the corner buttons, the sound's status and the focus ring every screen shares, sky-glow page background cache, 2px notched frames, switches, segmented controls, pixel keycaps/icons drawn at a whole scale or to fit a size (`systems_icons.h`), the site's game page icons for extras and how a game is played (`pixel_icons.h`, Pixelarticons, MIT) and its trophy, and floating cartridge label wall (`labels_bg`), driven by [`tools/gen-ui-assets.mjs`](tools/gen-ui-assets.mjs) |
| [`controls_ui.h`](controls_ui.h), [`controls_ui.c`](controls_ui.c) | Native-resolution interactive Controls screen matching `dreamports.net` with per-button Keyboard and Controller columns, live input capture, wheel scroll, Reset defaults, and bottom-left `[Esc <-]` ViewBar |
| [`catalog.h`](catalog.h), [`catalog.c`](catalog.c) | Shared-library directory discovery, safe `entry.md` YAML frontmatter parser, ABI-mismatch warning isolation, and strict C-module extras filtering (no JavaScript-only extras), and each game's proof read from its own folder (`dp_proof_read`): code ported in the version a player plays first, which makes a game early under half, and whether anything is left to do, which gives it its place in Make, with titles ordered as the site's row orders them |
| [`catalog_ui.h`](catalog_ui.h), [`catalog_ui.c`](catalog_ui.c) | Native-resolution `dreamports.net` catalog UI with `Dreamports`/`Make` carousel tabs, as the site's: Make holds the Dreamports being made, and Dreamports leaves the early ones out until Settings show them, Systems -> Games drilldown even with one system, floating cartridge label backdrop, corner sound/search/trophies/ViewBar `[Esc <-]` controls, and each game's page as the site's: its picture, the box to tick and Play on one side, and on the other its name, Extras with a switch for each the launcher can turn on, Achievements and The game, with Change controls, Assets and Report a problem as links |
| [`achievements.h`](achievements.h), [`achievements.c`](achievements.c) | Append-only `<profile>/achievements.jsonl` unlock log with strict ID checks, earliest-timestamp deduplication, corrupt/truncated line resilience, and `Beaten`/`Mastered` status |
| [`achievements_ui.h`](achievements_ui.h), [`achievements_ui.c`](achievements_ui.c) | Native-resolution Trophies screen with meter bar, earned dates, wheel scroll, and ViewBar `[Esc <-]`, plus non-destructive unlock toast banner |
| [`settings_ui.h`](settings_ui.h), [`settings_ui.c`](settings_ui.c) | The site's Settings card (`SettingsCard.astro`) at the window's own size: its column, title, rows, switches, choices and big logo with its pose and colour, then the launcher's own rows (sound, scaling, touch buttons' opacity, controls, `.dpprofile` export and import, syncing) drawn the same way, the note and Forget my choices under the box, the logo and sound in the top corners and Back in the bottom bar, the whole page moving as one with focus shown once a key is pressed |
| [`setup_ui.h`](setup_ui.h), [`setup_ui.c`](setup_ui.c) | Native-resolution copy setup screen matching `kit.css` supporting keyboard, gamepad, mouse hover/wheel, drag-and-drop, file picker, Remember, Forget saved, Controls, extra switches, and ViewBar `[Esc <-]` |
| [`main.c`](main.c), [`build.mjs`](build.mjs), [`sdl3.mjs`](sdl3.mjs), [`sign.mjs`](sign.mjs), [`package.mjs`](package.mjs) | CLI and catalog launcher executable (`1280x760` native UI windows alongside `640x400` deterministic headless/dump rendering), build helper (`buildLauncher`, `--module <game>`, `--all-modules`), SHA-256-pinned SDL3 provisioner (`.dreamports/sdl3/`), offline Ed25519 release signing tool, and cross-platform packager (AppImage/Flatpak/`.tar.gz`, Windows NSIS installer/`.zip`, signed macOS `.app`/`.dmg`/`.zip`) |
| [`look.mjs`](look.mjs), [`look/`](look) | The launcher's look kept as pictures: `node launcher/look.mjs` draws each of its own screens as a window of 1280 by 760 shows it (`--ui-size`, no window opened) on a catalog of made-up games and holds it to its reference picture in `look/`, and `--write` keeps a change to the look that is meant. Five of them are taken part way through a movement, a step along the row, the bump at its end, a system's row coming in, and a game's page opening and closing, since the launcher's movements are told by the clock at the site's own lengths and curves (the `MOVE_*` and `PAGE_*` lengths in `catalog_ui.c`) and a headless run counts 16 ms a frame. No browser and no website is part of it |
| [`packaging/`](packaging/icons.mjs) | La Plata dolphin icon generator (`icon_dump.c`, `icons.mjs`), Freedesktop `.desktop` + AppStream metainfo + Flatpak manifest (`net.dreamports.Launcher.yml`), and Windows `.rc`/DPI+UTF-8 manifest/per-user NSIS script (`installer.nsi`) |
| [`android/`](android/build.mjs) | Gradle-free Android APK builder (`build.mjs`, `AndroidManifest.xml`, `DreamportsActivity.java`), 16 KB aligned ELF64 / `DT_NEEDED` verifier, JNI HTTPS bridge, and `android-arm64`/`android-x64` target support |
| [`handhelds/`](handhelds/build.mjs), [`host/vita.c`](host/vita.c), [`host/psp.c`](host/psp.c), [`host/3ds.c`](host/3ds.c) | Per-game native runtime (`handheld_core.{h,c}`, FAT32-safe save/achievements writes, GBA video/audio scaling & setup/pause menus), platform hosts, and `.vpk` / `EBOOT.PBP` / `.3dsx`+`.smdh` packagers for PS Vita, PSP, and Nintendo 3DS |
| [`test_loader.c`](test_loader.c), [`test_gpu.c`](test_gpu.c), [`test_audio.c`](test_audio.c), [`test_copies.c`](test_copies.c), [`test_profile.c`](test_profile.c), [`test_profile_archive.c`](test_profile_archive.c), [`test_sync.c`](test_sync.c), [`test_report.c`](test_report.c), [`test_viewer.c`](test_viewer.c), [`test_look.c`](test_look.c), [`test_touch.c`](test_touch.c), [`test_theme.c`](test_theme.c), [`test_controls.c`](test_controls.c), [`test_catalog.c`](test_catalog.c), [`test_achievements.c`](test_achievements.c), [`test_downloads.c`](test_downloads.c), [`test_handhelds.c`](test_handhelds.c), [`test_overlay_native.c`](test_overlay_native.c) | Headless tests covering ABI handshake/saves, 3D GPU pipelines, pull-based audio resampler, copies/disc hashing/setup UI, profile persistence, `.dpprofile` archive security, sync, problem reports, Asset Viewer, PNG/WebP/Monocraft/catalog/look UI, touch controls, Light/Dark themes, controls, achievements, Ed25519 downloads, handheld SDKs, and `1280x760` native overlay UIs + Inspect ViewBar |

## Building and running

Provision pinned SDL3 into `.dreamports/sdl3/` (or install `libsdl3-dev` on Ubuntu/Debian or point `SDL3_PREFIX` to an existing prefix) and build the launcher binary into `.dreamports/launcher/`:

```bash
node launcher/sdl3.mjs
node launcher/build.mjs
node launcher/build.mjs --module <game>
.dreamports/launcher/dreamports-launcher [--modules-dir <dir>] [--entries-dir <dir>] [--media-dir <dir>] [--profile <dir>] [--theme system|light|dark] [--settings] [--get-games] [--install-game <id>] [--source <url-or-folder>]... [--releases-url <url>] [--trust-pubkey <hex>] [--allow-unsigned] [--export-profile <file>] [--import-profile <file>] [--server-url <url>] [--sync] [--sign-out] [--sync-enable | --sync-disable] [--ui-size <WxH>]
.dreamports/launcher/dreamports-launcher <module> [<copy>...] [--profile <dir>] [--save <path>] [--copies-store <path>] [--achievements-store <path>] [--setup] [--controls] [--achievements] [--viewer] [--viewer-info] [--dump-viewer <path>] [--theme system|light|dark] [--gpu auto|sdl3|gles2|software] [--touch-controls auto|on|off] [--touch-opacity <20..100>] [--window-size <WxH>] [--remember | --no-remember] [--forget-copies] [--start-point <words>] [--optional <slot>=<path>] [--extra <id>=0|1] [--save-report <reason> <path>] [--send-report <reason>] [--integer-scale] [--volume <0..2>] [--mute] [--allow-unsigned] [--trust-pubkey <hex>]
```

Cross-platform builds share the same commands on Linux (`x86_64`, `arm64`), macOS (`arm64` Apple Clang), Windows (`x64` MinGW GCC via `w64devkit`, copying `SDL3.dll` beside the executable), and Android (`arm64-v8a` / `x86_64` via `node launcher/android/build.mjs --verify`): `buildLauncher` checks `SDL3_PREFIX`, `.dreamports/sdl3/`, and `pkg-config sdl3` in order, and `buildModule` emits `.so`, `.dylib`, or `.dll` shared libraries.

## Packaging

Run `node launcher/package.mjs --out .dreamports/packages --verify` to build self-contained packages, generate `SHA256SUMS`, and execute the packaged app headlessly:

- **Linux (`x64`, `arm64`)** produces `Dreamports-linux-<arch>.AppImage` (using SHA-256-pinned `type2-runtime` `20251108`, `$ORIGIN/../lib` rpath, and bundled `libSDL3.so.0`) plus `Dreamports-linux-<arch>.tar.gz` and the Flatpak manifest at [`packaging/net.dreamports.Launcher.yml`](packaging/net.dreamports.Launcher.yml).
- **Windows (`x64`)** produces the per-user installer `Dreamports-Setup-x64.exe` (`RequestExecutionLevel user`, preserving `%APPDATA%\Dreamports` on uninstall) and `Dreamports-windows-x64.zip` with embedded La Plata dolphin `.ico` and UTF-8/PerMonitorV2 DPI manifest.
- **macOS (`arm64`)** builds `Dreamports.app` with bundled `@rpath/libSDL3.0.dylib`, signs via `codesign` (ad-hoc `-` by default, or `MACOS_SIGN_IDENTITY` with hardened runtime and optional `MACOS_NOTARY_PROFILE` notarization), and emits `Dreamports-macos-arm64.dmg` and `.zip`.

## Handheld per-game builds (PS Vita, PSP, Nintendo 3DS)

Build one standalone package per direct-C Game Boy Advance Dreamport (no ROM or game asset is ever bundled; players place their own `.gba` copy in the folder shown on the setup screen):

```bash
node launcher/handhelds/build.mjs --target vita --game sonic-battle [--docker] --verify
node launcher/handhelds/build.mjs --target psp  --game sonic-battle [--docker] --verify
node launcher/handhelds/build.mjs --target 3ds  --game sonic-battle [--docker] --verify
```

Expected copy folders and artifacts on hardware or emulator:
- **PS Vita (`<game>.vpk`)**: `ux0:data/dreamports/<game>/` (960x544 CDRAM RGBA8888, 3x integer scale or fullscreen fit, 48 kHz `sceAudioOut`).
- **PSP (`EBOOT.PBP`)**: `ms0:/PSP/GAME/<game>/` or `ms0:/dreamports/<game>/` (480x272 GU/display 512-stride RGBA8888, Allegrex MIPS32 coroutine stack switch in `kit/c/pause.c`, 44.1 kHz `sceAudio`).
- **Nintendo 3DS (`<game>.3dsx` + `<game>.smdh`)**: `sdmc:/3ds/dreamports/<game>/` (rotated 240x400 BGR8 top screen, 320x240 bottom touch menu for extras/scaling/trophies/save & exit, 32,768 Hz `ndsp` audio).

## Signed modules and key rotation

By default `dp_loader_open` verifies an Ed25519 signature (`<module>.sig`) against the built-in `DP_RELEASE_PUBKEY` (`launcher/verify.h`) before calling `dlopen` or `LoadLibrary`. Locally built test modules require passing `--allow-unsigned` explicitly on the command line (there is no environment variable bypass). Press `G` (or click `Get`) in the Game Catalog to open **Get Dreamports** and install signed releases without an account.

No source of releases is needed, and none counts for more than another: what is trusted is the release key's signature, not where a file came from. A source is a web address (`https://`, or `http://` on this computer) or a plain folder, such as a USB stick, holding the files a release holds: `modules-manifest.json`, `modules-manifest.json.sig`, and each game's file with its `.sig`. `--source <url-or-folder>`, given once for each, sets the player's own list in the order to try them and keeps it in the profile's `sources.tsv`, which a profile's export leaves out as it does `copies.tsv`, since a folder's path names places on the computer. With no list, or after `--source default` forgets it, the launcher tries GitHub, then Codeberg, then `dreamports.net/releases`. A source that can't be reached or has no list is passed over for the next; one whose list is not signed by the release key is passed over and named. A game's file is read from the source that served the list, and from the address written inside the list only when that source is a web address that does not have it. A folder is never left for the web. `--releases-url <url>` still names one address and no other.

To sign releases offline or rotate keys cleanly:

1. Generate a signing keypair outside the repository (`node launcher/sign.mjs --keygen /secure/offline/dir`; `sign.mjs` refuses key paths inside the repository except `.dreamports/tmp/` for automated tests).
2. Update `DP_RELEASE_PUBKEY` in `launcher/verify.h` with the printed 32-byte public key array when rotating release keys, and never commit the private `.key` file.
3. Sign each compiled module (`node launcher/sign.mjs --module <file> --target <triple> --key <keyfile>`) and then generate the signed `modules-manifest.json` and `.sig` (`node launcher/sign.mjs --manifest <dir> --base-url <url> --entries-dir games --key <keyfile>`).

Running with no positional module path opens the Game Catalog screen from `<profile>/modules`, `<exe_dir>/modules`, or `--modules-dir`. Pressing `Esc` during gameplay launched from the catalog shuts down that module, flushes saves, and returns to the catalog; closing the window exits the launcher. Controls can be customized per console from the Game Catalog, from Copy Setup, or with `--controls` and are saved inside `<profile>/controls.tsv`. When remembered copies are already saved for a game, `<copy>` may be omitted in direct mode to launch immediately. Pass `--setup` (or omit required copies interactively) to open the pixel-font copy setup screen where files can be dropped onto the window or chosen per slot.

Default controls follow [`kit/consoles.js`](../kit/consoles.js): arrow keys for directional pad or left stick, `Enter` for Start (and activating UI controls), `Tab` or `LB`/`RB` to switch panes in the catalog, `Backspace` for Select/Mode (and opening Copies/ROMs on the catalog list), `V` (from catalog or setup) or `F10` (during gameplay) for the Asset Viewer (`Q`/`E` parts, `Z` zoom, `[`/`]` pages), `Z`, `X`, `A`, `S`, `C`, `D`, `Q`, `W`, `E`, `R` for face and shoulder inputs, Xbox-layout gamepads (DPAD, left stick, right stick, face buttons, shoulders, triggers), left mouse button for UI and touch screens, `F11` to toggle integer scaling, and `Esc` (or gamepad Guide) to step back to the catalog or exit.

For headless verification without opening a visible window, run with `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy --headless --frames <n> --buttons <path> --dump <frames> --dump-sound <sound>`. The launcher's own screens are drawn at a 640 by 400 fallback in such a run and in every `--dump-<screen>`; `--ui-size <WxH>` draws them as a window of that size would, still with no window, which is what [`look.mjs`](look.mjs) reads.

## ABI handshake and version check

Every loadable game shared library exports one public function named `dp_module_describe`:

```c
int dp_module_describe(uint32_t host_abi_version,
                       uint32_t *out_module_abi_version,
                       const dp_module_api **out_api);
```

When `dp_loader_open` loads a module:

1. It resolves `dp_module_describe` and passes `DP_MODULE_ABI_VERSION`.
2. The module always writes its own `DP_MODULE_ABI_VERSION` to `out_module_abi_version` if non-null, and returns `0` with `*out_api = NULL` if `host_abi_version` does not match.
3. The loader refuses and immediately closes the library if the symbol is missing, the handshake returns `0`, `out_module_abi_version != DP_MODULE_ABI_VERSION`, `api->abi_version != DP_MODULE_ABI_VERSION`, `api->struct_size != sizeof(dp_module_api)`, or any required API callback pointer is `NULL`.
