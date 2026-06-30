# GNOME Backend Notes

## Static Wallpapers

Static images are applied with:

- `org.gnome.desktop.background picture-uri`
- `org.gnome.desktop.background picture-uri-dark`
- `org.gnome.desktop.background picture-options`
- `org.gnome.desktop.screensaver picture-uri`

`tuxkitctl set --image image.png --fit fill` exercises this path.

## Live Wallpapers

GNOME live wallpaper support needs three parts:

- `tuxkitd` to keep state and own renderer processes.
- A GNOME Shell extension written in GJS to create per-monitor background actors.
- A native renderer using GStreamer or libmpv.

The C++ backend currently reports this requirement instead of pretending a normal app window can solve it on Wayland.

When the GNOME Shell extension is installed, live requests publish state to:

```text
$XDG_RUNTIME_DIR/tuxkit/state.ini
```

The current extension scaffold reads that file and updates its compositor background layer. The next step for full video/GIF/web playback is `tuxkitd` plus a native renderer that continuously updates the Shell-owned surface instead of decoding media in GJS.

## Suggested Package Split

- `tuxkit` - C++ library and CLI.
- `tuxkit-gnome-shell` - GNOME Shell extension.
- `tuxkit-renderer-gstreamer` - video/GIF renderer.
- `tuxkit-devel` - headers, CMake exports, D-Bus XML.

## Extension Install Location

Development install:

```sh
mkdir -p ~/.local/share/gnome-shell/extensions
cp -R extensions/gnome-shell/tuxkit@emagenware.com ~/.local/share/gnome-shell/extensions/
gnome-extensions enable tuxkit@emagenware.com
```

System install:

```sh
sudo cp -R extensions/gnome-shell/tuxkit@emagenware.com /usr/share/gnome-shell/extensions/
```
