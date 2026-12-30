# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The engine as it is built on this system: the game, the tool beside it, the
# eleven fonts cmake/OaTextFonts.cmake copies next to them, and a desktop entry.
#
# This is the flake's "default" output. It builds the tree it is in, rather
# than a release fetched from elsewhere, which is the one thing about it a
# packaging of the project would do differently.
#
{ pkgs, src, version }:
let
  # AccessKit 0.23.2. The release holds every library the engine's release
  # builds link. aarch64-linux is not among them: the release has no aarch64
  # static library, and this flake does not run cargo against the pinned
  # source (aarch64-unknown-linux-gnu). That output leaves the bridge out.
  accesskit = pkgs.stdenvNoCC.mkDerivation {
    pname = "accesskit-c";
    version = "0.23.2";

    src = pkgs.fetchurl {
      url = "https://github.com/AccessKit/accesskit-c/releases/download/0.23.2/accesskit-c-0.23.2.zip";
      hash = "sha256-x/qE+PNPypCfZiN1c3pU+YsXz56uUf/9lKs9n2YuNoE=";
    };

    nativeBuildInputs = [ pkgs.unzip ];
    sourceRoot = "accesskit-c-0.23.2";
    dontConfigure = true;
    dontBuild = true;
    dontStrip = true;
    dontFixup = true;

    installPhase = ''
      runHook preInstall
      mkdir -p $out
      cp -a . $out/
      runHook postInstall
    '';
  };

  # Barlow and Barlow Condensed 1.422, the modern look's interface faces: the
  # static faces as the project's release tag holds them, each pinned by the
  # SHA-256 tools/bootstrap_text_fonts.py pins it by.
  barlowRelease = "https://github.com/jpt/barlow/raw/1.422/fonts/ttf";
  barlowFaces = [
    { name = "Barlow-Regular.ttf"; sha256 = "a72240db047b468c957834cdbd607f013da32edee62d096f5fe0a4c2dc8433ce"; }
    { name = "Barlow-Medium.ttf"; sha256 = "5a26763b11d11a437ab9f1c46281d3615ab1f6b93c90b8fa181e03978971b9e9"; }
    { name = "Barlow-SemiBold.ttf"; sha256 = "cafab6a24fc131fd2dbbe56b9cf8daa616db3d5929fa89c35acba690e620585e"; }
    { name = "Barlow-Bold.ttf"; sha256 = "b5af7fa4dd961a259b075cd23094cd4e961afb6a0b5ac5cf0e3395fc54b7a4b5"; }
    { name = "BarlowCondensed-SemiBold.ttf"; sha256 = "0dae49e31a5dd598184b8ed18ed877f9280e07c4cc3fa7c2cad25a5e7d8a3ad4"; }
    { name = "BarlowCondensed-Bold.ttf"; sha256 = "e4fd0ebbc8b4346229f5c409f34e052b5e0d7fbcb7a7c4c30f7c5d334b4953b2"; }
  ];
  barlowFiles = map (face: {
    inherit (face) name;
    file = pkgs.fetchurl {
      url = "${barlowRelease}/${face.name}";
      inherit (face) sha256;
    };
  }) barlowFaces;

  # Noto Sans Bengali 3.011, from the project's release, pinned by the
  # SHA-256 tools/bootstrap_text_fonts.py pins it by. Its Bold face is cut
  # below to Bengali's own name and the language notice.
  bengaliRelease = pkgs.fetchurl {
    url = "https://github.com/notofonts/bengali/releases/download/NotoSansBengali-v3.011/NotoSansBengali-v3.011.zip";
    sha256 = "2aca24bf71665e66c32e14862ee58857dd8b8b07b6321ec7c96f3121ad6683b1";
  };

  # The eleven fonts. Nine come from projects that publish them.
  # NotoSansCJKsc-Bold-Endonyms.otf is the Simplified Chinese face of Noto
  # Sans CJK's Bold collection, cut to the languages' own names and the
  # language notice (tools/text-fonts/endonyms.txt). The full face travels
  # with the Simplified Chinese language pack, not with the game.
  # NotoSansBengali-Bold-Endonyms.ttf is Noto Sans Bengali Bold cut to
  # Bengali's own name and its notice (tools/text-fonts/endonyms-bengali.txt),
  # with its shaping tables kept. Nix's fontTools need not match the pinned
  # one, so these cuts' bytes may differ from the pins, which this build does
  # not check.
  textFonts = pkgs.stdenvNoCC.mkDerivation {
    pname = "open-annihilation-text-fonts";
    version = "2.004";

    nativeBuildInputs = [
      (pkgs.python3.withPackages (ps: [ ps.fonttools ]))
      pkgs.unzip
    ];

    dontUnpack = true;
    dontConfigure = true;
    dontBuild = true;

    installPhase = ''
      runHook preInstall

      mkdir -p $out
      install -m644 ${pkgs.dejavu_fonts}/share/fonts/truetype/DejaVuSans.ttf $out/
      install -m644 ${pkgs.dejavu_fonts}/share/fonts/truetype/DejaVuSans-Bold.ttf $out/
      install -m644 ${pkgs.noto-fonts-monochrome-emoji}/share/fonts/noto/NotoEmoji.ttf $out/
      python3 ${src}/tools/bootstrap_text_fonts.py --cut-endonym-face \
        ${pkgs.noto-fonts-cjk-sans-static}/share/fonts/opentype/noto-cjk/NotoSansCJK-Bold.ttc \
        ${pkgs.dejavu_fonts}/share/fonts/truetype/DejaVuSans-Bold.ttf \
        ${pkgs.dejavu_fonts}/share/fonts/truetype/DejaVuSans.ttf \
        $out/NotoSansCJKsc-Bold-Endonyms.otf
      unzip -p ${bengaliRelease} NotoSansBengali/hinted/ttf/NotoSansBengali-Bold.ttf \
        > NotoSansBengali-Bold.ttf
      python3 ${src}/tools/bootstrap_text_fonts.py --cut-bengali-endonym-face \
        NotoSansBengali-Bold.ttf \
        ${pkgs.dejavu_fonts}/share/fonts/truetype/DejaVuSans-Bold.ttf \
        ${pkgs.dejavu_fonts}/share/fonts/truetype/DejaVuSans.ttf \
        $out/NotoSansBengali-Bold-Endonyms.ttf
      ${pkgs.lib.concatMapStrings (face: ''
        install -m644 ${face.file} $out/${face.name}
      '') barlowFiles}
      runHook postInstall
    '';
  };

  # The page fonts the Boneyards module copies beside the game, laid out as
  # tools/boneyards/bootstrap_fonts.py lays out <deps>/fonts and pinned by the
  # SHA-256 it pins them by: Liberation 2.1.5's eight faces and licence, and
  # Saira ExtraCondensed ExtraBold with its licence. The atlas tool's sources
  # (<deps>/font-sources) are left out: the committed atlas needs no redraw.
  liberationArchive = pkgs.fetchurl {
    url = "https://github.com/liberationfonts/liberation-fonts/files/7261482/liberation-fonts-ttf-2.1.5.tar.gz";
    sha256 = "7191c669bf38899f73a2094ed00f7b800553364f90e2637010a69c0e268f25d0";
  };
  liberationMembers = [
    "LiberationSans-Regular.ttf"
    "LiberationSans-Bold.ttf"
    "LiberationSans-Italic.ttf"
    "LiberationSans-BoldItalic.ttf"
    "LiberationSerif-Regular.ttf"
    "LiberationSerif-Bold.ttf"
    "LiberationSerif-Italic.ttf"
    "LiberationSerif-BoldItalic.ttf"
    "LICENSE"
  ];
  sairaRelease = "https://raw.githubusercontent.com/google/fonts/679bd07fa26e1d0a05dc8d3fb45234564841ca7a/ofl/sairaextracondensed";
  sairaFiles = map (file: {
    inherit (file) name;
    file = pkgs.fetchurl {
      url = "${sairaRelease}/${file.name}";
      inherit (file) sha256;
    };
  }) [
    { name = "SairaExtraCondensed-ExtraBold.ttf"; sha256 = "0e282d00d8036c8a09576e3485b854dfad0fa8b1019dff41712df37cfe102594"; }
    { name = "OFL.txt"; sha256 = "0e2ccc5da1dd979f08ba82bca2fb61592506a1e58d3cbfc26d904f0db71bd812"; }
  ];
  pageFonts = pkgs.stdenvNoCC.mkDerivation {
    pname = "open-annihilation-page-fonts";
    version = "2.1.5";

    dontUnpack = true;
    dontConfigure = true;
    dontBuild = true;

    installPhase = ''
      runHook preInstall

      mkdir -p $out/fonts/liberation $out/fonts/saira-extracondensed
      tar -xzf ${liberationArchive} -C "$TMPDIR"
      ${pkgs.lib.concatMapStrings (name: ''
        install -m644 "$TMPDIR/liberation-fonts-ttf-2.1.5/${name}" $out/fonts/liberation/${name}
      '') liberationMembers}
      ${pkgs.lib.concatMapStrings (file: ''
        install -m644 ${file.file} $out/fonts/saira-extracondensed/${file.name}
      '') sairaFiles}
      runHook postInstall
    '';
  };
in
{
  inherit textFonts pageFonts accesskit;

  game = pkgs.stdenv.mkDerivation {
    pname = "open-annihilation";
    inherit version src;

    # Python builds coreprime.ccx (tools/boneyards/build_coreprime_ccx.py,
    # the standard library only).
    nativeBuildInputs = [
      pkgs.cmake
      pkgs.copyDesktopItems
      pkgs.python3
    ];

    buildInputs = [
      pkgs.zlib
      pkgs.sdl3
      pkgs.ffmpeg-headless
      pkgs.freetype
      pkgs.harfbuzz
    ];

    # The fonts cmake/OaTextFonts.cmake and cmake/OaBoneyards.cmake copy
    # beside the game. x86_64 links the release's static library. aarch64-linux
    # leaves the bridge out: the release has no aarch64 library, and this
    # flake does not build one.
    cmakeFlags = [
      "-DOA_TEXT_FONTS_DIR=${textFonts}"
      "-DOA_FONTS_DIR=${pageFonts}/fonts"
      "-DOA_SELF_UPDATE=OFF"
      "-DOA_PACKAGER_NAME=Nix"
    ] ++ pkgs.lib.optionals pkgs.stdenv.hostPlatform.isx86_64 [
      "-DOA_ACCESSKIT_DIR=${accesskit}"
    ] ++ pkgs.lib.optionals (!pkgs.stdenv.hostPlatform.isx86_64) [
      # The pinned screen-reader library is built for x86_64. 64-bit ARM,
      # including a 64-bit Raspberry Pi, and 32-bit ARM (linux-armhf, the
      # 32-bit Raspberry Pi) leave it out.
      "-DOA_SCREEN_READER=OFF"
    ];

    buildFlags = [
      "oa-game"
      "oa-tool"
    ];

    # There is no CMake install configured.
    installPhase = ''
      runHook preInstall

      install -Dm755 oa-tool $out/bin/oa-tool
      install -Dm755 open-annihilation $out/bin/open-annihilation
      install -Dm644 ${src}/branding/open-annihilation-256.png \
        $out/share/icons/hicolor/256x256/apps/open-annihilation.png
      # bundled_font_directory() reads the fonts from the executable's folder
      # (src/platform/text-font/src/font_directory.cpp). The build staged the
      # text faces, the page fonts and the Boneyards' atlas there.
      mkdir -p $out/bin/fonts
      cp -r fonts/. $out/bin/fonts/
      # The registries the game ships with, read from the executable's folder.
      install -Dm644 -t $out/bin/registries ${src}/registries/*.yaml
      # The rest of the game files the build staged beside the executable:
      # the interface words, the Boneyards' archive and its Help pages.
      mkdir -p $out/bin/languages
      cp -r languages/. $out/bin/languages/
      install -Dm644 coreprime.ccx $out/bin/coreprime.ccx
      mkdir -p $out/bin/boneyards && cp -r boneyards/. $out/bin/boneyards/
      # The notices the build copied beside the executable: the licence, the
      # attributions and licenses/, which holds the JPEG reader's terms
      # among the other libraries' texts.
      install -Dm644 -t $out/bin LICENSE ATTRIBUTIONS.md
      mkdir -p $out/bin/licenses && cp -r licenses/. $out/bin/licenses/

      runHook postInstall
    '';

    desktopItems = [
      (pkgs.makeDesktopItem {
        name = "open-annihilation";
        exec = "open-annihilation";
        icon = "open-annihilation";
        desktopName = "Open Annihilation";
        categories = [ "Game" "StrategyGame" ];
        comment = "Plays Total Annihilation and Total Annihilation: Kingdoms. Start one with --game totala or --game kingdoms.";
      })
    ];

    meta = with pkgs.lib; {
      description = "Open Source port of the Total Annihilation & TA: Kingdoms engines";
      homepage = "https://coreprime.net/";
      platforms = platforms.linux;
      license = licenses.gpl3Plus;
      mainProgram = "open-annihilation";
    };
  };
}
