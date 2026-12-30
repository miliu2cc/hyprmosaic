{
  description = "HyprMosaic for Hyprland";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/1e69be93f90631933f1b6cb823bc985c152d2575";

  outputs =
    { self, nixpkgs }:
    let
      systems = [ "x86_64-linux" ];
      forAllSystems = f: nixpkgs.lib.genAttrs systems (system: f nixpkgs.legacyPackages.${system});

      src = builtins.path {
        path = ./.;
        name = "hyprmosaic-source";
        filter =
          path: type:
          let
            name = baseNameOf path;
          in
          !(
            name == ".git"
            || name == ".build"
            || name == "hyprmosaic.so"
            || name == "hyprdrive.so"
            || name == "__pycache__"
            || name == "result"
          );
      };

      packageFor = pkgs: pkgs.callPackage ./nix/package.nix { inherit src; };
    in
    {
      packages = forAllSystems (
        pkgs:
        let
          hyprmosaic = packageFor pkgs;
        in
        {
          inherit hyprmosaic;
          default = hyprmosaic;
        }
      );

      # `nix develop` gives the same build environment as the package:
      # g++/make/pkg-config plus Hyprland headers and the linked libraries.
      devShells = forAllSystems (pkgs: {
        default = packageFor pkgs;
      });

      overlays.default = final: prev: {
        hyprmosaic = final.callPackage ./nix/package.nix { inherit src; };
      };
    };
}
