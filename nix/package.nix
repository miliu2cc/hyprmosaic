{
  lib,
  hyprland,
  hyprlandPlugins,
  python3,
  wayland-scanner,
  glib,
  pixman,
  fontconfig,
  makeWrapper,
  quickshell,
  jq,
  curl,
  util-linux,
  src,
}:
let
  runtimePath = lib.makeBinPath [
    quickshell
    hyprland
    jq
    curl
    glib
    util-linux
  ];
in
hyprlandPlugins.mkHyprlandPlugin (finalAttrs: {
  pluginName = "hyprmosaic";
  version = (builtins.fromJSON (builtins.readFile ../manifest.json)).version;
  inherit src;

  nativeBuildInputs = [
    python3
    wayland-scanner
    makeWrapper
  ];
  buildInputs = [
    glib
    pixman
    fontconfig
  ];
  env = {
    HYPRMOSAIC_PREREQS = "0";
    SCROLLOVERVIEW_BUILD_VERSION = finalAttrs.version;
  };

  # Every translation unit reads Hyprland's internal headers. Precompile the
  # compatibility header once to keep the memory use bounded.
  buildPhase = ''
    runHook preBuild
    jobs=$NIX_BUILD_CORES
    if (( jobs < 1 || jobs > 5 )); then jobs=5; fi
    make -s -f Makefile -f ${./precompile.mk} -j"$jobs" MAKEFLAGS="-j$jobs" \
      hyprmosaic.so .build/hyprmosaic-tray .build/hyprmosaic-ime
    runHook postBuild
  '';

  doCheck = true;
  checkPhase = ''
    runHook preCheck
    # nixpkgs' Hyprland entry point is a wrapper; inspect the real ELF.
    host=${hyprland}/bin/.Hyprland-wrapped
    if [ ! -x "$host" ]; then host=${hyprland}/bin/Hyprland; fi
    bash scripts/symcheck.sh hyprmosaic.so "$host"
    bash scripts/keycheck.sh
    bash scripts/gen_keys_table.sh --check
    python3 tests/schema_keys_test.py
    python3 tests/schema_ranges_test.py
    runHook postCheck
  '';

  installPhase = ''
    runHook preInstall
    libDir="$out/lib/hyprmosaic"
    shareDir="$out/share/hyprmosaic"
    mkdir -p "$libDir" "$out/bin" "$shareDir/fragments" "$shareDir/settings"
    install -m755 hyprmosaic.so .build/hyprmosaic-{tray,ime} ui/bin/{agent-run,hdpanel,hdicons} \
      ui/settings/hyprmosaic-power-watch "$libDir/"
    install -m644 assets/scratchpad-symbolic.svg "$libDir/"
    install -m755 ui/bin/hd-layout-cycle "$out/bin/hyprmosaic-layout-cycle"
    ln -s ../../bin/hyprmosaic-layout-cycle "$libDir/hd-layout-cycle"
    install -m755 ui/settings/hyprmosaic-settings "$out/bin/"
    install -m644 ui/settings/{shell.qml,SettingsPage.qml,Schema.js,Model.js,hyprmosaic-icon.png} "$shareDir/settings/"
    install -Dm644 ui/settings/hyprmosaic-settings.desktop "$out/share/applications/hyprmosaic-settings.desktop"
    install -m644 config/hyprmosaic/*.lua "$shareDir/fragments/"
    install -m644 ${./loader.lua} "$shareDir/loader.lua"
    install -Dm644 -t "$out/share/doc/hyprmosaic" LICENSE LICENSE.BSD NOTICE.md

    substituteInPlace "$shareDir/fragments/00-plugin.lua" \
      --replace-fail '@HYPRMOSAIC_PREFIX@' "$out" \
      --replace-fail 'if so then' 'if so and not (hl.plugin and hl.plugin.hyprmosaic) then'
    substituteInPlace "$out/bin/hyprmosaic-settings" "$shareDir/fragments/36-settings-app.lua" \
      --replace-fail '@HYPRMOSAIC_PREFIX@' "$out"
    substituteInPlace "$shareDir/loader.lua" \
      --replace-fail '@HYPRMOSAIC_FRAGMENTS@' "$shareDir/fragments" \
      --replace-fail '@HYPRMOSAIC_PANEL@' "$libDir/hdpanel"
    substituteInPlace "$out/share/applications/hyprmosaic-settings.desktop" \
      --replace-fail 'Exec=hyprmosaic-settings' "Exec=$out/bin/hyprmosaic-settings"

    patchShebangs "$libDir" "$out/bin"
    wrapProgram "$libDir/hdpanel" --set-default HYPRMOSAIC_LAYOUT_CYCLE hyprmosaic-layout-cycle --prefix PATH : "${runtimePath}"
    wrapProgram "$out/bin/hyprmosaic-settings" --set HYPRMOSAIC_MANAGED 1 --prefix PATH : "${runtimePath}"
    for cmd in "$out/bin/hyprmosaic-layout-cycle" "$libDir/hyprmosaic-power-watch"; do
      wrapProgram "$cmd" --prefix PATH : "${runtimePath}"
    done
    runHook postInstall
  '';

  passthru = {
    hyprlandPlugin = "${finalAttrs.finalPackage}/lib/hyprmosaic/hyprmosaic.so";
    hyprlandLoader = "${finalAttrs.finalPackage}/share/hyprmosaic/loader.lua";
  };

  meta = {
    description = "Adaptive Mosaic layout, spatial overview and dock for Hyprland, modified from Hyprdrive by dragosol";
    license = lib.licenses.gpl3Only;
    platforms = lib.platforms.linux;
  };
})
