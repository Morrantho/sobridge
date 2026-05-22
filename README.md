# sobridge

**sobridge** is a lightweight Linux-native VST3 bridge for running Windows-native VST3 effects inside **Studio One for Linux/Flatpak**.

It presents a native Linux VST3 plug-in to Studio One, starts a Wine-based Windows VST3 worker, and moves realtime audio through a low-overhead shared-memory transport.

> Current target: Studio One Pro 7 Linux Flatpak.  
> Current scope: Windows VST3 **effects**. Instrument/MIDI-heavy workflows may require additional testing.

---

## Features

- Linux-native VST3 shell for Studio One.
- Windows VST3 worker launched through Wine.
- `memfd` shared-memory transport passed to Wine by fd inheritance.
- Async 3-slot audio ring buffer so Studio One's realtime callback does not wait on Wine.
- Separate Wine audio thread and UI/message thread.
- Studio One bitmap UI integration.
- Working bitmap mouse input for `LOAD`, `TOGGLE`, and `RESTART`.
- Toggleable Windows plug-in editor window.
- VST3 project state save/restore for standard plug-ins.
- Latency reporting and UI latency display.
- No release logging or debug I/O in the hot path.
- Single-command release build/install.

---

## Architecture

```text
Studio One Linux audio thread
  -> Linux VST3 bridge
  -> memfd shared transport
  -> Wine worker audio thread
  -> Windows VST3 process()

Studio One bitmap UI
  -> sobridge bitmap renderer
  -> LOAD / TOGGLE / RESTART
  -> Wine worker UI thread
  -> Windows VST3 editor window
```

The bridge intentionally uses an async transport with one block of bridge latency. This avoids blocking Studio One's realtime audio callback on Wine, plugin UI work, or Windows plugin scheduling.

---

## Latency

sobridge reports total latency to Studio One:

```text
total latency = bridge latency + Windows VST3 plugin latency
```

The bridge latency is one host block because of the async ring buffer.

Example at a 128-sample block size:

```text
Bridge: 128 samples
Plugin: 84 samples
Total:  212 samples
```

For live playing, start with a 128-sample Studio One block size. If the project crackles, use 256. For mixing, larger block sizes are fine.

---

## Build and install

### Requirements

- Linux
- Studio One Pro Linux Flatpak, currently expected app ID:

```text
com.presonus.studioapp7
```

- Flatpak SDK matching the Studio One runtime
- Wine
- MinGW-w64 cross compiler:

```sh
x86_64-w64-mingw32-gcc
```

### Install

From the repository root:

```sh
make install
```

`make install` builds both required release artifacts and installs the VST3 bundle into:

```text
~/.vst3/sobridge.vst3
```

It also clears Studio One's plug-in scan cache so Studio One rescans the installed bridge.

### Other targets

```sh
make          # same as make install
make release  # build worker + bridge
make worker   # build Windows Wine worker only
make bridge   # build Linux VST3 bridge only
make clean    # remove build/install artifacts and clear Studio One scan cache
```

Release builds are the normal path. Debug builds are intentionally not part of the default build flow because realtime behavior should be evaluated in release mode.

---

## Usage

1. Build/install with:

```sh
make install
```

2. Start Studio One.
3. Let Studio One rescan plug-ins.
4. Insert **sobridge** as an effect.
5. Click **LOAD** and select a Windows VST3.
6. Use **TOGGLE** to show or hide the Windows editor window.
7. Use **RESTART** to restart the Wine worker if a plug-in gets stuck or crashes.

---

## Project state

sobridge stores state through the normal VST3 host state mechanism. Studio One project files should store:

- selected Windows VST3 path
- Windows VST3 component state blob
- Windows VST3 controller state blob, if provided

Temporary runtime details are not stored in project state:

- memfd file descriptors
- worker PID
- ring-buffer slots
- hover/click UI state
- latency display cache

State restore follows the standard VST3 lifecycle: restore component/controller state before activation and editor creation.

---

## Known limitations

- This bridge currently targets Studio One Linux/Flatpak specifically.
- The UI uses Studio One's bitmap rendering/input extension, not a generic Wayland surface.
- The bridge adds one block of latency by design.
- Some Windows VST3 plug-ins may store proprietary preset/browser/session data outside normal VST3 state.
- NeuralDSP/Misha-style plug-ins may require additional compatibility work for full preset restoration.
- Changing Studio One block size while a bridged plug-in is active should be treated cautiously. Stop playback and restart the worker if behavior looks wrong.
- This is a bridge, not a guarantee that every Windows VST3 behaves correctly under Wine.

---

## Performance notes

sobridge is designed so the Studio One realtime audio callback does not perform blocking Wine work.

Performance-sensitive choices include:

- memfd shared transport
- fd inheritance through `flatpak-spawn --forward-fd`
- async 3-slot ring buffer
- cache-line-aligned transport metadata
- best-effort page locking with `mlock()` / `VirtualLock()`
- separate Wine audio and UI/message threads
- no logging in release builds
- no allocation, logging, or state serialization in the audio callback

---

## License

Sobridge is released under the MIT License. See [`LICENSE`](LICENSE).

This repository includes a minimal generated VST3 ABI header derived from Steinberg's VST 3 SDK. See [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).

## Troubleshooting

### sobridge does not appear in Studio One

Run:

```sh
make clean
make install
```

Then restart Studio One and let it rescan plug-ins.

### Wine editor window disappeared

Click **TOGGLE**. If the worker is wedged, click **RESTART**.

### High latency

Lower Studio One's audio block size. The bridge latency equals one host block.

### A plug-in does not restore its patch

First test with a simple plug-in known to use standard VST3 state. If that restores correctly, the failing plug-in may use proprietary or Wine-sensitive preset/session behavior.

---

## Repository layout

```text
makefile                      single release build/install entry point
src/linux/bridge/             Linux VST3 bridge and Studio One bitmap UI
src/windows/worker/           Wine/Windows VST3 worker
src/shared/transport/         shared memfd transport ABI
src/shared/vst3/vst3.h        minimal Steinberg VST3 ABI used by sobridge
src/shared/base/              shared base typedefs
```

---

## Release status

Current baseline:

- audio transport: memfd async ring buffer
- UI: Studio One bitmap renderer
- state: documented VST3 save/restore path
- logging: none in release path
- build: `make install`

This is the recommended v1 baseline unless a specific plug-in exposes a compatibility issue.
