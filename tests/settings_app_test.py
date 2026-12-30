#!/usr/bin/env python3
"""The standalone settings app (settings/) and hdpanel's native paths, checked
without a compositor (native port B1, A18-A20). Part of `make check`.

  - settings/ imports nothing from the Omarchy shell (qs.Commons / qs.Ui) and
    its Schema.js / Model.js / mark are the panel's own files (symlinks), so
    the two front ends cannot drift: Quickshell refuses imports from outside the
    app's directory, which is why they are links and not ../ imports;
  - hdpanel's automatic Mosaic binds include the arrow keys only on Omarchy;
  - both desktops restore the user's animation snapshot, fall back to
    `default` for vanished curves and request a reload with no snapshot;
  - the hyprmosaic-settings launcher on Omarchy: the panel when the Omarchy
    shell answers, the standalone app when it does not.
"""
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import importlib.util
from importlib.machinery import SourceFileLoader
from unittest.mock import patch

# python3 on PATH is this interpreter, not a version manager's shim (issue #15).
import pathlib as _pl, sys as _sys
_sys.path.insert(0, str(_pl.Path(__file__).resolve().parent))
import realpython  # noqa: E402
realpython.pin()

ROOT = pathlib.Path(__file__).resolve().parent.parent
fails = 0


def check(name, ok, detail=""):
    global fails
    print("%-58s %s" % (name, "ok" if ok else "FAIL " + detail))
    if not ok:
        fails += 1


# ---------------------------------------------------------------- the app
for qml in sorted((ROOT / "ui" / "settings").glob("*.qml")):
    text = qml.read_text()
    check("%s: no Omarchy shell imports" % qml.name, not re.search(r"^\s*import\s+qs\.", text, re.M))
    check("%s: no ../ imports (Quickshell blackholes them)" % qml.name, not re.search(r'^\s*import\s+"\.\./', text, re.M))
for f in ("Schema.js", "Model.js", "hyprmosaic-icon.png"):
    p = ROOT / "ui" / "settings" / f
    check("settings/%s is the panel's file" % f,
          p.is_symlink() and p.resolve() == (ROOT / "ui" / f).resolve())

# Every row type and condition the panel renders, the app renders too.
panel = (ROOT / "ui" / "HyprMosaicPanel.qml").read_text()
app = (ROOT / "ui" / "settings" / "SettingsPage.qml").read_text()
for kind in sorted(set(re.findall(r'case "(\w+)": return \w+Control', panel))):
    check("row type %s handled" % kind, ('case "%s": return' % kind) in app)
for cond in sorted(set(re.findall(r'case "(\w+)": return k', panel))):
    check("condition %s handled" % cond, ('case "%s": return' % cond) in app)


# ---------------------------------------------------------------- hdpanel
def load(integration):
    os.environ.pop("HYPRMOSAIC_NO_OMARCHY", None)
    os.environ["HYPRMOSAIC_INTEGRATION"] = integration
    # No compositor: hyprctl() must find nothing rather than a real session.
    os.environ["XDG_RUNTIME_DIR"] = tempfile.mkdtemp()
    os.environ["HYPRLAND_INSTANCE_SIGNATURE"] = "none"
    os.environ["PATH"] = "/nonexistent"  # no hyprmosaic-integration CLI either
    # load_module() is gone in newer Pythons: spec + exec_module instead.
    loader = SourceFileLoader("hdpanel_" + integration, str(ROOT / "ui" / "bin" / "hdpanel"))
    m = importlib.util.module_from_spec(importlib.util.spec_from_loader(loader.name, loader))
    loader.exec_module(m)
    m.LAYOUT_CYCLE = pathlib.Path("/x/hd-layout-cycle")
    return m


path_save = os.environ.get("PATH", "")
om = load("omarchy")
check("integration forced omarchy", om.integration() == "omarchy")
na = load("none")
check("integration forced none", na.integration() == "none")

for backend in (om, na):
    desktop = backend.integration()
    auto = backend.mosaic_lua({"keys": {backend.MOSAIC_CYCLE: "auto", backend.MOSAIC_FOCUS: "auto"}})
    check(f"{desktop}: auto only binds the workspace layout cycle",
          [line for line in auto if line.strip().startswith("hl.")] == [
              "hl.unbind('SUPER + SHIFT + R')",
              "hl.bind('SUPER + SHIFT + R', hl.dsp.exec_cmd('/x/hd-layout-cycle'), { description = 'Cycle workspace layout' })",
          ], repr(auto))
    check(f"{desktop}: disabled chords leave all shortcuts alone",
          not backend.mosaic_lua({"keys": {backend.MOSAIC_CYCLE: "none", backend.MOSAIC_FOCUS: "none"}}))
    check(f"{desktop}: disabling Mosaic releases explicit shortcuts",
          not backend.mosaic_lua({"keys": {backend.MOSAIC_ON: False, backend.MOSAIC_FOCUS: "SUPER"}}))
    custom = backend.mosaic_lua({"keys": {backend.MOSAIC_CYCLE: "SUPER + M", backend.MOSAIC_FOCUS: "SUPER + ALT"}})
    check(f"{desktop}: custom bindings are independent of desktop detection",
          "hl.unbind('SUPER + M')" in custom and all("hyprmosaic_omarchy" not in line for line in custom))
    for arrow, direction in (("LEFT", "l"), ("RIGHT", "r"), ("UP", "u"), ("DOWN", "d")):
        check(f"{desktop}: {arrow} binds both focus and swap",
              any(line.startswith(f"hl.bind('SUPER + ALT + {arrow}', hl.plugin.hyprmosaic.focus('{direction}')") for line in custom)
              and any(line.startswith(f"hl.bind('SUPER + ALT + SHIFT + {arrow}', hl.plugin.hyprmosaic.swap('{direction}')") for line in custom))
    shifted = "\n".join(backend.mosaic_lua({"keys": {backend.MOSAIC_FOCUS: "SUPER + SHIFT"}}))
    check(f"{desktop}: focus with Shift does not bind swap on top of it",
          shifted.count("hl.plugin.hyprmosaic.focus(") == 4 and "hl.plugin.hyprmosaic.swap(" not in shifted)

overrides = [
    {"name": "global", "enabled": True, "speed": 8.0, "bezier": "default", "style": ""},
    {"name": "windowsOut", "enabled": True, "speed": 4.0, "bezier": "snappy", "style": "popin 80%"},
]
leaves = [dict(a, overridden=True) for a in overrides] + [{"name": "border", "overridden": False}]
for backend in (om, na):
    desktop = backend.integration()
    store = {"keys": {backend.SLIDE_KEY: False}}
    with patch.object(backend, "getoption", return_value=True), \
         patch.object(backend, "anim_tree", return_value=(leaves, {"default", "snappy"})) as tree, \
         patch.object(backend, "eval_lua", return_value=True) as apply:
        backend.apply_live_many([("animations:enabled", False)], store)
        check(f"{desktop}: snapshot keeps only overridden animations", store.get("animSnapshot") == overrides)
        off = apply.call_args.args[0]
        check(f"{desktop}: off disables global, overrides and windowsMove",
              re.findall(r"leaf = '([^']+)', enabled = false", off) == ["global", "windowsOut", "windowsMove"])
        backend.apply_live_many([("animations:enabled", True)], store)
        on, slide = [call.args[0] for call in apply.call_args_list[-2:]]
        check(f"{desktop}: on restores the user's closing animation",
              "leaf = 'windowsOut', enabled = true" in on and "bezier = 'snappy'" in on and "style = 'popin 80%'" in on)
        check(f"{desktop}: windowsMove inherits global when windows has no override",
              "leaf = 'windowsMove', enabled = true, speed = 8.0, bezier = 'default'" in on)
        check(f"{desktop}: saved desktop slide preference wins", "leaf = 'workspaces', enabled = false" in slide)
        tree.return_value = (leaves, {"default"})
        on, restored = backend.compositor_anim_lua(True, store)
        check(f"{desktop}: a missing curve falls back to default",
              restored and "bezier = 'default', style = 'popin 80%'" in on)
        _, restored = backend.compositor_anim_lua(True, {})
        check(f"{desktop}: no snapshot requests a reload", restored is False)

with patch.object(na, "anim_tree", return_value=([], {"default", "snappy"})):
    windows = dict(overrides[1], name="windows")
    store = {"animSnapshot": [*overrides, windows]}
    on, _ = na.compositor_anim_lua(True, store)
    check("windowsMove inherits the windows curve without its popin style",
          "leaf = 'windowsMove', enabled = true, speed = 4.0, bezier = 'snappy' }" in on)
    windows["enabled"] = False
    on, _ = na.compositor_anim_lua(True, store)
    check("windowsMove stays off with its parent", "leaf = 'windowsMove', enabled = false" in on)
    store["animSnapshot"].append(dict(overrides[0], name="windowsMove", speed=2.0))
    on, _ = na.compositor_anim_lua(True, store)
    check("explicit windowsMove wins over its parent", "leaf = 'windowsMove', enabled = true, speed = 2.0" in on)
    _, restored = na.compositor_anim_lua(True, {"animSnapshot": [dict(overrides[0], bezier="spring:snappy")]})
    check("spring curves are resolved by reloading the config", restored is False)

for backend in (om, na):
    desktop = backend.integration()
    with tempfile.TemporaryDirectory() as d:
        backend.FRAGDIR = pathlib.Path(d)
        path = backend.FRAGDIR / backend.LAYOUTS_FRAG
        chosen = {"10": "scrolling", "2": "mosaic", "-1": "dwindle", "4": "mosaic"}
        backend.write_workspace_layouts(chosen)
        check(f"{desktop}: layout rules round-trip", backend.workspace_layouts() == chosen)
        original = path.read_text()
        check(f"{desktop}: layouts sorted by workspace number",
              original.index('"-1"') < original.index('"2"') < original.index('"10"'))
        live = [{"id": 1, "tiledLayout": "mosaic"}, {"id": 2, "tiledLayout": "mosaic"},
                {"id": 10, "tiledLayout": "scrolling"}]
        with patch.object(backend, "hyprctl", return_value=json.dumps(live)), patch.object(backend, "eval_lua") as apply:
            backend.revert_mosaic_workspaces("scrolling", chosen_too=False)
            fallback = "hl.workspace_rule({ workspace = '1', layout = 'scrolling' })"
            check(f"{desktop}: disabling the default preserves explicit choices",
                  path.read_text() == original and apply.call_args.args == (fallback,))
            backend.revert_mosaic_workspaces("scrolling", chosen_too=True)
            check(f"{desktop}: disabling Mosaic resets saved Mosaic rules, including inactive workspaces",
                  backend.workspace_layouts() == {**chosen, "2": "dwindle", "4": "dwindle"})
            check(f"{desktop}: live rules distinguish inherited and explicit layouts",
                  apply.call_args.args == (fallback + "\nhl.workspace_rule({ workspace = '2', layout = 'dwindle' })",))
os.environ["PATH"] = path_save


# ------------------------------------------------- the launcher on Omarchy
# A forced-Omarchy desktop whose panel does not answer (no Omarchy shell
# running) used to exit 0 having opened nothing; it must fall back to the
# standalone app. A fake `qs` records every call and answers like 0.3.1:
# 255 for "No running instances", 0 when the panel is there.
def launch(panel_answers, *args):
    with tempfile.TemporaryDirectory() as d:
        log = pathlib.Path(d) / "qs.log"
        qs = pathlib.Path(d) / "qs"
        qs.write_text('#!/bin/sh\necho "$*" >> "%s"\n'
                      'case "$*" in\n'
                      '  *"ipc call local.hyprmosaic"*) [ "$PANEL" = 1 ] && exit 0; exit 255 ;;\n'
                      '  *"ipc call hyprmosaic-settings"*) exit 255 ;;\n'
                      'esac\nexit 0\n' % log)
        qs.chmod(0o755)
        env = {"PATH": "%s:/usr/bin:/bin" % d, "HOME": d, "HYPRMOSAIC_INTEGRATION": "omarchy",
               "PANEL": "1" if panel_answers else "0"}
        r = subprocess.run(["sh", str(ROOT / "ui" / "settings" / "hyprmosaic-settings")] + list(args),
                           env=env, capture_output=True, text=True, timeout=20)
        return r.returncode, (log.read_text().splitlines() if log.exists() else [])


rc, calls = launch(True)
check("omarchy, panel up: the panel opens, nothing else",
      rc == 0 and len(calls) == 1 and "ipc call local.hyprmosaic open" in calls[0], repr(calls))
rc, calls = launch(False)
check("omarchy, no shell: falls back to the standalone app",
      rc == 0 and calls and "ipc call local.hyprmosaic open" in calls[0]
      and calls[-1].startswith("-n -p ") and calls[-1].endswith("settings/shell.qml"), repr(calls))
rc, calls = launch(False, "--pane", "dock")
check("omarchy, no shell: the deep link reaches the standalone app",
      rc == 0 and calls and calls[-1].startswith("-n -p "), repr(calls))
rc, calls = launch(False, "--close")
check("omarchy, no shell: close starts nothing",
      rc == 0 and not any(c.startswith("-n -p ") for c in calls), repr(calls))

# ---------------------------------------------------------------- Keybinds
meta = {m["key"]: m for m in na.KEY_META}
check("keybinds: the scroll keys rebind (reload), in their own group",
      all(meta[na.PLUGIN + k].get("reload") and meta[na.PLUGIN + k]["group"] == "keybinds" for k in ("binds:scroll_desktops", "binds:scroll_desktops_mods")))
check("keybinds: power profiles never change binds", "keybinds" in na.PROFILE_SKIP and not na.profile_key(na.PLUGIN + "binds:scroll_desktops"))
check("animation: the two desktop-change toggles, on by default",
      all(meta[na.PLUGIN + "animation:" + k]["default"] is True and meta[na.PLUGIN + "animation:" + k]["group"] == "animation" for k in ("desktop_keyboard", "desktop_focus")))
check("keybinds: modmask names", na.mods_text(64) == "SUPER" and na.mods_text(72) == "SUPER + ALT" and na.mods_text(0) == "")
check("keybinds: chord text", na.chord_text("SUPER", "mouse_down") == "SUPER + mouse_down" and na.chord_text("", "mouse:272") == "mouse:272")
opts = [o["value"] for o in na.chord_options(na.SCROLL_MODS, "CTRL + SUPER")]
check("keybinds: scroll modifier choices keep a hand-set chord", opts[0] == "SUPER" and "CTRL + SUPER" in opts)
# The Keybinds section's rows each name a known control and bind row.
schema = (ROOT / "ui" / "Schema.js").read_text()
check("schema: a keybinds section", 'id: "keybinds", title: "Keybinds"' in schema)
check("schema: every bind row id is one hdpanel fills",
      set(re.findall(r'bind: "(\w+)"', schema)) <= set(na.BIND_ROWS.values()) | set(na.OWN_DESCS.values()) | {"overview", "layout_cycle", "other"})

# The switches that BIND (the panel used to show these rows with nothing to
# press: "Not bound by default: bind ... in your config").
check("keybinds: every toggle row is an hdpanel bind switch",
      set(re.findall(r'toggle: "(\w+)"', schema)) == set(na.BIND_SWITCHES))
check("keybinds: Mosaic and the auto cycle are on at first save",
      na.mosaic_state({}) == (True, False) and na.mosaic_chords({})[0] == "SUPER + SHIFT + R")
txt = "\n".join(na.keybinds_lua({}))
check("keybinds: default window commands are guarded",
      txt.count("hl.bind(") == 3 and "pcall(function() return hl.plugin.hyprmosaic.show_desktop() end)" in txt
      and "hl.unbind('SUPER + D')" in txt and "hl.bind('SUPER + D', action, { description = 'Show desktop' })" in txt)
check("keybinds: minimize uses Super+N and never toggles a minimized window",
      "pcall(function() return hl.plugin.hyprmosaic.minimize('only') end)" in txt
      and "hl.unbind('SUPER + N')" in txt and "hl.bind('SUPER + N', action, { description = 'Minimize window' })" in txt)
check("keybinds: Super+Shift+N restores the last minimized window",
      "pcall(function() return hl.plugin.hyprmosaic.minimize('restore') end)" in txt
      and "hl.bind('SUPER + SHIFT + N', action, { description = 'Restore last minimized window' })" in txt)
check("keybinds: disabling the three defaults frees all window shortcuts",
      na.keybinds_lua({"binds": {"minimize": False, "restore": False, "show_desktop": False}}) == [])
txt = "\n".join(na.keybinds_lua({"binds": {"settings": True}}))
check("keybinds: settings on = Super+Comma", "hl.bind('SUPER + COMMA', action, { description = 'HyprMosaic settings' })" in txt)
old_dock_key = na.PLUGIN + "dock:hot_keys"
txt = "\n".join(na.keybinds_lua({"keys": {old_dock_key: True}}))
check("keybinds: legacy dock settings cannot take number keys",
      "code:" not in txt and ".hotkey(" not in txt and old_dock_key not in meta and 'bind: "hotkeys"' not in schema)
with tempfile.TemporaryDirectory() as d:
    na.FRAGDIR = pathlib.Path(d)
    na.STORE = pathlib.Path(d) / "panel.json"
    reloads = []
    na.hyprctl = lambda *a: reloads.append(a) or ""
    na.cmd_bind_set(["minimize", "on"])
    frag = (pathlib.Path(d) / na.PANEL_FRAG).read_text()
    check("bind-set minimize on: 40-panel.lua binds it under hyprmosaic_loaded(), reloads",
          "if hyprmosaic_loaded and hyprmosaic_loaded() then" in frag and "hl.bind('SUPER + N'" in frag and ("reload",) in reloads)
    check("bind-set: the dump reports it", na.bind_switches(na.load_store()) == {"minimize": True, "restore": True, "settings": False, "show_desktop": True, "last_window": False})
    reloads.clear()
    na.cmd_bind_set(["minimize", "off"])
    check("bind-set minimize off: gone, and reloads",
          "SUPER + N" not in (pathlib.Path(d) / na.PANEL_FRAG).read_text() and ("reload",) in reloads)

# REFRESH (make install's): 40-panel.lua as this version writes it, from the
# settings already saved, panel.json untouched -- so a switch a release turns
# on by default (Super+D) is bound without a visit to the settings, and one
# turned off stays off.
import contextlib as _cl, io as _io
with tempfile.TemporaryDirectory() as d:
    na.FRAGDIR = pathlib.Path(d)
    na.STORE = pathlib.Path(d) / "panel.json"
    reloads = []
    na.hyprctl = lambda *a: reloads.append(a) or ""
    with _cl.redirect_stdout(_io.StringIO()):
        na.cmd_refresh([])
    frag = (pathlib.Path(d) / na.PANEL_FRAG).read_text()
    check("refresh, settings never touched: 40-panel.lua binds Super+D to show desktop",
          "hl.bind('SUPER + D', action, { description = 'Show desktop' })" in frag)
    check("refresh: panel.json not written, nothing reloaded", not na.STORE.exists() and all(call[0] == "getoption" for call in reloads))
    na.STORE.write_text('{"binds": {"show_desktop": false, "minimize": true}}')
    before = na.STORE.read_text()
    with _cl.redirect_stdout(_io.StringIO()):
        na.cmd_refresh([])
    frag = (pathlib.Path(d) / na.PANEL_FRAG).read_text()
    check("refresh: a switch turned off stays off, one turned on stays on",
          "hl.bind('SUPER + D'" not in frag and "hl.bind('SUPER + N'" in frag)
    check("refresh: panel.json byte for byte as it was", na.STORE.read_text() == before)

# Nix upgrades the panel during a parse, with compositor IPC unavailable.
with tempfile.TemporaryDirectory() as d:
    offline = load("none")
    offline.FRAGDIR = pathlib.Path(d)
    offline.STORE = offline.FRAGDIR / "panel.json"
    text_size = offline.PLUGIN + "general:text_size"
    saved = {"keys": {old_dock_key: True, offline.MOSAIC_CYCLE: "SUPER + M", text_size: "system"},
             "profiles": {"ac": {text_size: "system"}, "battery": {text_size: "custom"}},
             "binds": {"minimize": False}, "bindChords": {"restore": "SUPER + ALT + N"}}
    offline.STORE.write_text(json.dumps(saved))
    panel_path = offline.FRAGDIR / offline.PANEL_FRAG
    panel_path.write_text("-- stale bindings\n" + offline.BEGIN + "\n-- keep me\n" + offline.END + "\n")
    offline.main(["hdpanel", "refresh", "--offline"])
    frag = panel_path.read_text()
    loaded = offline.load_store()
    check("retired text size falls back to default in the fragment, settings and power profiles",
          "text_size = 'default'" in frag and loaded["keys"][text_size] == "default"
          and loaded["profiles"]["ac"][text_size] == "default" and loaded["profiles"]["battery"][text_size] == "custom")
    check("offline refresh: keeps custom chords and disabled switches",
          "hl.bind('SUPER + M'" in frag and "hl.bind('SUPER + ALT + N'" in frag
          and "hl.bind('SUPER + N'" not in frag and "hl.bind('SUPER + SHIFT + R'" not in frag)
    check("offline refresh: no live session, retired dock keys or gesture migration",
          offline._env() is None and "hot_keys" not in frag and ".hotkey(" not in frag
          and offline.STORE.read_text() == json.dumps(saved))
    check("offline refresh: updates the generated section only",
          "Keybindings v2" in frag and "stale bindings" not in frag and "-- keep me" in frag)
    os.environ["PATH"] = path_save

# ------------------------------------------------------- the chord editor
# Settings -> Keybinds edits chords: click a key, press the new one (the QML),
# which lands as `hdpanel bind-set ID CHORD`; `bind-check` says who holds a
# chord; `capture on|off` parks Hyprland in an almost empty submap meanwhile.
for text, want in [("SUPER SHIFT, K", "SUPER + SHIFT + K"), ("super+alt+j", "SUPER + ALT + J"),
                   ('{"mods": ["ctrl", "super"], "key": "comma"}', "SUPER + CTRL + COMMA"),
                   ("SUPER + code:20", "SUPER + code:20"), ("F9", "F9")]:
    try:
        got = na.canon_chord(text)
    except ValueError as e:
        got = str(e)
    check("chord %r -> %r" % (text, want), got == want, got)
for text in ("K", "SHIFT + K", "SUPER", "SUPER + mouse:272", "SUPER + K'", "Escape"):
    try:
        na.canon_chord(text)
        check("chord %r refused" % text, False)
    except ValueError:
        check("chord %r refused" % text, True)


def bnd(mask, key, desc, submap=""):
    return {"modmask": mask, "key": key, "keycode": 0, "submap": submap, "description": desc,
            "dispatcher": "__lua", "arg": "", "mouse": key.startswith("mouse"), "catch_all": False}


BINDS = [bnd(64, "K", "Keybindings"), bnd(64, "comma", "Dismiss notification"), bnd(64, "", "Switch to workspace 3"),
         bnd(64, "N", "Minimize window"), bnd(65, "N", "Restore last minimized window"),
         bnd(64, "mouse_down", "Next desktop (empty ones too)"),
         bnd(64, "mouse_up", "Previous desktop (empty ones too)"), bnd(72, "LEFT", "Move left"),
         bnd(65, "R", "Cycle workspace layout"), bnd(64, "R", "x", submap="hyprmosaic")]
OURS = [{"mods": "SUPER", "key": "N", "dispatcher": "minimize", "arg": "only", "submap": ""},
        {"mods": "SUPER + SHIFT", "key": "N", "dispatcher": "minimize", "arg": "restore", "submap": ""},
        {"mods": "SUPER", "key": "mouse_down", "dispatcher": "desktop", "submap": ""}]
SUBMAP = ["default"]
CALLS = []


def fake_hyprctl(*a):
    CALLS.append(a)
    if a[:2] == ("binds", "-j"):
        return json.dumps(BINDS)
    if a[:2] == ("hyprmosaic-binds", "-j"):
        return json.dumps(OURS)
    if a == ("submap",):
        return SUBMAP[0] + "\n"
    return ""


def fake_eval(code):
    CALLS.append(("eval", code))
    SUBMAP[0] = "default" if "submap('reset')" in code else (na.CAPTURE_SUBMAP if "hl.dsp.submap(" in code else SUBMAP[0])
    return True


def answer(fn, args):
    import io
    import contextlib
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        fn(args)
    return json.loads(buf.getvalue())


na.hyprctl = fake_hyprctl
na.eval_lua = fake_eval
na.apply_live_many = lambda pairs, store=None: True
c = na.check_chord({}, "settings", "SUPER + K")
check("bind-check: someone else's bind", [o["description"] for o in c["owners"]] == ["Keybindings"], c)
c = na.check_chord({}, "settings", "SUPER + COMMA")
check("bind-check: key names match case-insensitively", len(c["owners"]) == 1, c)
c = na.check_chord({}, "settings", "SUPER + 3")
check("bind-check: Super+3 hits a keyless code:12 workspace bind", len(c["owners"]) == 1, c)
c = na.check_chord({}, "settings", "SUPER + N")
check("bind-check: hyprmosaic's own row (hyprmosaic-binds), named",
      c["owners"] == [{"kind": "hyprmosaic", "id": "minimize", "description": "Minimize window",
                       "chord": "SUPER + N", "row": "Minimize"}], c)
check("bind-check: the row itself is self", na.check_chord({}, "minimize", "SUPER + N")["self"])
check("bind-check: restoring is a separate row", na.check_chord({}, "restore", "SUPER + SHIFT + N")["self"])
rows = na.keybinds({})
check("keybinds: separate minimize and restore chords",
      [r["chord"] for r in rows["minimize"]] == ["SUPER + N"] and [r["chord"] for r in rows["restore"]] == ["SUPER + SHIFT + N"])
check("bind-check: the layout cycle by its description", na.check_chord({}, "settings", "SUPER + SHIFT + R")["owners"][0]["id"] == "layout_cycle")
c = na.check_chord({}, "focus", "SUPER + ALT + ARROWS")
check("bind-check: MODS + ARROWS checks all four arrows", [o["description"] for o in c["owners"]] == ["Move left"], c)
c = na.check_chord({}, "desktop", "SUPER + mouse_down")
check("bind-check: the scroll row's own wheel is self, both directions", c["self"] and not c["owners"], c)
check("bind-check: a submap bind does not count", not na.check_chord({}, "settings", "SUPER + R")["owners"])
check("bind-check: a bad chord answers ok=false", answer(na.cmd_bind_check, ["K"])["ok"] is False)
with tempfile.TemporaryDirectory() as d:
    na.FRAGDIR = pathlib.Path(d)
    na.STATE = pathlib.Path(d)
    na.STORE = pathlib.Path(d) / "panel.json"
    na.CAPTURE_TOKEN = pathlib.Path(d) / "capture.token"
    frag = lambda: (pathlib.Path(d) / na.PANEL_FRAG).read_text()
    CALLS.clear()
    a = answer(na.cmd_bind_set, ["settings", "SUPER SHIFT, S"])
    st = na.load_store()
    check("bind-set CHORD: stored, row on, reloads", st["bindChords"]["settings"] == "SUPER + SHIFT + S"
          and st["binds"]["settings"] is True and ("reload",) in CALLS, st)
    check("bind-set CHORD: 40-panel.lua binds it, action before unbind",
          "hl.bind('SUPER + SHIFT + S', action, { description = 'HyprMosaic settings' })" in frag()
          and frag().index("hl.plugin.hyprmosaic.settings()") < frag().index("hl.unbind('SUPER + SHIFT + S')"))
    a = answer(na.cmd_bind_set, ["settings", "SUPER + K"])
    check("bind-set over a config bind takes it and says so", a["took"] == ["Keybindings"] and "hl.unbind('SUPER + K')" in frag(), a)
    answer(na.cmd_bind_set, ["settings", "off"])
    check("bind-set off keeps the chord", na.load_store()["bindChords"]["settings"] == "SUPER + K" and "description = 'HyprMosaic settings'" not in frag())
    answer(na.cmd_bind_set, ["minimize", "on"])
    a = answer(na.cmd_bind_set, ["settings", "SUPER + N", "--replace"])
    st = na.load_store()
    check("--replace turns hyprmosaic's own owner off", a.get("freed") == ["minimize"] and st["binds"]["minimize"] is False
          and "hl.bind('SUPER + N', action, { description = 'HyprMosaic settings' })" in frag(), a)
    a = answer(na.cmd_bind_set, ["layout_cycle", "SUPER ALT, M"])
    check("bind-set layout_cycle CHORD = the cycle_bind key", na.load_store()["keys"][na.MOSAIC_CYCLE] == "SUPER + ALT + M", a)
    answer(na.cmd_bind_set, ["focus", "super ctrl"])
    check("bind-set focus MODS", na.load_store()["keys"][na.MOSAIC_FOCUS] == "SUPER + CTRL")
    answer(na.cmd_bind_set, ["desktop", "alt super"])
    check("bind-set desktop MODS = the scroll modifiers", na.load_store()["keys"][na.SCROLL_MODS] == "SUPER + ALT")
    answer(na.cmd_bind_set, ["layout_cycle", "none"])
    check("bind-set layout_cycle none", na.load_store()["keys"][na.MOSAIC_CYCLE] == "none")
    for bad in (["desktop", "SHIFT"], ["layout_cycle", "K"], ["hotkeys", "on"]):
        try:
            answer(na.cmd_bind_set, bad)
            check("bind-set %r refused" % (bad,), False)
        except SystemExit:
            check("bind-set %r refused" % (bad,), True)
    CALLS.clear()
    na.cmd_reset(["keybinds"])
    st = na.load_store()
    check("reset keybinds: chords, switches and Mosaic's chords back", "bindChords" not in st and "binds" not in st
          and not any(k in st.get("keys", {}) for k in (na.MOSAIC_CYCLE, na.MOSAIC_FOCUS, na.SCROLL_MODS))
          and na.bind_chords(st) == na.CHORD_DEFAULTS and ("reload",) in CALLS, st)
    popen = []
    real_popen = subprocess.Popen
    subprocess.Popen = lambda *a, **k: popen.append(a[0])
    a = answer(na.cmd_capture, ["on"])
    subprocess.Popen = real_popen
    check("capture on: defines + enters the capture submap, starts its watchdog",
          a["ok"] and SUBMAP[0] == na.CAPTURE_SUBMAP and popen and popen[0][-2] == "watchdog"
          and any(c[0] == "eval" and "non_consuming = true" in c[1] for c in CALLS))
    a = answer(na.cmd_capture, ["off"])
    check("capture off: back to default", a["left"] and SUBMAP[0] == "default")

# Model.js: a Qt key event -> the same chord hdpanel parses (node, if any).
node = shutil.which("node")
if node:
    js = r"""
const fs = require("fs"), vm = require("vm"); const c = {}; vm.createContext(c);
vm.runInContext(fs.readFileSync(process.argv[1], "utf8").replace(".pragma library", ""), c);
const M = 0x10000000, S = 0x02000000, A = 0x08000000;
console.log(JSON.stringify([c.chordFromEvent(M, 0x4b, 45).chord, c.chordFromEvent(M | S, 0x21, 10).chord,
  c.chordFromEvent(M | A, 0x2c, 59).chord, c.chordFromEvent(0, 0x4b, 45).chord, c.chordPretty("SUPER + COMMA"),
  c.heldMods(0, 0x01000022, true)]));
"""
    r = subprocess.run([node, "-e", js, str(ROOT / "ui" / "Model.js")], capture_output=True, text=True)
    try:
        o = json.loads(r.stdout)
    except ValueError:
        o = None
    check("Model.js: key events -> chords hdpanel accepts",
          o == ["SUPER + K", "SUPER + SHIFT + 1", "SUPER + ALT + COMMA", "", "Super + Comma", ["SUPER"]]
          and all(na.canon_chord(x) == x for x in o[:3]), o or r.stderr)

# Every `when` in Schema.js has its case in BOTH rowEnabled copies: a missing
# case falls to `default: return true`, and the row is live when it must be
# dimmed (1.9.70: the two "Custom size" sliders stayed live with a preset
# picked in the standalone app).
import re as _re
def _when_cases(path):
    src = (ROOT / path).read_text()
    body = src[src.index("function rowEnabled"):]
    body = body[:body.index("default: return true")]
    return set(_re.findall(r'case "(\w+)":', body))
_whens = set(_re.findall(r'when: "(\w+)"', (ROOT / "ui" / "Schema.js").read_text()))
for _page in ("ui/HyprMosaicPanel.qml", "ui/settings/SettingsPage.qml"):
    _missing = sorted(_whens - _when_cases(_page))
    check("every Schema.js `when` has a rowEnabled case in " + _page, not _missing, " ".join(_missing))

print("settings_app_test: %s" % ("OK" if not fails else "%d FAILED" % fails))
sys.exit(1 if fails else 0)
