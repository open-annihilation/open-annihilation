# Releasing for macOS

`tools/release_macos.sh` builds the macOS release of Open Annihilation,
packages it and checks the packages. The maintainer runs it on the Mac that
holds the project's signing keys. Continuous integration builds and tests
the game unsigned and never signs or notarizes anything, and no key,
password or signing identity is kept in the repository or on GitHub. The
commands in [Developer builds](#developer-builds) build and start the game
for a developer. They are not the release packages, and they do not sign,
notarize or publish. The release packages for Windows, Linux and the Steam
Deck are made by the regression suite's native packaging script, which adds
`fonts/`, `registries/`, Classic's packed brain, `coreprime.ccx`,
`languages/boneyards.tdf` and the page fonts. Windows 95 is
`nix build .#win95`. The Steam Deck release is that suite's Linux x86_64
package with the Deck's own files added
([The Steam Deck package](#the-steam-deck-package)). The Windows installers
are built from the suite's packages with
[packaging/windows/open-annihilation.nsi](../../packaging/windows/open-annihilation.nsi)
([The Windows installers](#the-windows-installers)).

## What it makes

The script writes two files and a folder in the folder `--out` names (by default
`build-release-macos/package`), for the version `v` followed by the
`VERSION` of the project in `CMakeLists.txt` (or the one `--version` gives,
with or without the `v`), which the application's `Info.plist` must carry:

| File | What it holds |
|---|---|
| `open-annihilation-vX.Y.Z-macos-universal.zip` | the folder `open-annihilation-vX.Y.Z-macos-universal`, holding `Open Annihilation.app`, `LICENSE`, `ATTRIBUTIONS.md` and `licenses/`, as in every earlier macOS release |
| `open-annihilation-vX.Y.Z-macos-universal.pkg` | an installer package that puts `Open Annihilation.app` in `/Applications` on the startup disk; Installer asks for an administrator's password |
| `open-annihilation-vX.Y.Z-macos-universal-symbols/open-annihilation` | the game's executable as the build made it, with the symbols the packaged one is stripped of; it is not shipped, and it is kept for reading the addresses of a player's crash report (its UUID is the packaged executable's) |

Both run on Apple silicon and Intel Macs (arm64 and x86_64) with macOS 11.0
or later. A build whose commit is not tagged with that version inserts the
commit's twelve-character name after the version
(`open-annihilation-vX.Y.Z-<commit>-macos-universal`), and `-dirty` when the
tree has uncommitted changes, so a download cache cannot serve an earlier
build of the same version. A tagged commit with a clean tree keeps the
names in the table. A tagged commit with uncommitted changes still inserts
the commit and `-dirty`, so that build never takes the release's file name.
The folder `work` beside them keeps what the script staged, expanded and
checked, and the notary service's logs.

## What it does

1. **Builds the game.** The tree must have no uncommitted changes;
   `--allow-local-changes` builds one anyway, for a test and never for a
   release. The script says whether `HEAD` carries the version's tag.
   `tools/bootstrap_macos_deps.py` builds pinned releases of zlib, SDL3,
   FreeType, HarfBuzz, glslang and SPIRV-Cross as static libraries for
   both architectures and macOS 11.0 under `local/deps/macos-11.0`. On the
   first run it downloads the archives and checks each against its SHA-256.
   Each library's folder records in
   `build-settings.json` the version, archive checksum, deployment target,
   architectures and options it was built with, and SDL's also the patches
   of `tools/sdl-patches` it was built with, each by its SHA-256. A library
   is built again whenever these differ from the pins, patches and options
   of the tools, so the notices never name a version the application does
   not hold, and an SDL built before a patch was added or changed is never
   linked.

   `tools/bootstrap_shader_compiler.py` pins the sources and build options
   for the two C interfaces Full 3D uses to compile graphics packs' shaders.
   glslang compiles GLSL to SPIR-V without the optional optimiser.
   SPIRV-Cross writes Metal shading language using its core, GLSL and Metal
   libraries. Neither project builds its command-line tools. The release
   sets `OA_SHADER_COMPILER=ON`, so configuration stops if either interface
   is missing. Look for `Graphics packs' shaders: compiled with glslang and SPIRV-Cross`
   in the configuration log.

   `tools/bootstrap_text_fonts.py --fonts-only` puts the text fonts in
   `local/deps/text-fonts`, and the build copies them into the bundle's
   `Contents/Resources/fonts`. The
   `oa-game` target is then built in `build-release-macos`, its CMake cache
   cleared first and its bundle made afresh: a Release build without
   tests or the game's self-checks (`OA_SELF_CHECKS=OFF`), for both
   architectures, linking those libraries and no others (never Homebrew's).
2. **Checks the build:** both architectures, macOS 11.0 as the oldest
   release in each and in `Info.plist`, only the system's libraries linked,
   the source's notices in `Contents/Resources`, the text fonts in its
   `fonts` folder, each the bootstrap's byte for byte, the built-in
   registries in `registries/` (Core Prime's descriptor the same bytes as
   the source). When that build's cache has the module on, the same check
   also accepts `coreprime.ccx`, the module's language file and the page
   fonts, and with the module off it accepts the same files as before.
   `Contents/MacOS` holds the executable and `oa-update`, and
   nothing else. The notices are `LICENSE`, `ATTRIBUTIONS.md` and the files of
   `licenses/` that Git tracks; a file Git does not track there, a
   `.DS_Store` for one, stops the script, since the build would put it in
   the application.
3. **Stages the application** as `Open Annihilation.app`, the name its
   `Info.plist` gives (`CFBundleName`), with the notices Git tracks beside
   it. The build tree, `run.sh` and the tests keep the target's names,
   `open-annihilation.app` and the executable `open-annihilation`. The
   staged executable and `oa-update` are stripped of their symbols (`strip`),
   and the build's own copies are kept in the `-symbols` folder.
4. **Signs it inside-out:** any code inside the bundle besides its
   executable first, deepest first, including `oa-update` in
   `Contents/MacOS`, then the application, each with the hardened runtime
   and a secure timestamp (`codesign --options runtime --timestamp`), never
   with `--deep`. The helper is signed with the same identity as the app.
5. **Notarizes and staples it:** `ditto` zips the application,
   `xcrun notarytool submit --wait` sends it to Apple's notary service and
   waits for the verdict, the service's log is kept, and
   `xcrun stapler staple` attaches the ticket to the application.
6. **Writes the zip** from the staged folder, after stapling.
7. **Builds the installer package:** `pkgbuild` makes a component that
   installs the application in `/Applications` and is not relocatable, so
   Installer writes there even when another copy of the application, a
   build tree's for instance, is elsewhere on the disk. `pkgbuild` stores
   each file's extended attributes as an AppleDouble (`._`) entry, and a
   file written in some sessions, a terminal inside another application
   for one, carries a `com.apple.provenance` attribute that cannot be
   removed; the script rewrites the component without those entries, in its
   bill of materials and its payload, so Installer sets no attribute on the
   files it writes, as with the zip. `productbuild` wraps the component in a
   distribution titled Open Annihilation that requires the application's
   `LSMinimumSystemVersion` (macOS 11.0), runs natively on the
   architectures of its executable (both) and installs only on the startup
   disk, and `productsign --timestamp` signs it. The package is then
   notarized and stapled like the application.
8. **Checks both packages** as players receive them: the zip holds one
   folder and nothing else, the source's notices, and the staged
   application unchanged whether `ditto` or `unzip` extracts it; the
   installer package holds that application alone, installing in
   `/Applications`. Each copy of the application, and the installer
   package, must pass the checks listed under
   [Checking packages by hand](#checking-packages-by-hand).
9. **Starts the game** from the zip, with `--game-dir`, headless from both
   the `ditto` and the `unzip` copy under each architecture this Mac runs
   (x86_64 through Rosetta on Apple silicon), and with `--save` loads a
   saved game under each, plays 1000 ticks and requires the same final
   digest. `--previous-zip` compares the zip's file
   list with an earlier release's; a stapled application has one file more,
   `Contents/CodeResources`, the ticket.

It prints each package's SHA-256 at the end. A notarized package never has
the bytes of an earlier build, so release notes take these values. Its last
lines say whether the packages are a release: only when the release build
made them from a tree without uncommitted changes whose `HEAD` carries the
version's tag, and both were signed with a Developer ID, notarized and
stapled. Otherwise they say NOT FOR RELEASE and why.

## Setting up the Mac

The Xcode Command Line Tools (`xcode-select --install`) provide `codesign`,
`xcrun notarytool` and `xcrun stapler`; `pkgbuild` and `productbuild` come
with macOS. The build needs CMake 3.24 or newer and Python 3, and uses Ninja
when it is installed. The x86_64 checks need Rosetta on Apple silicon
(`softwareupdate --install-rosetta`). Downloading the dependencies, secure
timestamps, notarization and stapling need internet access.

### Signing identities

The login keychain holds the two Developer ID certificates, each with its
private key, and Apple's Developer ID intermediate certificate:
**Developer ID Application**, which signs the application, and **Developer
ID Installer**, which signs the installer package. `security find-identity -v`
lists both as valid. The script takes them from the environment of the
shell that runs it, never from a file of the repository:

```sh
export OA_MACOS_APP_IDENTITY="Developer ID Application"
export OA_MACOS_INSTALLER_IDENTITY="Developer ID Installer"
```

Each value is a certificate's name or a part of it that only one identity
in the keychains matches, as `codesign` and `productsign` take it. When
the keychains hold two of a kind, a renewed certificate beside an old one
for instance, give the full name that `security find-identity -v` prints.

The first time `codesign` or `productsign` uses a private key, macOS may
ask for the login keychain's password in a dialog, and the script waits
until it is answered; **Always Allow** lets that tool use the key from then
on without asking. Sign something once by hand to answer it before a
release, for example `productsign --sign "Developer ID Installer" in.pkg
out.pkg` on any unsigned package.

### Notary credentials

The script sends submissions with an App Store Connect API key. The
recommended way is to store the key's credentials in the login keychain
once, as a notarytool profile, and name the profile:

```sh
xcrun notarytool store-credentials open-annihilation-notary \
    --key /path/to/AuthKey_KEYID.p8 --key-id KEYID --issuer ISSUER-ID
export OA_MACOS_NOTARY_PROFILE=open-annihilation-notary
```

`store-credentials` checks the credentials with Apple before it saves them.
Without a profile, three variables name the key instead:
`OA_MACOS_NOTARY_KEY` (the path of the `.p8` file), `OA_MACOS_NOTARY_KEY_ID`
and `OA_MACOS_NOTARY_ISSUER`. Keep the key file outside the checkout. The
script passes these values to `xcrun notarytool` and never prints them.

The script does not print the identities either, but `codesign -dvv`,
`spctl -vvv`, `productsign` and `pkgutil --check-signature` print the name
of the certificate that signed a package, with its team identifier. Anyone
can read them from a signed package; keep the script's output and the
`work` folder private all the same.

## Making a release

Tag the release commit (the tag can stay local until the packages pass),
then, with the identities and the notary profile set, run the script from a
checkout of that commit without uncommitted changes:

```sh
git tag -a v0.5.0 -m "Open Annihilation 0.5.0"
tools/release_macos.sh --out "$HOME/releases/v0.5.0" \
    --game-dir "/path/to/Total Annihilation" --save "/path/to/a saved game.SAV" \
    --previous-zip "$HOME/releases/v0.4.3/open-annihilation-v0.4.3-macos-universal.zip"
```

The last line it prints must be "release v0.5.0: built from the tagged
tree, signed with a Developer ID, notarized and stapled". Then attach the
zip and the installer package to the GitHub release, with the SHA-256
values the script printed.

The first signed release also changes what the README and the release
notes tell a player: that the application is signed and notarized, so
Gatekeeper opens it without asking, and that the installer package puts it
in `/Applications`.

`tools/release_macos.sh --help` lists every option: `--build-dir`, `--deps`
and `--jobs` choose where and how the game is built.

## Without a Developer ID

Without `OA_MACOS_APP_IDENTITY`, or with `--unsigned`, the application is
signed ad hoc, the installer package is left unsigned and nothing is
notarized; the script says so first, and its last line says NOT FOR
RELEASE. Gatekeeper then asks before it opens the application, as the
README describes. Signing without notary credentials signs and does not
notarize, and Apple notarizes only what a Developer ID signed.

`--app BUNDLE` packages a bundle already built instead of building one, and
leaves out the checks of the release build, so its packages are never a
release, whatever signs them. The `release-macos-package`
test runs the script that way, with `--unsigned`, on the game every macOS
build makes, so that continuous integration keeps the packaging working
without any key or Apple's services.

## The hardened runtime

The application is signed with the hardened runtime and no entitlements,
since it needs none: it loads no code but its own executable and the
system's libraries (SDL3 and zlib are linked into the executable),
makes no executable memory, reads no `DYLD_` variables, and uses neither
camera nor microphone. The x86_64 code runs under Rosetta with the same
signature. Add an entitlement only when a checked run shows the hardened
runtime stopping the game, and say beside it why.

## When Apple rejects a submission

The script prints the submission's ID and status and the issues Apple's log
lists, and keeps the log in `work` as `notary-application.json` or
`notary-installer.json`. `xcrun notarytool log ID`, with the same
credentials, fetches it again, and `xcrun notarytool history` lists the
submissions.

## Checking packages by hand

These are the script's checks, to run again on a package; nothing is
installed. For an application:

```sh
codesign --verify --deep --strict --verbose=2 "Open Annihilation.app"
codesign -dvv "Open Annihilation.app"   # runtime flag, Developer ID Application, Timestamp, TeamIdentifier
spctl -a -vvv -t exec "Open Annihilation.app"   # accepted, source=Notarized Developer ID
xcrun stapler validate "Open Annihilation.app"
```

For the installer package:

```sh
pkgutil --check-signature open-annihilation-vX.Y.Z-macos-universal.pkg
spctl -a -vvv -t install open-annihilation-vX.Y.Z-macos-universal.pkg
xcrun stapler validate open-annihilation-vX.Y.Z-macos-universal.pkg
pkgutil --payload-files open-annihilation-vX.Y.Z-macos-universal.pkg
pkgutil --expand-full open-annihilation-vX.Y.Z-macos-universal.pkg expanded
```

`pkgutil --payload-files` also lists the AppleDouble (`._`) entries that
carry a file's extended attributes, which Installer would set on the files
it writes; the script leaves them out, so it lists none. The expanded
package holds the application in `open-annihilation.pkg/Payload`.

## The oldest macOS release

The packages run on macOS 11.0 or later: `macos_minimum` in
`tools/release_macos.sh` names it, the dependencies and the game are built
for it, and the checks hold the build to it. Supporting an older release
on Intel Macs is a change of its own: the dependencies rebuilt for it, that
value and the release notes changed, and a run on that release of macOS. Apple silicon needs
macOS 11.0 in any case.

## Developer builds

These commands build the game so a developer can start it. They are not the
release packages. The regression suite's native packaging script makes
the Windows, Linux and Steam Deck release packages. Windows 95's release
package is `nix build .#win95`. A developer build whose commit does not
carry the version's tag puts that commit's twelve-character name in the
file name (`open-annihilation-vX.Y.Z-<commit>-<platform>`), and `-dirty`
when the tree has uncommitted changes. A tagged commit with a clean tree
keeps `open-annihilation-vX.Y.Z-<platform>`. A tagged commit with
uncommitted changes still inserts the commit and `-dirty`. The Nix store
path carries the source revision. iOS and iPadOS are one project and one
bundle; the bundle version stays a number.

The executable starts Total Annihilation or Total Annihilation: Kingdoms
with `--game totala` or `--game kingdoms`. When one of these scripts starts
what it built, it prints `developer start`. The suite cases
`macos-headless-start`, `macos-x86-64-headless-start`,
`windows-x64-headless-start`, `windows-x86-headless-start`,
`win11arm-arm64-headless-start`, `xp-modern-headless-start`,
`linux-amd64-headless-start`, `linux-arm64-headless-start`,
`linux-armhf-headless-start` and `ios-sim-start` start Total Annihilation
only. These scripts do not run those cases.

| Platform | Developer command | What it builds |
|---|---|---|
| macOS | `tools/release_macos.sh` | the macOS release described above |
| Windows x64 | `tools/build_windows.sh --arch x64` | a developer zip of the executable and the programs beside it |
| Windows x86 | `tools/build_windows.sh --arch x86` | the same, named `windows-x86` |
| Windows ARM | `tools/build_windows.sh --arch arm` | the same, named `windows-arm64` |
| Windows XP | `tools/build_windows.sh --arch xp` | the same, named `windows-xp` |
| Windows 95 | `tools/build_windows.sh --win95` | a developer zip named `windows-95`; the release package is `nix build .#win95` |
| Linux x86_64 | `nix build .#linux-x86_64` | the developer build for an x86_64 Linux host |
| Linux ARM64, including a 64-bit Raspberry Pi | `nix build .#linux-arm64` | the developer build for an aarch64 Linux host, or a cross build from x86_64-linux |
| Linux ARM32, the 32-bit Raspberry Pi | `nix build .#linux-armhf` | a cross build |
| iOS and iPadOS | `platforms/ios/scripts/xcode.sh` | one simulator project; `platforms/ios/run.sh --headless --game totala` or `--game kingdoms` starts it |
| Steam Deck files | `cmake --build build --target oa-steam-deck-files` | the `steam-deck` folder only. The game is the Linux x86_64 package, and the Deck starts only as that package does |

`--game-dir` is the Total Annihilation folder and `--kingdoms-game-dir` is
the Kingdoms folder. The macOS and Windows scripts start the built program
headless when those are passed. On iOS, `platforms/ios/run.sh --headless`
watches the simulator's console and then stops the app. A Mac does not
produce the Linux packages: the flake lists `x86_64-linux` and
`aarch64-linux` only.

### Graphics packs on Windows

The x64 and ARM64 packages require the same static glslang and SPIRV-Cross
libraries as macOS. `tools/build_windows.sh` sets `OA_SHADER_COMPILER=ON`
for both. This is also the default in a fresh 64-bit Windows build with
Visual Studio or MinGW. When reusing an older build tree, pass
`-DOA_SHADER_COMPILER=ON` to CMake to replace its cached `AUTO`.

At configure time the build host runs `tools/bootstrap_windows_deps.py`
with `--shader-sources` and the build folder. It checks the downloads
against the pins in `tools/bootstrap_shader_compiler.py` and unpacks them
under `shader-sources/` there. The engine builds the libraries in
`shader-libs/` with its own toolchain and configuration. No shader DLL
goes in the package. Check for
`Graphics packs' shaders: compiled with glslang and SPIRV-Cross` in the
configure log and run `present-shader-packs` in a build with tests.

The 32-bit Windows packages set `OA_SHADER_COMPILER=OFF`. They skip the
downloads and draw units with their usual shading. So do the flake's
Windows builds, because a Nix build has no network.

## The Steam Deck package

The Steam Deck release package is the suite's Linux x86_64 release package
with one folder more, `steam-deck`, beside `open-annihilation`. It starts
only as that Linux package does:

| File | What it holds |
|---|---|
| `open-annihilation-vX.Y.Z-steam-deck.zip` | the folder `open-annihilation-vX.Y.Z-steam-deck`, holding the Linux x86_64 package's files (`open-annihilation`, `oa-intro`, `oa-tool`, `LICENSE`, `ATTRIBUTIONS.md`, `licenses/`, `fonts/` and `registries/`) and the `steam-deck` folder |

The `steam-deck` folder holds the Steam Input templates and the library
artwork that the Steam Deck guide
([steam-deck.md](../installation/steam-deck.md)) has the player install by
hand, on a Steam Deck or any Linux computer with Steam; nothing in it adds
the game to Steam. Make it first, in a build tree of the release's commit
for the machine that makes the package, which need not be the tree the
package's game comes from:

```sh
cmake --build build --target oa-steam-deck-files
```

This writes `build/steam-deck`, made afresh each time. `oa-steam-artwork`,
which draws the pictures, is a program of that build and runs while the
target is built, so a tree cross-compiled for another system cannot write
the folder. It holds:

| File | What it is |
|---|---|
| `artwork/portrait.png`, `wide.png`, `hero.png`, `logo.png`, `icon.png` | Steam's library pictures, which `oa-steam-artwork` makes from `branding/open-annihilation-icon.png` and the bundled fonts at that moment: 600×900, 920×430, 1920×620, the logo as wide as the icon and the name need, and 256×256 |
| `open-annihilation.vdf`, `open-annihilation-keyboard-mouse.vdf` | The two Steam Input templates |
| `README.md` | What the folder holds, and how to install the templates and the artwork by hand |

Then put the Linux x86_64 package's files in a folder named
`open-annihilation-vX.Y.Z-steam-deck`, copy the `steam-deck` folder into it
beside them, and zip that folder as the other packages are zipped: the
folder alone at the top of the zip, with `open-annihilation`, `oa-intro`
and `oa-tool` still allowed to run. The artwork is the Open Annihilation
branding, under the terms of
`licenses/LicenseRef-OpenAnnihilation-Branding.txt`, which the package
already carries; it is made at packaging time and never committed.

Before a release, check the folder: each picture has the size above, and
both templates and the README are there. The Linux x86_64, arm64 and armhf
packages have no `steam-deck` folder.

The SDL in the Linux and Steam Deck packages, as in every package, is the
pinned release with the patches in
[tools/sdl-patches](../../tools/sdl-patches/README.md) applied, which
`tools/bootstrap_sdl.py` applies when it unpacks the release;
[ATTRIBUTIONS.md](../../ATTRIBUTIONS.md) says so. One of them lets the
game play its light ticks on the Steam Deck's trackpads.

## The Windows installers

The four Windows packages are `windows-x64`, `windows-x86`, `windows-arm64`
and `windows-95`. The suite lays each one out as a folder named
`open-annihilation-<version>-<package>` and zips that folder. The same
folder is what the installer packs. It holds `open-annihilation.exe`,
`oa-intro.exe`, `oa-tool.exe`, `LICENSE`, `ATTRIBUTIONS.md`, `licenses/`,
`fonts/`, `languages/interface.tdf`, `registries/` and `brains/` with
Classic packed as `classic.oabrain` and Classic Kingdoms as
`classic-kingdoms.oabrain`. When the folder also holds
`coreprime.ccx`, the installer packs it and the uninstaller removes it;
a Windows 95 folder has none, and the installer does not require it.
Every language file in the folder is installed, and the uninstaller
removes those files. `fonts/` is copied as a tree, so page-font folders
in the package are installed and removed with the text fonts. When the folder also holds
`oa-update.exe`, the installer packs that too. An installed
`oa-update.exe` is renamed to `oa-update-old.exe` first, since the helper
that runs the setup may run from it and no Windows lets a running
program's file be written; Vista and later let it be renamed. The old file
is deleted once the new one is written, or at the next restart while it
still runs, and a failed rename leaves things as they were. The
uninstaller removes `oa-update.exe` and `oa-update-old.exe` whether or not
this package carried them. The same goes for
`accesskit.dll`, the screen reader's library, which every package but
Windows 95's carries; its notices are the `AccessKit-*` files in
`licenses/`. The installer
refuses a folder whose `brains/` lacks `classic.oabrain` or
`classic-kingdoms.oabrain`, and installs both into `brains` beside the game.
The uninstaller removes them.

`packaging/windows/open-annihilation.nsi` is the one NSIS 3 script. Build
it with `makensis`, which is the `nsis` package on Debian and Nix and
`brew install makensis` on macOS (the program is `makensis`). The defines
come before the script name, the package folder is absolute and has no
trailing slash, and the version is the one the package carries:

```sh
makensis -WX \
  -DOA_PACKAGE=windows-x64 \
  -DOA_PACKAGE_DIR="$PWD/open-annihilation-0.8.0-windows-x64" \
  -DOA_VERSION=0.8.0 \
  packaging/windows/open-annihilation.nsi
```

`OA_PACKAGE` is `windows-x64`, `windows-x86`, `windows-arm64` or
`windows-95`. The installer is written beside the folder, as
`open-annihilation-<version>-<package>-setup.exe`, next to the package
zip. The icon is `branding/open-annihilation.ico`, the one the game's
executable embeds, unless `-DOA_ICON` names another. Leave out `-NOCD`,
or the default icon path is read from the wrong directory.

`windows-95` is built ANSI (`Unicode false`). The other three are Unicode.
The 64-bit and ARM installers use `$PROGRAMFILES64` and the 64-bit
registry view. The 32-bit and Windows 95 installers use `$PROGRAMFILES`
and the ordinary registry view. A desktop shortcut is a component, on by
default. A silent install of a new folder adds it. A silent install over a
copy already there keeps the choice that copy recorded, so a shortcut the
player removed stays removed, and that choice is written back. Silent
install is `/S`, and `/D=C:\Games\Open Annihilation` chooses the folder
when it is the last argument and is not quoted. Silent uninstall is
`Uninstall.exe /S` in the install folder.

`packaging/windows/build-installers.sh` lays out four folders in that
shape, using the tree's notices, catalogue and registries and stand-in
executables, including a stand-in `oa-update.exe`, and a stand-in
`accesskit.dll` in every folder but Windows 95's, and builds all four
with Homebrew's `makensis`. It checks that each installer lists
`oa-update.exe` and moves an installed helper aside first (a leftover
`oa-update-old.exe` deleted, the helper renamed to it, the new one written,
the old name given back when it was not, the old file deleted now or at the
next restart, and the uninstaller deleting it too), that the three that are
not Windows 95's list `accesskit.dll` and the Windows 95 one does not, that
a folder without `oa-update.exe` still builds and moves nothing aside, and
that
an unknown package name, a folder missing `LICENSE` and a folder missing
`classic.oabrain` or `classic-kingdoms.oabrain` in `brains/` are refused.

NSIS 3's ANSI installer is what the Windows 95 package ships. A run on a
Windows 95 machine is what shows that it starts there. If that run fails,
build the Windows 95 installer with NSIS 2.46 instead. Two things differ.
NSIS 2.46 is ANSI already and has no `Unicode` instruction; this script
emits `Unicode` only when `NSIS_CHAR_SIZE` is defined, which NSIS 3 does
and 2.46 does not. The icon's images are PNG, which NSIS 3 accepts and
2.46 does not, so a 2.46 build needs `-DOA_ICON` pointing at an icon whose
images are BMP. NSIS 2.46 also reads both sides of a `!if`, so it would
open the NSIS 3 headers this script includes for the other packages
(`x64.nsh` and `WinVer.nsh`) and stop. NSIS 3 skips the side it does not
take.

## The Windows 95 package

`nix build .#win95` builds the Windows 95 package. The flake's systems are
`x86_64-linux` and `aarch64-linux`. `tools/nix/windows.nix` installs the
package into `$out/bin`, which is the package root the suite copies:

| File | What it is |
|---|---|
| `open-annihilation.exe`, `oa-tool.exe` | the game and the tool, stripped, from a Release build with the self-checks left out |
| `oa-intro.exe` | the intro player the game already links, built with the same Windows 95 toolchain and stripped the same way |
| `oa-update.exe` | the update helper, built with that toolchain, stripped, and installed with the package |
| `LICENSE`, `ATTRIBUTIONS.md`, `licenses/` | the notices the other Windows packages carry; not the Linux-only SDL notice |
| `fonts/` | the text fonts |
| `languages/interface.tdf` | the interface catalogue |
| `registries/` | the registries the game ships with |

`$out/symbols` holds those programs as the build linked them, symbol
table included, and nothing else. The suite's symbols zip is made from that
directory. What remains different from the 32-bit Windows package is the
toolchain: no SSE, floats on the processor's floating-point unit, the C library Windows 95 ships,
and executables stamped for Windows 95. The code generation is otherwise
the release build's.

The other Windows outputs of the flake (`windows`, `windows-i686`) still
install only the executables, the fonts and the registries, unstripped. The
suite lays those packages out and strips them. A start of `oa-intro.exe` on
a Windows 95 machine is not part of building the package.

## The signed feed

A release is offered to players from signed feeds, one file for each
channel and for each group of copies that reads it. After the packages
are built, write each feed, sign it and check it as
[The engine feed](engine-feed.md) describes.

### Releasing through the testing channel

A release goes to the testing channel first, so that the maintainer's own
copies take it the way players will, then to the stable channel. Every
feed is signed with the release key on the signing machine. Upload each
`.sig` with its feed, the feed first.

1. Upload the packages to `v1/engine/<version>/` on the downloads host.
2. Write `testing-2.json` with `--channel testing`, the release's
   packages and `--previous testing-2.json` (the last testing feed; the
   first time, leave `--previous` out), and the ping options when the
   release reports checks. Sign it, check it with
   `oa-tool engine-feed check --channel testing testing-2.json`, upload
   it, and check it again with `--url`. No copy before 0.8.12 reads a
   testing file, so `testing.json` is not needed.
3. Update the maintainer's own installs on the testing channel: the Mac
   installed from the `.pkg`, a Windows install and a Linux install, each
   a normal release build. On each, set Settings › Developer › Update
   channel to Testing (or start it once with `--update-channel testing`),
   press Check now on Settings › Updates, which names "Testing channel",
   and install the release. Check that each starts on the new version and
   reaches the main menu.
4. Write and sign the stable files with `--channel stable`, and upload
   them:
   - `stable-2.json`, read by 0.8.12 and later, with every package of the
     release, a package's own `--package-from` and the `--install-page`
     where older copies install by hand, and `--previous stable-2.json`
     (the first time, `--previous stable.json`);
   - `stable.json`, read by 0.8.9 to 0.8.11, with the same release but
     without `macos-universal` while those copies' Mac updater is in use,
     and `--previous stable.json`.

   Check both with `--url`. Players get the release from here; the
   maintainer's copies can go back to Stable, which offers nothing until
   the release after.
