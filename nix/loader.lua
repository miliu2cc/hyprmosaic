-- HyprMosaic fragments for Nix.
--
-- Base fragments (00-plugin.lua and the rest) are read-only in the Nix store.
-- The settings app and the layout cycle write user-owned fragments
-- (35-gestures.lua, 40-panel.lua, 45-workspace-layouts.lua) into
-- ~/.config/hypr/hyprmosaic.  Merge both directories by filename; a same-named
-- file in the user directory wins.  Each file runs under pcall, so one bad
-- fragment does not stop the others.

if not (hl.plugin and hl.plugin.hyprmosaic) then return end

local base = "@HYPRMOSAIC_FRAGMENTS@"
local user = (os.getenv("XDG_CONFIG_HOME") or ((os.getenv("HOME") or "") .. "/.config"))
    .. "/hypr/hyprmosaic"

local function list(dir)
  local names = {}
  local handle = io.popen(
    "find '" .. dir:gsub("'", "'\\''") .. "' -maxdepth 1 -type f -name '*.lua' -printf '%f\\n' 2>/dev/null"
  )
  if not handle then
    return names
  end
  for name in handle:lines() do
    names[#names + 1] = name
  end
  handle:close()
  return names
end

local function exists(path)
  local f = io.open(path, "r")
  if f then
    f:close()
    return true
  end
  return false
end

-- Rebuild an older, generated panel fragment from its saved settings once.
-- The panel keeps the raw snippet, explicit off switches and custom chords.
local panel = io.open(user .. "/40-panel.lua", "r")
if panel then
  local header, marker = panel:read("*l", "*l")
  panel:close()
  local state = os.getenv("XDG_STATE_HOME") or ((os.getenv("HOME") or "") .. "/.local/state")
  if header == "-- hyprmosaic fragment 40-panel -- written by the HyprMosaic settings (hdpanel)."
    and marker == "-- MACHINE-OWNED above the raw-snippet marker."
    and exists(state .. "/hyprmosaic/panel.json") then
    os.execute("@HYPRMOSAIC_PANEL@ refresh --offline")
  end
end

local names, seen = {}, {}
for _, dir in ipairs({ base, user }) do
  for _, name in ipairs(list(dir)) do
    if not seen[name] then
      seen[name] = true
      names[#names + 1] = name
    end
  end
end
table.sort(names)

local failed = {}
for _, name in ipairs(names) do
  local path = user .. "/" .. name
  if not exists(path) then
    path = base .. "/" .. name
  end
  local ok, err = pcall(dofile, path)
  if not ok then
    failed[#failed + 1] = name .. ": " .. tostring(err)
  end
end

if #failed > 0 then
  error(
    "hyprmosaic: " .. #failed .. " fragment(s) in " .. base .. " and " .. user
      .. " failed (the others loaded):\n  " .. table.concat(failed, "\n  "),
    0
  )
end
