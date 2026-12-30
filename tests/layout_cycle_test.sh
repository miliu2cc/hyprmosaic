#!/usr/bin/env bash
# Test ui/bin/hd-layout-cycle with a private PATH that records calls to
# hyprctl, gdbus and notify-send.
#
# Covers: the cycle order (dwindle -> scrolling -> mosaic -> dwindle), Mosaic
# only while plugin:hyprmosaic:mosaic:enabled is on (and not at all when the
# option does not exist), the 45-workspace-layouts.lua fragment (one line per
# workspace, replaced in place, numeric order, mode kept), the live rule, the
# notification only when a daemon owns org.freedesktop.Notifications.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
SCRIPT=$ROOT/ui/bin/hd-layout-cycle
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fails=0
check() { # name cond...
    local name=$1; shift
    if "$@"; then echo "  ok   $name"; else echo "  FAIL $name"; fails=$((fails + 1)); fi
}

FAKE=$T/bin; mkdir -p "$FAKE"
LOG=$T/log
cat > "$FAKE/hyprctl" <<'EOF'
#!/usr/bin/env bash
echo "hyprctl $*" >> "$LOG"
case "$1" in
  activeworkspace) printf '{"id": %s, "tiledLayout": "%s"}\n' "$FAKE_WS" "$FAKE_LAYOUT" ;;
  getoption)
    case "$FAKE_MOSAIC" in
      on) echo '{"option": "plugin:hyprmosaic:mosaic:enabled", "int": 1, "set": true}' ;;
      bool) echo '{"option": "plugin:hyprmosaic:mosaic:enabled", "bool": true, "set": true}' ;;
      off) echo '{"option": "plugin:hyprmosaic:mosaic:enabled", "int": 0, "set": true}' ;;
      *) echo "no such option" ;;
    esac ;;
  eval) echo "${FAKE_EVAL:-ok}" ;;
  keyword) echo "${FAKE_KEYWORD:-ok}" ;;
  *) exit 1 ;;
esac
EOF
cat > "$FAKE/gdbus" <<'EOF'
#!/usr/bin/env bash
echo "gdbus $*" >> "$LOG"
echo "($FAKE_NOTIFIER,)"
EOF
cat > "$FAKE/notify-send" <<'EOF'
#!/usr/bin/env bash
echo "notify-send $*" >> "$LOG"
EOF
chmod +x "$FAKE"/*
for tool in bash jq timeout mktemp awk sort chmod mv mkdir flock rm; do
    p=$(command -v "$tool") && ln -sf "$p" "$FAKE/$tool"
done

export LOG HOME=$T/home XDG_CONFIG_HOME=$T/home/.config
unset HYPRMOSAIC_FRAGMENTS
FRAG=$XDG_CONFIG_HOME/hypr/hyprmosaic/45-workspace-layouts.lua
mkdir -p "$HOME"

run() { # ws layout mosaic notifier
    : > "$LOG"
    FAKE_WS=$1 FAKE_LAYOUT=$2 FAKE_MOSAIC=$3 FAKE_NOTIFIER=$4 PATH=$FAKE "$SCRIPT"
}
rules() { grep -E '^hl\.workspace_rule' "$FRAG" | tr '\n' '|'; }
logged() { grep -qF -- "$1" "$LOG"; }

echo "layout_cycle_test:"
run 1 dwindle on false; rc=$?
check "exit 0" [ $rc = 0 ]
check "dwindle -> scrolling, persisted" [ "$(rules)" = 'hl.workspace_rule({ workspace = "1", layout = "scrolling" })|' ]
check "fragment has the 45-workspace-layouts header" grep -q '^-- hyprmosaic fragment 45-workspace-layouts' "$FRAG"
check "applied live" logged 'hyprctl eval hl.workspace_rule({ workspace = "1", layout = "scrolling" })'
check "no daemon: no notify-send" bash -c "! grep -q '^notify-send' '$LOG'"
check "no daemon: asked the bus" logged 'NameHasOwner org.freedesktop.Notifications'

chmod 600 "$FRAG"
run 2 scrolling on true
check "scrolling -> mosaic while Mosaic is on" logged 'layout = "mosaic"'
check "notify-send when a daemon owns the name" logged 'notify-send -a HyprMosaic -t 2000 Workspace layout set to Mosaic'
check "fragment mode kept (0600)" [ "$(stat -c %a "$FRAG")" = 600 ]

run 10 scrolling off false
check "scrolling -> dwindle while Mosaic is off" logged 'hyprctl eval hl.workspace_rule({ workspace = "10", layout = "dwindle" })'
run 3 scrolling missing false
check "scrolling -> dwindle without the plugin's option" logged 'hyprctl eval hl.workspace_rule({ workspace = "3", layout = "dwindle" })'
run 2 mosaic on false
check "mosaic -> dwindle" logged 'hyprctl eval hl.workspace_rule({ workspace = "2", layout = "dwindle" })'
check "one line per workspace, replaced in place, numeric order" \
    [ "$(rules)" = 'hl.workspace_rule({ workspace = "1", layout = "scrolling" })|hl.workspace_rule({ workspace = "2", layout = "dwindle" })|hl.workspace_rule({ workspace = "3", layout = "dwindle" })|hl.workspace_rule({ workspace = "10", layout = "dwindle" })|' ]

run -4 scrolling bool false
run 4 dwindle on false
check "signed workspace ids survive later changes" grep -qF 'workspace = "-4", layout = "mosaic"' "$FRAG"
run special dwindle on false 2>/dev/null; rc=$?
check "a non-numeric workspace is refused" [ $rc != 0 ]

# --set WORKSPACE LAYOUT: the overview's desktop menu (Layout). That desktop,
# not the active one; the same fragment and live rule; anything but a number
# and one of the three layouts refused before anything runs.
setrun() { # mosaic args...
    : > "$LOG"
    local m=$1; shift
    FAKE_WS=99 FAKE_LAYOUT=dwindle FAKE_MOSAIC=$m FAKE_NOTIFIER=false PATH=$FAKE "$SCRIPT" "$@" 2>/dev/null
}
setrun on --set 7 scrolling; rc=$?
check "--set: exit 0" [ $rc = 0 ]
check "--set: that desktop, live" logged 'hyprctl eval hl.workspace_rule({ workspace = "7", layout = "scrolling" })'
check "--set: never asked the active workspace" bash -c "! grep -q 'activeworkspace' '$LOG'"
check "--set: persisted in the fragment" grep -qF 'hl.workspace_rule({ workspace = "7", layout = "scrolling" })' "$FRAG"
setrun on --set 8 mosaic
check "--set mosaic while Mosaic is on" logged 'layout = "mosaic"'
setrun off --set 8 mosaic; rc=$?
check "--set mosaic refused while Mosaic is off" [ $rc = 2 ]
check "--set mosaic off: nothing applied" bash -c "! grep -q 'eval' '$LOG'"
for bad in "7;id dwindle" "7 dwindle;id" "-1 dwindle" "7 master" "7" "7 dwindle extra" '$(id) dwindle'; do
    # shellcheck disable=SC2086
    setrun on --set $bad; rc=$?
    check "--set refuses: $bad" [ $rc = 2 ]
done
check "--set refused: nothing reached hyprctl" bash -c "! grep -q 'eval' '$LOG'"

before=$(cat "$FRAG")
export HYPRMOSAIC_FRAGMENTS="$T/custom fragments"
setrun on --set 5 dwindle & first=$!
setrun on --set 6 scrolling & second=$!
check "first concurrent --set succeeded" wait "$first"
check "second concurrent --set succeeded" wait "$second"
custom="$HYPRMOSAIC_FRAGMENTS/45-workspace-layouts.lua"
check "concurrent --set keeps the first rule" grep -qF 'workspace = "5", layout = "dwindle"' "$custom"
check "concurrent --set keeps the second rule" grep -qF 'workspace = "6", layout = "scrolling"' "$custom"
check "custom fragment path leaves the default path untouched" [ "$before" = "$(cat "$FRAG")" ]
unset HYPRMOSAIC_FRAGMENTS

FAKE_EVAL=unsupported run 11 dwindle on false
check "unsupported eval falls back to keyword" logged 'hyprctl keyword workspace 11, layout:scrolling'
FAKE_EVAL=unsupported FAKE_KEYWORD=refused run 11 scrolling on true 2>/dev/null; rc=$?
check "failed live update returns an error" [ $rc != 0 ]
check "failed live update sends no success notification" bash -c "! grep -q '^notify-send' '$LOG'"
HYPRMOSAIC_FRAGMENTS="$FRAG" setrun on --set 12 scrolling; rc=$?
check "failed save returns an error" [ $rc != 0 ]
check "failed save sends no live update" [ ! -s "$LOG" ]

echo "layout_cycle_test: $([ $fails = 0 ] && echo OK || echo "$fails FAILED")"
exit $((fails > 0))
