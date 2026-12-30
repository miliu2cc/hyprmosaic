-- hyprmosaic fragment 25-rules -- window rules the house presentation needs.
--
-- MACHINE-OWNED above the raw-snippet marker; USER-OWNED below it. Everything
-- above BEGIN is rewritten wholesale when this fragment is regenerated;
-- everything between BEGIN and END is carried across verbatim.
--
-- Float and centre Sushi and Folio previews without repacking the Mosaic
-- layout. Hyprland's own window rules control their opacity and blur.
hl.window_rule({
    match = { class = [[^(org\.gnome\.NautilusPreviewer|folio-preview)$]] },
    float = true,
    center = true,
    tag = "+hyprmosaic-float",
})
-- Keep previews out of the dock and on the same desktop as a fullscreen app.
hl.window_rule({
    match = { class = [[^(org\.gnome\.NautilusPreviewer|folio-preview)$]] },
    tag = "+hyprmosaic-nodock",
})
hl.window_rule({
    match = { class = [[^(org\.gnome\.NautilusPreviewer|folio-preview)$]] },
    tag = "+hyprmosaic-over-fullscreen",
})
