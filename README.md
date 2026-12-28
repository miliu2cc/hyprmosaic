# HyprMosaic

HyprMosaic is a modified version of [Hyprdrive by dragosol](https://github.com/dragosol/Hyprdrive), based on `v1.9.74-hl57` for Hyprland 0.57.2. It adds an adaptive Mosaic layout, a spatial overview, window search with keyboard shortcuts and animated minimize and restore.

[Build and install](#install) · [Configuration keys](docs/CONFIG.md) · [Upstream demo](https://www.youtube.com/watch?v=RRkIViQvAOY)

## What it does

### Overview

Tap Super (press and release, no other key), or swipe up with 3 fingers:

![Tap Super: every window on every desktop, in one overview](https://hyprdrive.shastasia.com/readme/overview.gif)

- **Spatial overview** preserves the positions of your windows on a smaller
  desktop. The workspace strip and search field sit above it, below the bar.
  Click a window to focus it. Spatial mode arranges desktops horizontally.
  Set `spatial_overview = false` to use the configured `layout` and enable
  `mission_control` for a grid of windows on the focused desktop.
- **Search, calculate or run:** just start typing. Installed apps, open windows,
  files and GNOME search providers come up in one list, sums are worked out as
  you type, and a command can be run straight from the field.
  Matching windows show their workspace number, including the original number
  of a minimized window. Type `3:` to find windows from desktop 3. With
  `search:quick_jump` enabled, **Super + the displayed letter** selects a
  preview. Plain letters keep typing. Holding Super freezes the assignments
  and reserves Super+A through Super+Z while searching. Esc dismisses the
  results first, then closes the overview.

  ![Just start typing: apps, windows and files in one search](https://hyprdrive.shastasia.com/readme/search.gif)

- **Input methods** (`general:input_method`, on by default): with fcitx5, ibus
  or another input method running, the search field, a dock menu's filter and
  Rename and the stack pane type through it as any app's field does: the
  composition shows underlined in the field, the candidate window sits under
  the caret, and Enter, Escape and the arrows do what they always do once
  nothing is being composed. With no input method running nothing changes.
  Needs the `hyprmosaic-ime` helper that `make install` puts beside the plugin.

- **Power and session actions** (`search:power_actions`, on by default): type
  lock, log out, restart, shut down or hibernate and that action comes up, run
  with whatever this system has (Omarchy's own commands, else uwsm, loginctl or
  systemctl). All but Lock ask for a second Enter first. Lock comes up only
  where something can lock this session: Omarchy's command, hyprlock, or
  `loginctl lock-session` while an idle daemon of yours (hypridle, swayidle)
  is there to answer it.

- The **workspace strip** shows desktop numbers. In spatial overview, drag a
  window to zoom out to a row of desktops. Drop it on a desktop, between two
  desktops to insert one, on the plus sign to create one, or on the dock to
  minimize it. Esc cancels the drag. The scene zooms back in when you finish.

  ![Drag a window to a new desktop](https://hyprdrive.shastasia.com/readme/new-desktop.gif)

  Hold Super over the strip and, when there are empty desktops between the
  others, a **Clean Up Empty Desktops** button appears under it, by the
  pointer. Click it and the desktops with windows close ranks on that monitor
  (`strip_cleanup_button`, on by default).
  On an empty desktop it works too: it moves you to the nearest desktop with
  windows and removes the empty one with the rest
  (`strip_cleanup_takes_current`, on by default).

  **Right-click a desktop** in the strip for its menu (the dock's menu, opened
  there): Move Left / Move Right, New Desktop After This, Move Windows to
  another desktop (or a new empty one), its Layout (Dwindle, Scrolling, Mosaic
  while Mosaic is on), Remove This Desktop for an empty one, Clear Empty
  Desktops, and Close All Windows, which asks again first. Right-dragging a
  desktop still moves it.

- **Hold to swap:** drag a window over another one and hold it there. Let go
  and the two trade places (`drag:hold_to_swap`, on by default). Works between
  windows of the same desktop in every layout, the Mosaic canvas included.
- Step through desktops with the scroll wheel, a trackpad swipe (with magnetic
  detents and a name pill on the card the swipe is settling on) or the
  keyboard.
- The overview opens and closes on all monitors together. They share the
  search query and selection. Use the arrow keys to navigate results.
- On a scrolling-layout desktop, the 3-finger swipe first scrolls that
  desktop's windows, then carries on into the next or previous desktop past
  either end.
- **Window order** (`overview_tile_order`): tiles go by last used (the
  default), by the order the windows were opened, or laid out to match where
  the windows sit on the desktop. The order holds still while the overview is
  open.
- **Sized to the screen** (`ui_scale`, `1` by default; `auto` to turn it on): the search
  bar, its results and the desktop strip take the same share of a laptop screen as of a
  4K one, so the windows keep the room. Text and click targets shrink by a
  tenth at most. A number from 0.5 to 1 picks one size for every monitor; `1`,
  the default, is the full size everywhere.
- **Right-click a window in the overview** (`overview:tile_menu`, on by
  default), or press the Menu key or Shift+F10 on the selected one: Go to
  Window, Move to Desktop (any other desktop, or a new one), Move to
  Scratchpad, Fullscreen, Float or Tile, Minimize, Get Info and Close Window.
  A right drag on a window still resizes it.
- **Right-click a search result** (or press the Menu key or Shift+F10 on the
  selected one) for what it can do: Open and its other actions (New Window,
  Quick Look, Show in File Manager, Copy Path, Add to Dock, Move Window to This
  Desktop, Close Window), **Suggest First for "what you typed"** -- it comes
  first for that, and for what you type on from it, with a pin on its row --
  **Never Show This**, Never Show a whole kind of suggestion (AI agents, the
  calculator, Define and Translate, web search), and Copy Name.
- **Search tags** (`search:tags`, on by default): a result's right-click menu
  has **Add Tag…** -- type one or more words (commas or spaces between them),
  Enter -- and typing a tag later lists that result even when its name does
  not match, a little below the results whose names start with what you
  typed, with "tag: work" beside it. **Remove Tag** rows take them off again.
  Tags work for apps, files and folders, and the system menu's entries; they
  live with the pins in `~/.local/state/hyprmosaic/search`. Off, the tags are
  kept but unused.
- **Search learns** (`search:learn`, off by default; turn it on in Settings > Search): run a result that was
  not first for what you typed, twice, and it comes first for that. A pin
  beats what was learned; Never Show beats both. Unused for 60 days, a lesson
  is forgotten. Only searches are learned: a `/agent` command, a pick of an
  agent row, and anything longer than three words or 32 bytes (text the AI
  agents are offered as a prompt) are never kept. The pins, hidden results and lessons live in
  `~/.local/state/hyprmosaic/search` (private to you), and Settings > Search
  lists them, with a way to undo each and to forget everything learned.
- **Search results text size** (`search:results_text_size`): small, default,
  large, larger, or custom with a slider from 80% to 150%
  (`search:results_text_scale`). It sizes the results under the search bar --
  their headings, rows and the preview -- and not the bar itself, on top of
  General's Text size. The rows grow with the text, so a larger size shows
  fewer results at once.
- **Keys act on what you point at:** Super+F, Super+T and the other window
  shortcuts act on the hovered tile, and on a hovered window preview in the
  dock.
- **Hot corner** (off by default): rest the pointer in a screen corner to open
  the overview, and again to close it. Pick the corner and the delay; an
  optional ripple runs across the screen.

### Desktops

- **Super+scroll** moves the row of desktops itself, empty ones included
  (`binds:scroll_desktops`, modifier `binds:scroll_desktops_mods`; it replaces
  whatever had that chord, such as Omarchy's "scroll active workspace"). One
  spring carries the row: quick notches add up without a stop, scrolling back
  turns it round where it is, several desktops slide past on a fast spin,
  motion blur and all. `binds:scroll_desktops_smooth`, `_ticks`, `_sticky`,
  `_stop_at_empty` and `_populated_only` shape it; `animation:desktop_row_bounce`
  and `animation:desktop_jump_through` are its two animation switches.
- **Push a window to the next desktop:** drag a window, file or folder to the
  left or right edge of the screen and hold it there (`drag:spring_edges`).
  Keep holding to keep going.
- Desktop changes made by a key and those made by focus moving to another
  desktop can each be made instant (`animation:desktop_keyboard`,
  `animation:desktop_focus`).
- **Maximized and fullscreen windows** share the desktop policy. By default
  (`general:fullscreen_desktop = "next"`), a window on a shared desktop moves
  to its own desktop on the right. A lone window stays in place. Switching
  between the two modes keeps the same desktop. Maximizing respects the bar.
  A new independent app window opens beside the covering window, and its
  dialogs stay with their parent. Leaving both modes brings the window home.
- **Shared scratchpads** send a window entering either mode to the nearest
  empty desktop or a new one beside yours (`general:scratchpad_fullscreen_desktop`).
- **Super closes the scratchpad:** pressing Super with a scratchpad up hides
  it, with its close animation, as the overview opens; a scratchpad opened
  from the overview hides as Super closes the overview
  (`general:scratchpad_close_with_overview`, on).
- **No stray empty desktops:** when monitors, scale or layout change, the empty
  desktops in between are removed and the later ones move down.
- **Wine, Proton and Steam** windows show their real name and icon.
- **Show desktop:** Super+D slides every window on the desktop off the screen,
  each by its nearest edge, and brings them back on a second press -- at any
  point, even halfway, where they turn round on the same spring. Nothing is
  retiled: they come back to the places they left. Switching desktops, opening
  the overview or a new window, or picking one of them in the dock brings them
  back too. On by default; Settings > Keybinds > Show desktop turns it off or
  moves it to another key.
- **Switch to the last window** (off by default): Alt+Tab goes back to the
  window you were in before this one, on whichever desktop it is, and a second
  press comes back. Settings > Keybinds > Switch to the last window turns it
  on or moves it to another key; off, your config's Alt+Tab stays.
- **Fixed-size windows tile at their own size:** Super+T (Hyprland's float
  toggle, any bind of it) on a window that cannot be resized -- a Wine login, a
  game in a window, Minesweeper -- puts it in the layout at exactly its size,
  centred in its tile, and the next press floats it again. Dwindle used to
  refuse such a window, and scrolling and Mosaic stretched it, which a Wine
  program answers with a storm of resizes (Battle.net's login flickering white,
  the wheel lost in GTK apps). A tile smaller than the window lets it overflow
  rather than squeeze it, kept on screen while its tile is. Only that window's
  tile is touched: Hyprland's `misc:size_limits_tiled` would do the overflow but
  also pulls every tiled window onto the screen, which piles up the infinite
  canvas, so HyprMosaic leaves it off.

### Dock

- **Dash-to-Dock behaviour**, counted over the desktop you are on: launch,
  focus, cycle, whole-app minimize and restore, favourites, running dots,
  notification badges and autohide. It can stay on one monitor, list only the
  current desktop's apps, and make tiled windows shorten to clear it when it
  does not hide.
- **Live previews:** hover an icon to see its windows live. Several windows
  arrange in rows inside one rounded panel whose corners match your window
  rounding. Click a preview to go to that window.
- **Minimize and restore** shrink the visible window into its dock icon and
  reverse the animation on restore. A minimized window frees its slot and
  lives on `special:minimized`. **Super+N** minimizes a window and
  **Super+Shift+N** restores the last window you minimized. Both shortcuts
  are on by default. Change them under Settings > Keybinds > Windows.
  To restore a specific window, select its dock preview or search result. Set
  `dock:minimize_ms = 0` for immediate transitions.
- **Right-click** an app for its windows, its desktop actions and moving its
  windows to another desktop. Type with the menu open to filter its windows
  and options; arrows and Return pick, Esc clears the filter, then closes
  (`dock:menu_filter`, on by default). With several windows open, each window
  row has its own Maximize and Fullscreen buttons.
- **Out of the way of fullscreen apps:** by default the dock keeps away from
  fullscreen games and the screensaver, and it never takes the keyboard or the
  mouse from a game. Settings > Dock > Visibility has "Hide dock over all
  fullscreen windows" (`dock:hide_over_fullscreen`, off) and "Keep it away
  from games and the screensaver" (`dock:hide_over_games`, on). For one app,
  right-click its icon > Get Info > Hide Dock in Fullscreen.
- **Attention, per app:** right-click an app > Get Info > "Focus When It Needs
  Attention" brings its window up as soon as it asks for attention; "Never Ask
  for Attention" ignores its requests (no jump, no "Needs attention", no focus).
  Ticking one clears the other; both are off by default.
- **Never Move to Scratchpad:** right-click an app > Get Info > "Never Move to
  Scratchpad" keeps its windows out of every scratchpad: a move there (Super+Alt+S,
  a dispatcher, a drop) is refused and the window stays where it is. Off by default.
- **Open maximized or fullscreen:** an app's right-click menu can open it
  maximized, fullscreen, or always in fullscreen. Window previews have their
  own right-click menu and a close button.
- **Stacks**, in the macOS style. A pinned folder shows its newest files as a
  pile. Click it and they fan out, or they open in a searchable grid when a fan
  would not fit. Space previews the hovered item through GNOME Sushi, or
  Omarchy's Folio where Sushi is not installed (`quick_look_app`). The preview
  grows out of the item and shrinks back into it (`quick_look_from_item`), and
  it never takes the focus or moves the pointer, so hover the next item and
  press Space again (`quick_look_keeps_pointer`; both on by default). Drop
  files onto a stack to move them in, or onto Trash. Drag files out of a fan
  into any app. A download in progress shows a progress bar. Downloads is
  pinned on first run. The fan can stand in a straight column instead of an
  arc (`dock:stack_fan_straight`, off by default).

  ![A Downloads stack fanning out, with a Space preview](https://hyprdrive.shastasia.com/readme/stacks.gif)

- **Spring-loaded apps:** hold a dragged file over a running app or one of its
  previews, and the app comes forward for the drop (`drag:spring_dock`).
- **Mounted drives** and network shares (SMB, SFTP, NFS, WebDAV) as dock items,
  in the order you choose (off by default), and a Trash that shows when it has
  something in it.
- **Pulse busy apps** (off by default): an app's running dots pulse red while
  it, with the processes it started, uses more CPU than a threshold you set.
  Pick the colour in the settings (`dock:cpu_pulse`, `dock:cpu_pulse_threshold`,
  `dock:cpu_pulse_color`).
- **Your own icons:** give any app on the dock a different icon, from your icon
  theme, a file, or the selfh.st logo collection.
- **Feel:** icons tilt toward the pointer and lean into a press, urgent apps
  wiggle, and the frosted glass follows Hyprland's blur settings.

### Mosaic

Press **Super+Shift+R** to cycle the current desktop to Mosaic or set
`mosaic:default = true` to use it on new desktops.

**Mosaic** groups windows at their preferred sizes. When space runs out,
it shrinks less recently used windows first. A live miniature keeps a small
slot on the desktop and displays the app icon. Hover to see its title.
Clicking a miniature or moving keyboard focus to it automatically expands
the window. Mosaic may shrink an older window to make room. Windows grow
toward their remembered sizes as room becomes available.

- **Adaptive sizing** is enabled by default. `mosaic:miniature_size` caps the
  longer edge at 256 logical pixels, and `mosaic:restore_margin` reserves 24
  pixels of extra room before restoring automatically. Mosaic uses Dwindle
  tiling if the cluster still cannot fit. Set `mosaic:adaptive = false` for
  the original fixed-size fallback.

- **Rearrange by dragging:** Super+drag a window and drop it. It lands on the
  side of the cluster you dropped it on, or in the middle when the others can
  close around it, and the other windows hold still until you let go.
- **Stack windows in columns** (off by default, `mosaic:stack_columns`):
  Super+drag a window and hold it above or below another for a second and a half
  (`mosaic:stack_hold_ms`). The two light up a little more every moment of the
  hold (`mosaic:stack_warmup`), then as a group; let go and they stack in one
  column, which the mosaic places like one window. It works on the zoomed-out
  canvas too. Move away before letting go to cancel, and drag a window out of
  the column to unstack it.
- **Resize from any corner or edge** (Super+drag there, or a plain drag on a
  corner): the other windows hold still while you drag, in the cluster and in
  the tiles alike, and settle when you let go.
- **Keyboard:** set `mosaic:focus_binds` to a modifier (for example `SUPER`)
  for Mosaic-aware focus on the arrow keys; adding Shift swaps the focused
  window with its neighbour in that direction.
- **Layout cycle** runs `hyprmosaic-layout-cycle` and cycles through Dwindle →
  Scrolling → Mosaic. Each desktop keeps its layout across reloads and reboots.
  Set `mosaic:cycle_bind` to `"auto"` for the default **Super+Shift+R**, a
  custom chord such as `"SUPER + M"`, or `"none"` to disable the shortcut.
  To turn Mosaic off, use the settings or set `mosaic:enabled = false`.
- **Infinite canvas** (off by default, `mosaic:infinite_canvas`) takes priority
  over adaptive sizing. Windows keep their sizes and spill past
  the screen: still one tight mosaic cluster, only the gap between windows, on
  a canvas you pan across. Turning it off puts the desktop straight back in the
  mosaic (or its tiles).
  - **Focus pans smoothly** (`animation:canvas_curve`, the house curve by
    default, no bounce, over `animation:canvas_pan_ms`; both in Settings >
    Animation). A window focused off screen, or clicked, is brought fully into
    view and centred, keeping the window focus came from in view too when both
    fit, and a sliver of its neighbours where there is room. With the zoom
    choice below, hovering a window does the same. A window already in view
    does not move the canvas. The pointer moves with the canvas, so it stays on
    the same window.
  - **All directions** (`mosaic:canvas_directions = "all"`, the default): the
    canvas grows down as well as across.
  - **Horizontal** (`"horizontal"`): one strip. Swipe sideways with three
    fingers, or Super+scroll, to pan it; past the first or last window the same gesture switches desktops, as on a
    Scrolling desktop.
  - **Holding Super and moving the pointer** (`mosaic:canvas_super_move`):
    `"zoom"` (the default): every window shrinks onto the screen; hover one to focus
    it, click it or let go of Super to zoom back in on it, or press on one and
    drag it to rearrange the canvas while zoomed out. Right-drag a window
    (Super + right-drag, as on the desktop) to resize it from its nearest corner.
    Your screenshot shortcut shoots the zoomed-out canvas: Print (Super is
    held, but Print still runs your screenshot rather than Super+Print), a
    trackpad press bound to it, or a Super chord like Super+Shift+S. The zoom
    stays until you let go of Super, and the region picker gets the pointer. `"pan"` (All directions
    only): the pointer's place on the screen is your place on the canvas, so
    the top-left corner shows the top left of the canvas. Neither starts
    before the pointer has moved a little, and a Super+click or Super+drag
    does neither until Super is let go.
  - **Super+drag** works as in the mosaic: the window lands where you let go
    and the cluster packs around it. Resizing works there too, even zoomed out
    (press a window's corner or edge), and moving the mouse on past the
    screen's edge while resizing slides the view so the window keeps growing,
    only as far as you move. Push against the screen's edge while
    dragging to pan the canvas.

  In the overview, the desktop strip shows the whole canvas zoomed out.

It is best on large displays, and it is the part of HyprMosaic most likely to
have rough edges.

### Gestures and search tools

**Gestures:** the 3-finger up and down swipes are installed by `make install`.
Any other gesture can be bound with `hl.plugin.hyprmosaic.gesture{...}`: the
overview, workspace or all-workspace swipes, scratchpad show and hide, a
one-way fullscreen, a close with a way back, a keyboard chord and more. Two
behaviours are on by default:

- `gestures:keep_swipe`: a swipe keeps going while one of the fingers that
  started it is still down.
- `gestures:swipe_while_dragging`: with one finger holding a drag, three more
  fingers can still swipe desktops.

Both read the touchpad's own multitouch slots. This needs the session's normal
read access to the touchpad device, and without it they quietly fall back to
libinput's behaviour.

**Search tools** (opt-in, see [Network use](#network-use)): `define <word>`
looks a word up in a dictionary, and `tr <lang> <text>` translates.

**Motion and animation:** one curve and one speed drive everything HyprMosaic
animates, and motion blur can be set per animation (window moves, desktop
switches, the overview, the dock) or turned off.

## Requirements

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
- **Optional at runtime:**
  - Quickshell (`qs`) 0.3 and Python 3, for the settings app
  - an icon font such as a Nerd Font. Without one, the plugin draws its own
    built-in glyphs.
  - GNOME Sushi or Omarchy's Folio, for Space-to-preview in stacks and search
  - `curl` and `jq`, for the search tools
  - `ffmpeg`, for the search easter egg

## Install

### NixOS

The local Nix package builds the source snapshot under `packages/hyprmosaic` against the configured Hyprland. From that NixOS flake, build it with `nix build --no-link .#hyprmosaic`. It exports `hyprlandPlugin` and `hyprlandLoader`. The module option `my.desktop.hyprland.hyprmosaic.enable` defaults to false. HyprMosaic and Hyprdrive both register the Mosaic layout and require separate sessions.

With the module enabled, load `/etc/hypr/plugins/hyprmosaic.so` and then `/run/current-system/sw/share/hyprmosaic/loader.lua` from your Hyprland Lua configuration. The loader merges the packaged fragments with `~/.config/hypr/hyprmosaic/*.lua`. A user fragment takes precedence over a packaged fragment with the same filename.

A clean Nix installation includes the gesture and scroll bindings, **Super+Shift+R** for the layout cycle, **Super+N** to minimize and **Super+Shift+N** to restore the last minimized window. The settings app writes your shortcut choices to `40-panel.lua`. Super+1 through Super+0 stay available for workspace shortcuts.

### From source (recommended)

Run `make` from the HyprMosaic checkout to build the working tree, including local edits, and run the checks. The plugin is `hyprmosaic.so`. Keep `.build/hyprmosaic-ime` and `.build/hyprmosaic-tray` next to the plugin when copying it manually.

For a native install of an already committed HyprMosaic revision, the helper exports the checked-out commit to a clean build directory.

```bash
ui/bin/hyprmosaic install
```

The native installer writes the plugin and helpers to `$PREFIX/lib/hyprmosaic`, the settings launcher to `$PREFIX/bin` and the Lua fragments to `~/.config/hypr/hyprmosaic`. The default prefix is `~/.local`. The Nix build uses its own installation step.

## Settings

Every option has a row in the settings: one animation curve and speed for
everything, per-animation motion blur, a trackpad gesture editor, dock and
overview options, a Search section (what the search shows, what it suggests
first, what it hides and has learned), Mosaic, dock icons, a Keybinds section that shows every
HyprMosaic bind as it is bound right now (and lets you change it), and
AC/battery performance profiles. The
same keys are plain Lua in `~/.config/hypr/hyprmosaic/` if you would rather edit
files.

- **Plain Hyprland: `hyprmosaic-settings`**, a standalone Quickshell window
  (needs `qs` 0.3). Run it, or bind it:

  ```lua
  if hl.plugin.hyprmosaic then
    hl.bind("SUPER + COMMA", hl.plugin.hyprmosaic.settings())
    hl.bind("SUPER + SHIFT + COMMA", hl.plugin.hyprmosaic.settings("pane dock"))
  end
  ```

  `hyprmosaic-settings --pane ID` opens one section, and `--icons APPID` opens
  the icon picker for one app. Colours come from HyprMosaic's own palette, so
  the window matches the dock and follows theme reloads. The app is new in
  this branch; tell us what breaks.
- **Omarchy:** the settings are a panel in Omarchy's bar instead
  (`local.hyprmosaic`), and `hyprmosaic-settings` hands over to it.

**Tray icon.** HyprMosaic puts its mark in your bar's tray (waybar, Quickshell
bars, KDE and any other StatusNotifierItem tray): click it for the settings;
right-click for Settings..., Open Overview, Check for Updates..., About
HyprMosaic (the version) and Quit Tray Icon. Quit hides it until you turn
**Settings > General > Show tray icon** back on (on by default; also
`plugin:hyprmosaic:general:tray_icon`). The icon is a small helper,
`$PREFIX/lib/hyprmosaic/hyprmosaic-tray`, which the plugin starts and stops: it
talks D-Bus so the compositor never has to, ends with the plugin or the
session, and only one runs at a time (its lock is in `$XDG_RUNTIME_DIR`). It
is drawn in your theme's text colour. Your bar needs a tray for it to show; on
Omarchy the bar button above is the icon and has the same menu.
`HYPRMOSAIC_TRAY=0` in Hyprland's environment never starts it.

## Omarchy integration

HyprMosaic decides once per session, and again on every config reload, whether
this is an Omarchy desktop. On Omarchy it:

- installs the bar panel instead of the standalone settings app, and restarts
  the Omarchy shell when an install changed it: the shell's own plugin reload
  keeps running the old panel ([omacom/omarchy#6981](https://github.com/omacom/omarchy/issues/6981))
- adds Omarchy's menu as a column in the search and launches terminal agents
  through `omarchy-launch-tui`
- takes its colours from the Omarchy theme's `colors.toml`

Elsewhere none of that exists, and nothing under `~/.config/omarchy` is
created.

**Auto-detection** needs two things: an Omarchy install, and Omarchy's state
directory `~/.local/state/omarchy/current`. Any one of these counts as an
install:

- `omarchy` is on `PATH`
- `~/.local/share/omarchy/bin/omarchy` exists
- `$OMARCHY_PATH` is set

Either half on its own is not enough. A home directory carried over from an
Omarchy machine, or a stray `omarchy` script, does not make a desktop Omarchy.

**Overrides**, strongest first:

| how | effect |
| --- | --- |
| `HYPRMOSAIC_NO_OMARCHY=1` in Hyprland's environment | never Omarchy, whatever else says so |
| `HYPRMOSAIC_INTEGRATION=omarchy\|none\|auto` | per session (a test run, a nested instance) |
| `plugin:hyprmosaic:integration = "omarchy" \| "none" \| "auto"` | the standing preference, in your config |
| auto | the detection above |

To see the answer and why: `hyprctl hyprmosaic-integration` asks the running
plugin, and `hyprmosaic-integration --why` works without a compositor (it is
what `make install` asks). Force a plain install on a machine that has
Omarchy files with `HYPRMOSAIC_NO_OMARCHY=1 ui/bin/hyprmosaic install`.

## Theming

![Change the Omarchy theme and HyprMosaic follows](https://hyprdrive.shastasia.com/readme/themes.gif)

HyprMosaic ships no colours of its own. Rounding, blur, shadows and the
selection colour come from Hyprland's live values (`decoration:*`,
`general:col.active_border`). The palette (background, text, accent, selection
and so on) is resolved in this order:

1. the `theme:*` keys, if you set them
2. `theme:palette_file`: a colors.toml-style file, a pywal `colors.json` or
   matugen JSON
3. Omarchy's `colors.toml`, on Omarchy
4. values derived from Hyprland's own

The glass of the dock, the search and the strip is tinted with
`dock:background_color` / `dock:background_opacity` if you set them, otherwise
with your theme's background, otherwise with your Ghostty terminal's background
and opacity.

Change your theme and reload, and HyprMosaic follows.

## Configuration

All keys are in **[docs/CONFIG.md](docs/CONFIG.md)**, which is generated from
`Config.cpp`, so it is always complete. Everything lives under
`plugin:hyprmosaic:`, for example:

```lua
hl.config({ plugin = { hyprmosaic = { hot_corner = { enabled = true }, dock = { autohide = false } } } })
-- the overview's search and strip at one size on every monitor ("auto" fits each screen)
hl.config({ plugin = { hyprmosaic = { ui_scale = 0.8 } } })
```

The fragments in `~/.config/hypr/hyprmosaic/` load in filename order. Each one
has a machine-owned half, which is rewritten on reinstall, and a raw-snippet
block below `BEGIN raw-snippet`, which is yours. Lua's last assignment wins, so
a line there overrides the generated one above it.

**Dispatchers** (`hl.plugin.hyprmosaic.<name>(arg)` in Lua,
`hyprmosaic:<name>` in hyprlang):

| dispatcher | argument | what it does |
| --- | --- | --- |
| `overview` | `toggle`/`open`/`close` `[monitor\|all]`, `select`, `tab` | open, close, or commit the overview |
| `navigate` | `left`, `right`, `up`, `down` | move the selection |
| `window` | `select`, `close`, `click` | act on the overview window under the cursor |
| `minimize` | `only`, `restore [stable_id]`, `window` | minimize a window, restore the latest or a specific minimized window by its Lua stable ID, or toggle minimize/restore with one key |
| `restore_miniature` | `recent` (optional) | focus and expand the most recently used Mosaic miniature on this desktop (unbound by default) |
| `stack` | `pin`/`unpin`/`toggle`/`open <path>`, `view`, `sort`, `clear`, ... | dock stacks |
| `focus` | `l`, `r`, `u`, `d` | Mosaic-aware focus by direction |
| `swap` | `l`, `r`, `u`, `d` | Mosaic-aware swap with the neighbour in that direction (Hyprland's own swap elsewhere) |
| `gesture` | a gesture spec | bind a trackpad gesture to a HyprMosaic action (see Gestures) |
| `desktop` | `next`, `prev` | the next / previous desktop along the focused monitor's row (`binds:scroll_desktops_stop_at_empty` / `_populated_only`; Super+scroll, `binds:scroll_desktops`) |
| `settings` | `open`, `toggle`, `close`, `pane <id>`, `icons <app>` | open the settings |
| `show_desktop` | `toggle`, `on`, `off` | slide the desktop's windows out of view and back (Super+D) |
| `debug` | `frames`, `mem`, `gesture <script>`, ... | diagnostics and test hooks, see [docs/DEBUG.md](docs/DEBUG.md) |

```lua
-- Guarded: if the plugin is unloaded or fails to load, hl.plugin.hyprmosaic is
-- nil, and an unguarded line would stop Hyprland registering ANY of your binds.
if hl.plugin.hyprmosaic then
  hl.bind("SUPER + TAB", hl.plugin.hyprmosaic.overview("toggle all"))
end
```

## Network use

The following features use network services. The native install
switches the two search tools on, but they send nothing until you type
`define` or `tr`; the icon download only runs when you open it in the settings.
Turn the search tools off in Settings > Search.

| setting | sends | to |
| --- | --- | --- |
| `search:dictionary = true` | the word after `define` | `en.wiktionary.org` |
| `search:translate = true` | the text after `tr` | `api.mymemory.translated.net`, or your own `search:translate_endpoint` (e.g. LibreTranslate) |
| settings -> Icons -> selfh.st | nothing you type; downloads the logo index once a day and the logos you pick | `cdn.jsdelivr.net` |

The search tools run `curl` off the compositor thread. Your text is passed as
an argument, never through a shell.

## Honest notes

- **Hyprland 0.57.2 only, and new.** This branch is the port to Hyprland
  0.57. It has so far been tested only in a headless test rig (the behaviour
  gates), not yet in a real session on real hardware. The 0.56 line, which
  has had that use, lives on branch `hyprland-native`. Each Hyprland release
  changes the plugin ABI, and a new one needs a rebuild at the least, maybe a
  port.
- **Mosaic is experimental**, and so is the standalone settings app.
- The dock uses a scale and position animation for minimize and restore.
  The experimental curved **Genie** distortion is disabled.
- **hyprlang configs are second-class.** The plugin works, but the shipped
  binds and gestures are Lua fragments.
- **Trackpad features** were developed on one machine's touchpad. The headless
  test harness drives gestures synthetically (`hyprmosaic:debug gesture`,
  [docs/DEBUG.md](docs/DEBUG.md)), so their logic is covered, but your
  libinput settings may still feel different.
- This is a compositor plugin. A bug in it can take the session down rather
  than just an app. `make install` refuses to install a build whose symbol
  check failed; please report crashes with the `coredumpctl` backtrace.

## Credits

- **Vaxry** and the [hyprland-plugins](https://github.com/hyprwm/hyprland-plugins)
  contributors. This repository is a fork of that tree, and Hyprland's plugin
  API is what makes any of this possible (BSD-3-Clause, see `LICENSE.BSD`).
- **yayuuu**, whose `scrolloverview` plugin Hyprdrive grew from. Old configs
  that use the `scrolloverview` names still load for one release.
- **dragosol**: Hyprdrive itself, the dock, stacks, Mosaic and the Omarchy
  integration.

Contributing: [CONTRIBUTING.md](CONTRIBUTING.md). The rules there are short
and every one of them is a crash that already happened.

## License

HyprMosaic is a modified version of Hyprdrive by dragosol. Hyprdrive is free software under the GNU General Public License, version 3,
from version 1.9.66 on (`LICENSE`, `NOTICE.md`). Earlier versions were BSD
3-Clause and stay that way. The parts that come from Hypr Development's plugin
code, and what other people contributed before 1.9.66, keep their BSD 3-Clause notice (`LICENSE.BSD`).

You may use, study, change and share it. If you share a changed version:

- it stays under the same license, with its source;
- the settings keep the name "Hyprdrive" and the "by dragosol" signature, as
  they are;
- it says it is a modified version, and does not present your changes as mine.

If you want something this does not allow, ask: github.com/dragosol.
