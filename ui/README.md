# HyprMosaic for Omarchy

The bar button and settings panel for the HyprMosaic compositor plugin.

- **Overview**: Super tap, Mission Control grid, desktop strip, size, spacing, wallpaper blur
- **Dock**: visibility, contents, appearance and frost
- **Animation**: one curve preset (HyprMosaic, Serpantinum, Smooth, Swift, Springy, Linear) and one speed for everything hyprmosaic animates except the dock stacks, plus per-feature timing
- **Motion blur**: strength (in eighths) and fade shape for every animation hyprmosaic smears, and sample counts
- **Gestures**: the full trackpad map (fingers, direction, action, modifier keys, distance, inhibit)
- **Performance**: smooth frames, live frost, preview smoothing, and AC / battery profiles
- **Search**: results text size, browse on click, which results appear (apps, the menu, files, AI & Tools, dictionary, translate), learning from picks, the suggested-first and hidden lists, forget what was learned
- **Mosaic** keeps windows at their preferred sizes while space allows. Focus a miniature to expand it.
- **Keybinds** lets you change the default shortcuts for cycling layouts (Super+Shift+R), minimizing a window (Super+N) and restoring the last minimized window (Super+Shift+N).

Every section has **Restore defaults**. Type anywhere to search settings; Alt+1..7 jumps between sections.

`Panel.qml` is only the bar button: the panel itself (`HyprMosaicPanel.qml`, laid out by `Schema.js`) is loaded when it opens and destroyed when it closes, so it holds no memory while closed. The bar button is also HyprMosaic's tray icon: right-click it for its menu (Settings..., Open Overview, Check for Updates..., About HyprMosaic, Quit Tray Icon); it hides when Settings > General > Show tray icon is off.

The panel talks to `bin/hdpanel`, which applies values live and persists them into `~/.config/hypr/hyprmosaic/40-panel.lua` and `35-gestures.lua`. With Mosaic enabled, the layout shortcut runs `bin/hd-layout-cycle` to cycle through Dwindle → Scrolling → Mosaic. It keeps Omarchy's per-workspace layout files in `~/.local/state/omarchy/workspace-layouts/`.
