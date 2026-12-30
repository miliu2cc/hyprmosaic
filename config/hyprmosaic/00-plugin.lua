-- hyprmosaic fragment 00-plugin -- load the plugin, and the guards every later
-- fragment uses: hyprmosaic_loaded().
--
-- MACHINE-OWNED above the raw-snippet marker; USER-OWNED below it. Everything
-- above BEGIN is rewritten wholesale when this fragment is regenerated;
-- everything between BEGIN and END is carried across verbatim. Put hand edits
-- THERE, not here.

local function file_exists(path)
    local f = io.open(path, "r")
    if f then
        f:close()
        return true
    end
    return false
end

local home = os.getenv("HOME") or ""

-- WHICH .so, first hit wins:
--   1. $HYPRMOSAIC_SO                         a dev build, a test
--   2. <PREFIX>/lib/hyprmosaic/hyprmosaic.so   where `make install PREFIX=...` put it
--                                            (substituted at install time)
--   3. ~/.local/lib/hyprmosaic/hyprmosaic.so   the default PREFIX, and every install
--                                            made before PREFIX was honoured here
--   4. /var/cache/hyprpm/$USER/HyprMosaic/hyprmosaic.so   a hyprpm install. hyprpm
--      loads it itself on `hyprpm reload`; loading it here as well only makes the
--      overview's binds below exist on the first parse. hyprpm skips a plugin
--      that is already loaded, so the two do not double-load.
local prefix = [==[@HYPRMOSAIC_PREFIX@]==]
local candidates = {}
local so = os.getenv("HYPRMOSAIC_SO")
if so and so ~= "" then
    candidates[#candidates + 1] = so
end
if prefix ~= "" and not prefix:find("^@") then
    candidates[#candidates + 1] = prefix .. "/lib/hyprmosaic/hyprmosaic.so"
end
candidates[#candidates + 1] = home .. "/.local/lib/hyprmosaic/hyprmosaic.so"
candidates[#candidates + 1] = "/var/cache/hyprpm/" .. (os.getenv("USER") or "") .. "/HyprMosaic/hyprmosaic.so"

so = nil
for _, path in pairs(candidates) do
    if file_exists(path) then
        so = path
        break
    end
end

-- hl.plugin.load is PARSE-TIME only: this line is what makes the plugin survive
-- a reboot, and it is a no-op on `hyprctl reload`. Manual equivalent:
--   hyprctl plugin load ~/.local/lib/hyprmosaic/hyprmosaic.so
if so then
    hl.plugin.load(so)
end

-- hl.config runs at parse time and the plugin:hyprmosaic:* keys do not exist
-- until the .so has registered them, so an unguarded config block throws
-- "unknown config key" for every property on boot and on reload.
-- pairs() not ipairs(): a keybinding scanner may read this file with a stub
-- `hl` whose __index always returns a value, and ipairs never terminates on
-- that table. Super+K (the keybindings menu) hung in this loop.
function hyprmosaic_loaded()
    local ok, plugins = pcall(function()
        return hl.get_loaded_plugins()
    end)
    if not ok or type(plugins) ~= "table" then
        return false
    end
    for _, v in pairs(plugins) do
        if (type(v) == "table" and v.name or v) == "hyprmosaic" then
            return true
        end
    end
    return false
end
