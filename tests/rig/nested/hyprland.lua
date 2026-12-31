-- nested.sh selects the build. Its config keys exist on the post-load reload.
local so = assert(os.getenv("HYPRMOSAIC_SO"), "start with nested.sh")
hl.plugin.load(so)
for _, plugin in ipairs(hl.get_loaded_plugins()) do
    if plugin.name == "hyprmosaic" then
        hl.config({
            general = { layout = "mosaic" },
            plugin = { hyprmosaic = { dock = {
                enabled = true,
                hide_mode = "auto",
                -- Distinct orange so minimized windows' dots and preview
                -- borders are easy to spot in the nested test.
                minimized_color = "rgba(ff9500ff)",
            } } },
        })
    end
end
-- Alt+N minimizes the active window and Alt+Shift+N restores the last
-- minimized one: keyboard test keys in the nested compositor while its window
-- has focus, without taking the host's Super shortcuts.
hl.bind("ALT + N", hl.plugin.hyprmosaic.minimize("only"), { description = "Minimize window (nested test)" })
hl.bind("ALT + SHIFT + N", hl.plugin.hyprmosaic.minimize("restore"), { description = "Restore last minimized window (nested test)" })
hl.monitor({ output = "", mode = "1280x800@60", position = "0x0", scale = 1 })
-- Launch directly so a plugin crash ends the test instead of restarting it.
hl.config({ misc = { disable_watchdog_warning = true }, debug = { disable_logs = false, enable_stdout_logs = true } })
-- Vista/Aero-style glass (user, 2026-09-29): soft blur, a touch of brightness
-- and vibrancy, LIVE (new_optimizations off). hyprmosaic follows these.
hl.config({ decoration = { blur = { enabled = true, size = 6, passes = 3, noise = 0.02, contrast = 1.0, brightness = 1.15, vibrancy = 0.25, vibrancy_darkness = 0.0, new_optimizations = false, xray = false, popups = true } } })
