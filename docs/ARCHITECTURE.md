# TuxKit Architecture

TuxKit exists because Linux desktops do not expose one universal wallpaper engine API. GNOME in particular is split between normal app APIs and Shell/compositor internals, especially under Wayland.

## Layers

### `libtuxkit`

C++20 library with no Wallzer dependency. It owns:

- Desktop/session detection.
- Capability reporting.
- Static GNOME wallpaper application through GSettings.
- The stable request/result model Wallzer can call.

### `tuxkitctl`

A small CLI for users, tests, packagers, and Wallzer developers. It intentionally uses the same public API as Wallzer.

### `tuxkitd`

Planned service. It should own long-running state:

- Current live wallpaper.
- Renderer lifecycle.
- Desktop-focused playback state.
- Multi-monitor assignments.
- D-Bus API for Wallzer and the GNOME Shell extension.

### GNOME Shell Extension

GJS component. Required for GNOME Wayland because ordinary applications cannot place unmanaged windows behind desktop icons or own the compositor background layer. The extension should stay thin:

- Create per-monitor background actors.
- Listen to `tuxkitd` through D-Bus.
- Forward pointer/focus events when interactive mode is enabled.
- Avoid media decoding in Shell JavaScript.

### Renderer

Planned native worker. C++ plus GStreamer or libmpv is the practical route:

- GStreamer is distro-native and good for video pipelines.
- libmpv is attractive for broad media compatibility.
- The renderer should expose frames/surfaces to the Shell extension through a minimal protocol.

## Why Not One C++ App Window?

On X11, a desktop window can sometimes be placed below desktop icons. On GNOME Wayland, this is intentionally not available to normal clients. A GNOME Shell extension is the clean path for compositor-level wallpaper surfaces.

## Open Source Boundaries

TuxKit should remain usable without Wallzer:

- No Wallzer account assumptions.
- No Wallzer package format assumptions in the core API.
- Keep D-Bus names under `com.emagenware.TuxKit1`.
- Let downstream apps add their own metadata in `WallpaperRequest::metadata`.
