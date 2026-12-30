#!/usr/bin/env bash
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Build the four Windows installers with makensis, from package folders laid
# out the way the suite lays them out, and check the installers it wrote.
#
# Homebrew: brew install makensis (the formula is nsis; the program is
# makensis). Debian and Nix ship the same program as the nsis package.
# This script uses /opt/homebrew/bin/makensis when it is there, otherwise
# makensis on PATH. MAKENSIS overrides both.
#
# The folders hold the tree's LICENSE, ATTRIBUTIONS.md, licenses/,
# languages/interface.tdf, registries/ and stand-ins for brains/classic.oabrain
# and brains/classic-kingdoms.oabrain, plus stand-in executables and one stand-in font. makensis only packs those
# files; it does not run them.
# Pass a scratch directory to keep (it must contain G82). The default is
# $TMPDIR/G82-installers, and the script replaces that directory.
#
#   packaging/windows/build-installers.sh
#   packaging/windows/build-installers.sh /tmp/G82-installers
set -euo pipefail

repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
out=${1:-${TMPDIR:-/tmp}/G82-installers}
case "$out" in
    *G82*) ;;
    *) echo "G82: refusing to replace a directory whose path does not contain G82" >&2; exit 2 ;;
esac

if [[ -n "${MAKENSIS:-}" ]]; then
    makensis=$MAKENSIS
elif [[ -x /opt/homebrew/bin/makensis ]]; then
    makensis=/opt/homebrew/bin/makensis
elif command -v makensis >/dev/null 2>&1; then
    makensis=$(command -v makensis)
else
    echo "G82: makensis not found. Install it with: brew install makensis" >&2
    exit 1
fi

version=$(sed -n 's/^project(open_annihilation VERSION \([0-9.][0-9.]*\).*/\1/p' "$repo/CMakeLists.txt")
if [[ -z "$version" ]]; then
    echo "G82: no project version in CMakeLists.txt" >&2
    exit 1
fi

rm -rf "$out"
mkdir -p "$out"

fail() {
    echo "G82: $*" >&2
    exit 1
}

lay_out() {
    local dir=$1
    local with_intro=$2
    mkdir -p "$dir/licenses" "$dir/fonts" "$dir/languages" "$dir/registries" "$dir/brains"
    cp -p "$repo/LICENSE" "$repo/ATTRIBUTIONS.md" "$dir/"
    cp -p "$repo/licenses/"* "$dir/licenses/"
    cp -p "$repo/languages/interface.tdf" "$dir/languages/"
    cp -p "$repo/registries/"*.yaml "$dir/registries/"
    # The installer requires both files. The bytes are stand-ins; a real
    # package carries the brains the build packed.
    printf 'oabrain' > "$dir/brains/classic.oabrain"
    printf 'oabrain' > "$dir/brains/classic-kingdoms.oabrain"
    printf 'MZ' > "$dir/fonts/DejaVuSans.ttf"
    printf 'MZ' > "$dir/open-annihilation.exe"
    printf 'MZ' > "$dir/oa-tool.exe"
    printf 'MZ' > "$dir/oa-update.exe"
    if [[ "$with_intro" == yes ]]; then
        printf 'MZ' > "$dir/oa-intro.exe"
    fi
    # The screen reader's library, in every package but Windows 95's.
    case "$dir" in
        *-windows-95) ;;
        *) printf 'MZ' > "$dir/accesskit.dll" ;;
    esac
}

compile_log() {
    local package=$1
    local dir=$2
    local log=$3
    shift 3
    # Extra makensis flags follow the log path.
    "$makensis" -WX "$@" \
        -DOA_PACKAGE="$package" \
        -DOA_PACKAGE_DIR="$dir" \
        -DOA_VERSION="$version" \
        "$repo/packaging/windows/open-annihilation.nsi" >"$log" 2>&1
}

expect_installer() {
    local package=$1
    local dir=$2
    local target=$3
    local log=$4
    local setup=$dir-setup.exe
    local base
    base=$(basename -- "$dir")
    [[ -f "$setup" ]] || fail "$package: missing $setup"
    [[ $(basename -- "$setup") == "open-annihilation-$version-$package-setup.exe" ]] \
        || fail "$package: setup name is $(basename -- "$setup")"
    [[ "$base" == "open-annihilation-$version-$package" ]] || fail "$package: folder name is $base"
    [[ ! -e "$dir/$(basename -- "$setup")" ]] || fail "$package: setup landed inside the package folder"
    local kind
    kind=$(file -b "$setup")
    [[ "$kind" == *PE32\ * ]] || fail "$package: not a PE32 executable ($kind)"
    [[ "$kind" != *PE32+* ]] || fail "$package: PE32+ executable ($kind)"
    grep -q "writing output ($target)" "$log" || fail "$package: log has no $target"
}

# The first line of a verbose compile log that holds `text`, or 0.
first_line() {
    local log=$1
    local text=$2
    local found
    found=$(grep -n -F -m 1 -- "$text" "$log" | cut -d: -f1)
    echo "${found:-0}"
}

# A helper that runs the setup from the install folder is moved aside
# before the new one is written, since a running program's file cannot be
# written: a leftover is deleted, the helper renamed to oa-update-old.exe,
# the new one written, the old name given back when it was not, and the old
# file deleted now or at the next restart. The uninstaller deletes it too.
expect_helper_moved_aside() {
    local package=$1
    local log=$2
    local leftover rename write back after uninstall
    leftover=$(first_line "$log" 'Delete: "$INSTDIR\oa-update-old.exe"')
    rename=$(first_line "$log" 'Rename: $INSTDIR\oa-update.exe->$INSTDIR\oa-update-old.exe')
    write=$(first_line "$log" 'File: "oa-update.exe"')
    back=$(first_line "$log" 'Rename: $INSTDIR\oa-update-old.exe->$INSTDIR\oa-update.exe')
    after=$(first_line "$log" 'Delete: /REBOOTOK "$INSTDIR\oa-update-old.exe"')
    uninstall=$(grep -c -F 'Delete: "$INSTDIR\oa-update-old.exe"' "$log" || true)
    (( leftover > 0 && leftover < rename && rename < write && write < back && back < after )) \
        || fail "$package: the running helper is not moved aside before oa-update.exe is written"
    (( uninstall == 2 )) || fail "$package: the uninstaller does not delete oa-update-old.exe"
    echo "G82: $package moves a running helper aside"
}

# One verbose compile shows the paths stored in the installer.
x64_dir=$out/open-annihilation-$version-windows-x64
lay_out "$x64_dir" yes
x64_log=$out/windows-x64.log
if ! compile_log windows-x64 "$x64_dir" "$x64_log" -V4; then
    cat "$x64_log" >&2
    fail "makensis failed for windows-x64"
fi
expect_installer windows-x64 "$x64_dir" x86-unicode "$x64_log"
# File /r stores each file's own name under the SetOutPath, so a license
# lands in $INSTDIR\licenses and not in $INSTDIR\licenses\licenses.
grep -q 'SetOutPath: "\$INSTDIR\\licenses"' "$x64_log" \
    || fail "windows-x64: licenses were not installed into the licenses folder"
grep -q 'File: "zlib-LICENSE.txt"' "$x64_log" \
    || fail "windows-x64: license file was not stored"
if grep -q 'SetOutPath: "\$INSTDIR\\licenses\\licenses"' "$x64_log"; then
    fail "windows-x64: licenses path is nested twice"
fi
grep -q 'SetOutPath: "\$INSTDIR\\languages"' "$x64_log" \
    || fail "windows-x64: languages folder was not set"
grep -q 'File: "interface.tdf"' "$x64_log" || fail "windows-x64: interface.tdf was not stored"
if grep -q 'File: "coreprime.ccx"' "$x64_log"; then
    fail "windows-x64: coreprime.ccx was stored though the folder has none"
fi
grep -q 'SetOutPath: "\$INSTDIR\\brains"' "$x64_log" \
    || fail "windows-x64: brains folder was not set"
for brain in classic classic-kingdoms; do
    grep -q "File: \"$brain.oabrain\"" "$x64_log" \
        || fail "windows-x64: $brain.oabrain was not stored"
done
grep -q 'File: "oa-update.exe"' "$x64_log" || fail "windows-x64: oa-update.exe was not stored"
echo "G82: windows-x64 lists oa-update.exe"
expect_helper_moved_aside windows-x64 "$x64_log"
grep -q 'File: "accesskit.dll"' "$x64_log" || fail "windows-x64: accesskit.dll was not stored"
grep -q 'File: "AccessKit-MIT.txt"' "$x64_log" || fail "windows-x64: AccessKit's notice was not stored"
echo "G82: windows-x64 lists accesskit.dll"

build_one() {
    local package=$1
    local target=$2
    local dir=$out/open-annihilation-$version-$package
    local log=$out/$package.log
    lay_out "$dir" yes
    if ! compile_log "$package" "$dir" "$log" -V4; then
        cat "$log" >&2
        fail "makensis failed for $package"
    fi
    expect_installer "$package" "$dir" "$target" "$log"
    grep -q 'File: "oa-update.exe"' "$log" || fail "$package: oa-update.exe was not stored"
    echo "G82: $package lists oa-update.exe"
    expect_helper_moved_aside "$package" "$log"
    if [[ "$package" != windows-95 ]]; then
        grep -q 'File: "accesskit.dll"' "$log" || fail "$package: accesskit.dll was not stored"
        echo "G82: $package lists accesskit.dll"
    fi
}

build_one windows-x86 x86-unicode
build_one windows-arm64 x86-unicode
build_one windows-95 x86-ansi
if grep -q 'File: "coreprime.ccx"' "$out/windows-95.log"; then
    fail "windows-95 packed coreprime.ccx"
fi
echo "G82: windows-95 does not pack coreprime.ccx"
if grep -q 'File: "accesskit.dll"' "$out/windows-95.log"; then
    fail "windows-95 packed accesskit.dll"
fi
echo "G82: windows-95 does not pack accesskit.dll"

# A folder that holds the module's files packs them, including a page-font
# file with no extension. A folder without them, above, does not.
module=$out/open-annihilation-$version-windows-x64-module
lay_out "$module" yes
printf 'ccx' > "$module/coreprime.ccx"
module_language="$(find "$repo/languages" -maxdepth 1 -name '*.tdf' ! -name 'interface.tdf' -print)"
[[ -n "$module_language" ]] || fail "the tree has no module language file"
cp -p "$module_language" "$module/languages/"
mkdir -p "$module/fonts/liberation"
printf 'font' > "$module/fonts/liberation/LiberationSans-Regular.ttf"
printf 'licence' > "$module/fonts/liberation/LICENSE"
module_log=$out/module.log
if ! compile_log windows-x64 "$module" "$module_log" -V4; then
    cat "$module_log" >&2
    fail "makensis failed for a package with the module's files"
fi
grep -q 'File: "coreprime.ccx"' "$module_log" || fail "module package: coreprime.ccx was not stored"
module_base="$(basename "$module_language")"
grep -q "File: \"$module_base\"" "$module_log" || fail "module package: $module_base was not stored"
grep -q 'LiberationSans-Regular.ttf' "$module_log" || fail "module package: page font was not stored"
grep -q 'LICENSE' "$module_log" || fail "module package: page-font licence was not stored"
echo "G82: a package with the module's files stores them"

# oa-update.exe is packed only when the package folder has it. Suite packages
# gain it later, so a folder without the file must still build.
plain=$out/open-annihilation-$version-windows-x64-no-helper
lay_out "$plain" yes
rm -f "$plain/oa-update.exe"
plain_log=$out/no-helper.log
if ! compile_log windows-x64 "$plain" "$plain_log" -V4; then
    cat "$plain_log" >&2
    fail "makensis failed for a package without oa-update.exe"
fi
if grep -q 'File: "oa-update.exe"' "$plain_log"; then
    fail "a package without oa-update.exe still packed it"
fi
if grep -q -F 'Rename: $INSTDIR\oa-update.exe' "$plain_log"; then
    fail "a package without oa-update.exe still moves the installed helper aside"
fi
echo "G82: an installer without oa-update.exe still builds"

# A package that is not one of the four is refused before it reads files.
bad_log=$out/bad-package.log
if compile_log windows-ia64 "$x64_dir" "$bad_log"; then
    fail "unknown package was accepted"
fi
grep -q "OA_PACKAGE must be" "$bad_log" || fail "unknown package failed for another reason"

# A folder missing a notice is refused.
thin=$out/open-annihilation-$version-windows-x64-thin
lay_out "$thin" yes
rm -f "$thin/LICENSE"
thin_log=$out/thin.log
if compile_log windows-x64 "$thin" "$thin_log"; then
    fail "package without LICENSE was accepted"
fi
grep -q "missing LICENSE" "$thin_log" || fail "missing LICENSE failed for another reason"

# A folder missing either game's Classic is refused.
for brain in classic classic-kingdoms; do
    nobrain=$out/open-annihilation-$version-windows-x64-no-$brain
    lay_out "$nobrain" yes
    rm -f "$nobrain/brains/$brain.oabrain"
    nobrain_log=$out/no-$brain.log
    if compile_log windows-x64 "$nobrain" "$nobrain_log"; then
        fail "package without brains/$brain.oabrain was accepted"
    fi
    grep -q "missing brains/$brain.oabrain" "$nobrain_log" \
        || fail "missing $brain.oabrain failed for another reason"
done

echo "G82: four installers built with $("$makensis" -VERSION) for $version"
echo "G82: $out"
