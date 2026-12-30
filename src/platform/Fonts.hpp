#pragma once

// Fontconfig resolves the user's monospace family with the same pattern
// substitutions Pango uses.
//
// Icon candidates must cover the folder glyph (U+F07C) and at least
// MIN_COVERAGE of Glyphs::named(). Prefer JetBrainsMono Nerd Font when it
// qualifies. Missing glyphs fall back to the built-in SVGs.
//
// fontconfig only -- no Hyprland, pango or cairo -- so tests/unit/fonts_test.cpp
// runs it on the host against a FONTCONFIG_FILE it writes. Everything here is
// called from the render thread (OverviewRender, Config.cpp), and caches: a
// detection walks every installed font's charset (a few ms on a desktop with
// ~1000 faces), so it runs once per setting, at first use, not per frame.

#include <string>
#include <string_view>

namespace Hyprdrive::Fonts {
    // The family fontconfig resolves `pattern` ("monospace", "sans-serif",
    // "Iosevka") to. Empty if fontconfig cannot initialise or matches nothing.
    std::string matchFamily(const std::string& pattern);

    // True when a face whose family (any of its names) is exactly `family` is
    // installed -- not merely substitutable, which FcFontMatch always is.
    bool installed(const std::string& family);

    // The family the plugin's own Font Awesome glyphs are drawn in.
    //   setting "auto" (or empty)  detect, as above
    //   setting "builtin"          no font: every glyph is Glyphs' SVG
    //   anything else              that family, if installed; else detect
    // Empty = no usable icon font. Cached per setting.
    const std::string& iconFamily(std::string_view setting);

    // Does the font iconFamily(setting) chose have a glyph for `cp`? False when
    // there is no icon font. A codepoint outside Glyphs::named() (an Omarchy
    // menu icon, say) is answered from that font's charset all the same.
    bool iconCovers(std::string_view setting, char32_t cp);

    // Does the font a CALLER named (an Omarchy menu entry's "JetBrainsMono Nerd
    // Font", say) have a glyph for `cp` in every one of its faces? False when no
    // face of exactly that family is installed. Independent of the icon-font
    // choice above: a menu's own font may cover icons the chosen one lacks, and
    // the other way round. Cached per family.
    bool familyCovers(const std::string& family, char32_t cp);

    // How many of Glyphs::named() the chosen font covers (diagnostics: the
    // `debug glyphs` line and the host test).
    size_t iconCoverage(std::string_view setting);

    // Accept a candidate covering at least this share of Glyphs::named().
    inline constexpr double MIN_COVERAGE = 0.8;

    // Forget everything (tests; a font installed mid-session needs Hyprland's
    // own pango to see it too, which this cannot arrange).
    void reset();
}
