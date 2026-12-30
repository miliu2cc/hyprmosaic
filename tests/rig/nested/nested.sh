#!/usr/bin/env bash
# nested.sh start [--so PATH] | stop | sig | sock | log | h ARGS... | shot [FILE]
# Example: nested.sh h dispatch 'hl.dsp.exec_cmd("foot")'
set -eu -o pipefail

die() { echo "nested: $*" >&2; exit 1; }
here=$(dirname "$(readlink -f "$0")")
root=$(realpath "$here/../../..")
cfg="$here/hyprland.lua"
# A private runtime keeps systemctl --user and plugin state off the host.
# Leave room in sun_path for /hypr/<signature>/.socket2.sock (82 bytes).
key=$(sha256sum <<< "$cfg")
run="${XDG_RUNTIME_DIR:?}/hm-${key:0:6}"

# A manually launched compositor could use the same config. Only manage the
# one started with this checkout's private runtime, even before IPC is ready.
find_pid() {
    local pid
    while read -r pid; do
        if [[ $(ps -ww -o args= -p "$pid") == "Hyprland -c $cfg" ]] &&
            grep -zFxq "XDG_RUNTIME_DIR=$run" "/proc/$pid/environ" 2>/dev/null; then
            echo "$pid"
            return 0
        fi
    done < <(pgrep -u "$UID" -f '^Hyprland -c ')
    return 1
}

instance() {
    pid=$(find_pid) || return 1
    # An empty signature or Wayland socket can select the live session.
    read -r sig socket < <(XDG_RUNTIME_DIR="$run" hyprctl instances | awk -v p="$pid" '
        /^instance / { sig = $2; sub(/:$/, "", sig) }
        /pid:/       { found = ($2 == p) }
        /wl socket:/ && found { print sig, $3 }') || return 1
    [[ -n $sig && -n $socket && -S $run/$socket ]]
}

hc() {
    XDG_RUNTIME_DIR="$run" HYPRLAND_INSTANCE_SIGNATURE="$sig" hyprctl --instance "$sig" "$@"
}

stop() {
    local pid
    pid=$(find_pid) || return 0
    kill "$pid"
    for _ in {1..50}; do
        if ! kill -0 "$pid" 2>/dev/null; then
            echo "stopped $pid"
            return 0
        fi
        sleep 0.1
    done
    die "pid $pid is still shutting down"
}

# Only the outer window belongs to the host. Keep the original empty-workspace
# placement when jq is available, otherwise leave it where it opened.
place_window() {
    command -v jq >/dev/null || return 0
    local clients monitors empty addr
    clients=$(hyprctl -j clients) || return 1
    monitors=$(hyprctl -j monitors) || return 1
    empty=$(jq -sr '
        ((.[0] | map(.workspace.id)) + (.[1] | map(.activeWorkspace.id))) as $busy |
        ([range(1; 11)] - $busy)[0] // empty' <<< "$clients $monitors") || return 1
    [[ -n $empty ]] || return 0
    for _ in {1..20}; do
        addr=$(hyprctl -j clients | jq -r --argjson p "$pid" 'first(.[] | select(.pid == $p) | .address) // empty') || return 1
        if [[ -n $addr ]]; then
            hyprctl dispatch "hl.dsp.window.move({ workspace = \"$empty\", follow = false, window = \"address:$addr\" })" >/dev/null || return 1
            echo "nested window on empty desktop $empty"
            return 0
        fi
        sleep 0.1
    done
    return 1
}

case ${1:-} in
    start)
        so=${HYPRMOSAIC_SO:-$root/hyprmosaic.so}
        if [[ $# == 3 && $2 == --so ]]; then
            so=$3
        elif [[ $# != 1 ]]; then
            die "usage: $0 start [--so PATH]"
        fi
        [[ -f $so && -s $so && -r $so ]] || die "missing or unreadable plugin: $so"
        so=$(realpath "$so")
        host=${HOST_WAYLAND:-${WAYLAND_DISPLAY:-}}
        [[ -n $host ]] || die "run from a Wayland session or set HOST_WAYLAND"
        [[ $host == /* ]] || host="$XDG_RUNTIME_DIR/$host"
        [[ -S $host ]] || die "no host Wayland socket at $host"

        (( ${#run} <= 25 )) || die "runtime directory too long for Hyprland sockets: $run"
        mkdir -m700 -p "$run" "$run/state" "$run/config"
        exec 9>"$run/lock"
        flock -n 9 || die "start already in progress"
        if pid=$(find_pid); then
            die "already running (pid $pid); stop it before switching builds"
        fi
        echo "plugin $so"
        if [[ $so == "$root/hyprmosaic.so" ]]; then
            # Keep the mapped inode safe across relinks, beside the built helpers.
            mkdir -p "$root/.build"
            cp --reflink=auto --remove-destination "$so" "$root/.build/hyprmosaic-nested.so"
            so="$root/.build/hyprmosaic-nested.so"
        fi
        # As in the headless rig, avoid libseat's builtin seatd fallback. It
        # forks a second process with the compositor's exact command line.
        env -u HYPRLAND_INSTANCE_SIGNATURE -u WAYLAND_SOCKET -u DISPLAY \
            LIBSEAT_BACKEND=logind GIO_USE_VFS=local GSETTINGS_BACKEND=memory \
            HYPRMOSAIC_TRAY=0 HYPRMOSAIC_SO="$so" WAYLAND_DISPLAY="$host" \
            HYPRLAND_NO_SD_NOTIFY=1 HYPRLAND_NO_SD_VARS=1 HYPRLAND_NO_SD_TARGET=1 \
            XDG_RUNTIME_DIR="$run" XDG_STATE_HOME="$run/state" XDG_CONFIG_HOME="$run/config" \
            setsid dbus-run-session -- Hyprland -c "$cfg" 9>&- >"$run/log.txt" 2>&1 </dev/null &
        launcher=$!
        for _ in {1..100}; do
            if instance && hc plugin list | grep -q '^Plugin hyprmosaic '; then
                place_window || echo "nested window left where it opened" >&2
                if [[ -x $here/bg && -f $here/tropical.jpg ]]; then
                    WAYLAND_DISPLAY="$run/$socket" GDK_BACKEND=wayland setsid "$here/bg" "$here/tropical.jpg" 9>&- </dev/null >/dev/null 2>&1 &
                fi
                echo "pid $pid sig $sig socket $run/$socket log $run/log.txt"
                exit 0
            fi
            kill -0 "$launcher" 2>/dev/null || break
            sleep 0.1
        done
        stop
        die "Hyprland or HyprMosaic failed to start (see $run/log.txt)" ;;
    stop) stop ;;
    log) echo "$run/log.txt" ;;
    sig|sock|h|shot)
        instance || die "nested instance not running"
        case $1 in
            sig) echo "$sig" ;;
            sock) echo "$run/$socket" ;;
            h) shift; hc "$@" ;;
            shot) WAYLAND_DISPLAY="$run/$socket" grim "${2:-$run/shot.png}" && echo "${2:-$run/shot.png}" ;;
        esac ;;
    *) die "usage: $0 start [--so PATH] | stop | sig | sock | log | h ARGS... | shot [FILE]" ;;
esac
