-- hyprmosaic fragment 20-layout -- geometry of the overview itself.
--
-- MACHINE-OWNED above the raw-snippet marker; USER-OWNED below it. Everything
-- above BEGIN is rewritten wholesale when this fragment is regenerated;
-- everything between BEGIN and END is carried across verbatim.

if hyprmosaic_loaded and hyprmosaic_loaded() then
    hl.config({
        plugin = {
            hyprmosaic = {
                scale         = 0.82,
                layout        = "horizontal",
                workspace_gap = 40,
            },
        },
    })
end
