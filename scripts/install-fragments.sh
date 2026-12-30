#!/usr/bin/env bash
# Install HyprMosaic: the .so, the Lua fragments and their loader, the
# standalone settings app, and the require() line in ~/.config/hypr/hyprland.lua.
#
# Appearance is not installed. The plugin reads Hyprland's live theme values
# (borders, rounding, blur, shadows).
#
#   scripts/install-fragments.sh            live install (`make install` runs this)
#   scripts/install-fragments.sh DIR        fragments only, for tests
#
# Env: PREFIX (default ~/.local) -- the .so goes to $PREFIX/lib/hyprmosaic;
# 00-plugin.lua is written with that PREFIX so the loader finds the .so
# wherever it went.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
# The checkout this install is of. `hyprmosaic update` installs from an export
# of the checkout's commit (a scratch directory, removed after) and names the
# checkout here: install.json records it as the source, and the marketplace
# test below compares it. Every file is taken from ROOT, and nothing in the
# checkout is run (marketplace review, 2026-12-04): the helpers this install
# runs, binds and links are copies installed from ROOT.
CHECKOUT=${HYPRMOSAIC_CHECKOUT:-$ROOT}
PREFIX=${PREFIX:-$HOME/.local}
CONFIG=${XDG_CONFIG_HOME:-$HOME/.config}
DEST=${1:-$CONFIG/hypr/hyprmosaic}
SRC=$ROOT/config/hyprmosaic
LOADER_SRC=$ROOT/config/hyprmosaic.lua
LOADER_DEST=$CONFIG/hypr/hyprmosaic.lua
HYPRLAND_LUA=$CONFIG/hypr/hyprland.lua
HYPRLAND_CONF=$CONFIG/hypr/hyprland.conf
LIBDIR=$PREFIX/lib/hyprmosaic

[ -d "$SRC" ] || { echo "install-fragments: no $SRC" >&2; exit 1; }
case $PREFIX in
    /*) ;;
    *) echo "install-fragments: PREFIX must be absolute (got $PREFIX)" >&2; exit 1 ;;
esac

mkdir -p "$DEST"

for f in "$SRC"/*.lua; do
    # @HYPRMOSAIC_PREFIX@ -> PREFIX (00-plugin.lua's .so search). Python, not
    # sed: a PREFIX with | or & in it is a path, not a sed expression.
    python3 -c 'import sys; sys.stdout.write(sys.stdin.read().replace("@HYPRMOSAIC_PREFIX@", sys.argv[1]))' "$PREFIX" < "$f" \
        | python3 "$ROOT/scripts/fragment.py" write "$DEST/$(basename "$f")"
done

echo "fragments installed in $DEST"

if [ $# -gt 0 ]; then
    echo "loader, plugin copy, and hyprland.lua skipped (explicit DEST)"
    exit 0
fi

install -Dm644 "$LOADER_SRC" "$LOADER_DEST"
echo "loader: $LOADER_DEST"

# THE PLUGIN GOES IN FIRST, AND IN ONE STEP. The require line below makes
# Hyprland reload its config and load the plugin at once, so the file it loads
# has to be complete by then: a first install that added the line before this
# copy had Hyprland open a half-written hyprmosaic.so and crash (issue #14).
# Written beside the target and renamed over it, so the path never names a
# partial file, and a loaded plugin keeps the file it mapped.
if [ -f "$ROOT/hyprmosaic.so" ]; then
    mkdir -p "$LIBDIR"
    TMP_SO=$LIBDIR/.hyprmosaic.so.$$
    install -m755 "$ROOT/hyprmosaic.so" "$TMP_SO"
    # Same rule as the Makefile: the installed copy carries no debug information
    # unless KEEP_DEBUG is set.
    if [ -z "${KEEP_DEBUG:-}" ] && command -v strip >/dev/null 2>&1; then
        strip --strip-debug "$TMP_SO"
    fi
    mv -f "$TMP_SO" "$LIBDIR/hyprmosaic.so"
    echo "plugin: $LIBDIR/hyprmosaic.so"
else
    echo "install-fragments: no hyprmosaic.so -- run make all first, then re-run this" >&2
fi

# THE TRAY ICON's helper (src/platform/TrayIcon.hpp), beside the .so, where the
# plugin looks for it. Installed on Omarchy too, where the plugin never starts
# it (the bar button is the icon there). Renamed into place: a running helper
# keeps the file it was started from, and the next start takes the new one.
if [ -f "$ROOT/.build/hyprmosaic-tray" ]; then
    mkdir -p "$LIBDIR"
    TMP_TRAY=$LIBDIR/.hyprmosaic-tray.$$
    install -m755 "$ROOT/.build/hyprmosaic-tray" "$TMP_TRAY"
    if [ -z "${KEEP_DEBUG:-}" ] && command -v strip >/dev/null 2>&1; then
        strip --strip-debug "$TMP_TRAY"
    fi
    mv -f "$TMP_TRAY" "$LIBDIR/hyprmosaic-tray"
    echo "tray icon: $LIBDIR/hyprmosaic-tray (Settings > General > Show tray icon)"
else
    echo "install-fragments: no .build/hyprmosaic-tray -- run make all first for the tray icon" >&2
fi

# THE INPUT-METHOD HELPER (src/core/Ime.hpp), beside the .so too: the plugin
# starts it while one of its text fields is up and an input method is running.
# Renamed into place, as the tray's: a running helper keeps its old file.
if [ -f "$ROOT/.build/hyprmosaic-ime" ]; then
    mkdir -p "$LIBDIR"
    TMP_IME=$LIBDIR/.hyprmosaic-ime.$$
    install -m755 "$ROOT/.build/hyprmosaic-ime" "$TMP_IME"
    if [ -z "${KEEP_DEBUG:-}" ] && command -v strip >/dev/null 2>&1; then
        strip --strip-debug "$TMP_IME"
    fi
    mv -f "$TMP_IME" "$LIBDIR/hyprmosaic-ime"
    echo "input methods: $LIBDIR/hyprmosaic-ime (Settings > General > Use your input method)"
else
    echo "install-fragments: no .build/hyprmosaic-ime -- run make all first for input methods in HyprMosaic's fields" >&2
fi

# The require line. Omarchy puts ~/.config on package.path, so its configs say
# require("hypr.hyprmosaic") and that is what an Omarchy install keeps writing.
# Plain Hyprland only has the config dir itself (~/.config/hypr/?.lua), where
# the same file is require("hyprmosaic"). Either existing spelling counts as
# present: requiring the loader twice under two module names would run every
# fragment twice.
if [ -f "$HYPRLAND_LUA" ]; then
    if grep -Eq "^[[:space:]]*require[[:space:]]*\\(?[[:space:]]*[\"'](hypr\\.)?hyprmosaic[\"']" "$HYPRLAND_LUA"; then
        echo "hyprland.lua already requires the hyprmosaic loader"
    else
        printf '\n-- HyprMosaic (overview + dock). Fragments live in hypr/hyprmosaic/.\nrequire("hyprmosaic")\n' >> "$HYPRLAND_LUA"
        echo "added require(\"hyprmosaic\") to $HYPRLAND_LUA"
    fi
elif [ -f "$HYPRLAND_CONF" ]; then
    # HYPRLANG USERS. Hyprland 0.56 reads hyprland.lua when it exists and
    # hyprland.conf only when it does not, so creating a hyprland.lua here
    # would silently swap out the user's whole config. Say what works instead.
    cat >&2 <<EOF
install-fragments: $HYPRLAND_CONF is a hyprlang config, and HyprMosaic's
fragments (overview submap, 3-finger gestures, settings) are Lua. They are
installed in $DEST but nothing loads them. Two honest options:
  * stay on hyprland.conf: add
        plugin = $LIBDIR/hyprmosaic.so
    The plugin loads; tapping SUPER opens the overview and the dock works.
    The fragments' binds and gestures do not exist -- bind the dispatchers
    yourself, e.g.  bind = SUPER, TAB, hyprmosaic:overview, toggle all
  * move to Lua (Hyprland 0.56's hyprland.lua) and add
        require("hyprmosaic")
    at the end; then re-run make install.
EOF
else
    echo "install-fragments: no $HYPRLAND_LUA -- add at its end: require(\"hyprmosaic\")" >&2
fi

# `hyprmosaic update` (ui/bin/hyprmosaic): on PATH, and beside hdpanel
# in lib/ where the settings app finds it. It reads what was installed, and from
# where, in install.json -- the version, this checkout, PREFIX, and the
# Hyprland minor it is built for (HYPRLAND_VERSION: its release line).
install -Dm755 "$ROOT/ui/bin/hyprmosaic" "$LIBDIR/hyprmosaic"
rm -f "$PREFIX/bin/hyprmosaic"
ln -s ../lib/hyprmosaic/hyprmosaic "$PREFIX/bin/hyprmosaic"
python3 - "$ROOT" "$PREFIX" "$CHECKOUT" <<'PY'
import json, os, pathlib, sys
root, prefix, checkout = sys.argv[1:4]
state = pathlib.Path(os.environ.get("XDG_STATE_HOME") or pathlib.Path.home() / ".local/state") / "hyprmosaic"
state.mkdir(parents=True, exist_ok=True)
version = json.loads((pathlib.Path(root) / "manifest.json").read_text()).get("version", "")
record = {"version": version, "source": checkout, "prefix": prefix}
try:
    record["hyprland"] = (pathlib.Path(root) / "HYPRLAND_VERSION").read_text().strip()
except OSError:
    pass
tmp = state / "install.json.tmp"
tmp.write_text(json.dumps(record) + "\n")
tmp.replace(state / "install.json")
PY
echo "cli: $PREFIX/bin/hyprmosaic (hyprmosaic update)"

PLUGIN_SRC=$ROOT/ui
SHARE=$PREFIX/share/hyprmosaic
for f in shell.qml SettingsPage.qml Schema.js Model.js hyprmosaic-icon.png; do
    install -Dm644 "$ROOT/ui/settings/$f" "$SHARE/settings/$f"
done
for f in hdpanel hdicons; do
    install -Dm755 "$PLUGIN_SRC/bin/$f" "$LIBDIR/$f"
done
# The layout cycle is a command of its own here (A18): on PATH, and what
# hdpanel binds Super+Shift+R to. lib/ keeps a link under the old name, which a
# 40-panel.lua written before this release binds by path.
install -Dm755 "$PLUGIN_SRC/bin/hd-layout-cycle" "$PREFIX/bin/hyprmosaic-layout-cycle"
rm -f "$LIBDIR/hd-layout-cycle"
ln -s ../../bin/hyprmosaic-layout-cycle "$LIBDIR/hd-layout-cycle"
echo "layout cycle: $PREFIX/bin/hyprmosaic-layout-cycle"
install -Dm755 "$ROOT/ui/settings/hyprmosaic-power-watch" "$LIBDIR/hyprmosaic-power-watch"
subst() { # file mode dest -- @HYPRMOSAIC_PREFIX@ -> PREFIX, as for the fragments
    python3 -c 'import sys; sys.stdout.write(sys.stdin.read().replace("@HYPRMOSAIC_PREFIX@", sys.argv[1]))' "$PREFIX" < "$1" > "$3.tmp"
    chmod "$2" "$3.tmp" && mv -f "$3.tmp" "$3"
}
mkdir -p "$PREFIX/bin" "$PREFIX/share/applications"
subst "$ROOT/ui/settings/hyprmosaic-settings" 755 "$PREFIX/bin/hyprmosaic-settings"
sed "s|^Exec=hyprmosaic-settings\$|Exec=$PREFIX/bin/hyprmosaic-settings|" "$ROOT/ui/settings/hyprmosaic-settings.desktop" \
    > "$PREFIX/share/applications/hyprmosaic-settings.desktop"
echo "settings app: $PREFIX/bin/hyprmosaic-settings (QML in $SHARE)"
# The search tools (`define`, `tr`) come switched ON with the native
# install -- unless already set either way (hdpanel seed never overrides).
# They need curl and jq.
if "$LIBDIR/hdpanel" seed plugin:hyprmosaic:search:dictionary true plugin:hyprmosaic:search:translate true >/dev/null 2>&1; then
    echo "search tools: Dictionary + Translate on (Settings > Overview > Search)"
else
    echo "search tools: could not seed defaults (hdpanel seed failed)" >&2
fi
# Mosaic comes ON with the native install too (user, 2026-10-18): Super+Shift+R
# cycles Dwindle -> Scrolling -> Mosaic. Desktops keep their own layout
# until you switch one; mosaic:default (new desktops in Mosaic) stays off.
if "$LIBDIR/hdpanel" seed plugin:hyprmosaic:mosaic:enabled true >/dev/null 2>&1; then
    echo "mosaic: on (Super+Shift+R cycles Dwindle -> Scrolling -> Mosaic; Settings > Mosaic)"
else
    echo "mosaic: could not seed the default (hdpanel seed failed)" >&2
fi
for t in curl jq; do
    command -v "$t" >/dev/null 2>&1 || echo "search tools: needs $t (define/translate)" >&2
done
# This version's 40-panel.lua, from the settings already saved (hdpanel
# refresh, which changes none of them): a switch a release turns on by
# default -- Super+D's show desktop -- is bound without a visit to them.
if "$LIBDIR/hdpanel" refresh >/dev/null 2>&1; then
    echo "keybinds: 40-panel.lua rewritten from your settings (show desktop on Super+D unless you turned it off)"
else
    echo "keybinds: could not rewrite 40-panel.lua (hdpanel refresh failed)" >&2
fi
command -v qs >/dev/null 2>&1 || echo "settings app: needs Quickshell 0.3 (qs) to run" >&2
