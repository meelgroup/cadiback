{
  description = "BackBone Extractor for CaDiCal";
  inputs = {
    nixpkgs.url = "github:nixos/nixpkgs/nixpkgs-unstable";
    meel-cadical = {
      url = "github:meelgroup/cadical/master";
      inputs.nixpkgs.follows = "nixpkgs";
    };
  };
  outputs =
    {
      self,
      nixpkgs,
      meel-cadical,
    }:
    let
      inherit (nixpkgs) lib;
      systems = lib.intersectLists lib.systems.flakeExposed lib.platforms.linux;
      forAllSystems = lib.genAttrs systems;
      nixpkgsFor = forAllSystems (system: nixpkgs.legacyPackages.${system});
      fs = lib.fileset;

      cadiback-package =
        {
          stdenv,
          cmake,
          git,
          meel-cadical,
        }:
        stdenv.mkDerivation {
          name = "meel-cadiback";
          src = fs.toSource {
            root = ./.;
            fileset = fs.unions [
              ./CMakeLists.txt
              ./cmake
              ./config.hpp.in
              ./test
              ./include
              ./cadiback.cpp
              ./main.cpp
              ./VERSION
            ];
          };

          nativeBuildInputs = [ cmake git ];
          buildInputs = [ meel-cadical ];

          cmakeFlags = [
            "-Dcadical_DIR=${meel-cadical}"
          ];
        };

    in
    {
      packages = forAllSystems (
        system:
        let
          meel-cadiback = nixpkgsFor.${system}.callPackage cadiback-package {
            meel-cadical = meel-cadical.packages.${system}.meel-cadical;
          };
        in
        {
          inherit meel-cadiback;
          default = meel-cadiback;
        }
      );
    };
}
