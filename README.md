# HyprMosaic

> [!WARNING]
> This project is runnable, but the documentation is incomplete.

HyprMosaic is a fork of [Hyprdrive](https://github.com/dragosol/Hyprdrive) by dragosol, based on `v1.9.74-hl57` for Hyprland 0.57.2.

This project is developed with the assistance of large language models (LLMs).

## Build from source

### Requirements

- **Hyprland 0.57** (built against 0.57.2) with a **Lua config**,
  `~/.config/hypr/hyprland.lua`. With a hyprlang `hyprland.conf` the plugin
  still loads, and both tap-Super and the dock work. The installed fragments
  (the overview's click submap, the 3-finger gestures, the settings rules) are
  Lua, though, so nothing loads them; `make install` says so and suggests what
  to do.
- **To build:** a C++23 compiler with `#embed` (GCC 15+ or Clang 19+), `make`
  and `pkg-config`, Hyprland's headers for the version you run, and the
  development files of pixman, libdrm, pango/cairo, fontconfig, libinput,
  libudev, wayland-server, xkbcommon, libsystemd, gio, glslang and Lua.
  **You do not have to gather these yourself:** `make` (and `hyprmosaic
  update`) runs `scripts/prereqs.sh` first, which lists whatever is missing,
  asks, and installs it with your package manager (pacman, dnf, zypper or
  apt). Where the distro ships no Hyprland headers (Fedora's Hyprland COPR
  builds have no `hyprland-devel`), it makes them once per Hyprland version
  from Hyprland's source at the exact commit your Hyprland was built from,
  into `~/.local/share/hyprmosaic/sdk`. Nothing of Hyprland is built or
  installed system-wide. On a system without `make` at all, run
  `bash scripts/prereqs.sh` first.

Run `make` from the HyprMosaic checkout to build the working tree, including local edits, and run the checks. The plugin is `hyprmosaic.so`. Keep `.build/hyprmosaic-ime` and `.build/hyprmosaic-tray` next to the plugin when copying it manually.

For a native install of an already committed HyprMosaic revision, the helper exports the checked-out commit to a clean build directory.

```bash
ui/bin/hyprmosaic install
```

The native installer writes the plugin and helpers to `$PREFIX/lib/hyprmosaic`, the settings launcher to `$PREFIX/bin` and the Lua fragments to `~/.config/hypr/hyprmosaic`. The default prefix is `~/.local`. The Nix build uses its own installation step.

## Acknowledgments

Thanks to [MosaicWM](https://github.com/CleoMenezesJr/MosaicWM) and [Spatial Overview](https://github.com/CleoMenezesJr/spatial-overview) by Cleo Menezes Jr.

## Inspiration

- [Rethinking Window Management](https://blogs.gnome.org/tbernard/2023/07/26/rethinking-window-management/)
- [GNOME Shell Design Dreams](https://blogs.gnome.org/shell-dev/2026/08/11/gnome-shell-design-dreams/)
