-- nested.sh selects the build. Its config keys exist on the post-load reload.
local so = assert(os.getenv("HYPRMOSAIC_SO"), "start with nested.sh")
hl.plugin.load(so)
for _, plugin in ipairs(hl.get_loaded_plugins()) do
    if plugin.name == "hyprmosaic" then
        hl.config({
            general = { layout = "mosaic" },
            plugin = { hyprmosaic = { dock = { enabled = true, hide_mode = "auto" } } },
        })
    end
end
hl.monitor({ output = "", mode = "1280x800@60", position = "0x0", scale = 1 })
-- Launch directly so a plugin crash ends the test instead of restarting it.
hl.config({ misc = { disable_watchdog_warning = true }, debug = { disable_logs = false, enable_stdout_logs = true } })
-- Vista/Aero-style glass (user, 2026-09-29): soft blur, a touch of brightness
-- and vibrancy, LIVE (new_optimizations off). hyprmosaic follows these.
hl.config({ decoration = { blur = { enabled = true, size = 6, passes = 3, noise = 0.02, contrast = 1.0, brightness = 1.15, vibrancy = 0.25, vibrancy_darkness = 0.0, new_optimizations = false, xray = false, popups = true } } })
