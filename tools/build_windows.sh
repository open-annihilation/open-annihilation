#!/usr/bin/env bash
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Cross-build the project for Windows from macOS or Linux with a mingw-w64
# cross-compiler. --arch selects the package: x64 (x86_64-w64-mingw32),
# x86 (i686-w64-mingw32), arm (aarch64-w64-mingw32) or xp (i686 with
# OA_WINDOWS_XP). Without --arch the triple is OA_MINGW_TRIPLE, and --xp
# still marks a build that also runs on Windows XP. zlib, SDL3 and FreeType
# are built for the target into local/deps/<name> on first use, and the text
# fonts, the same for every target, into local/deps/text-fonts. The page
# fonts go into local/deps/fonts the same way; a Windows 95 build leaves the
# module off and does not copy them. The tree (or the project that --source
# names, which adds this one) is configured in build-<name> with
# cmake/toolchains/<triple>.cmake and every target is compiled. <name> is
# windows for x86-64, windows-i686 for 32-bit x86 and windows-arm64 for ARM,
# with -xp added for Windows XP, so that each target keeps its own
# dependencies and build tree. The one executable starts either game.
set -euo pipefail

repo_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
triple="${OA_MINGW_TRIPLE:-x86_64-w64-mingw32}"
deps="${OA_WINDOWS_DEPS:-}"
build_dir="${OA_WINDOWS_BUILD_DIR:-}"
source_dir="$repo_dir"
build_type="${OA_BUILD_TYPE:-Release}"
jobs="${OA_BUILD_JOBS:-6}"
testing=ON
windows_xp=OFF
windows_95=OFF
run_tests=0
arch_choice=""
game_dir=""
kingdoms_game_dir=""
targets=()

usage() {
    cat <<'USAGE'
Usage: tools/build_windows.sh [--arch x64|x86|arm|xp] [--xp] [--win95]
                              [--no-tests] [--run-tests]
                              [--build-type TYPE] [--jobs N] [--target NAME]...
                              [--source DIR]
                              [--game-dir DIR] [--kingdoms-game-dir DIR]

Cross-builds the project for Windows with a mingw-w64 cross-compiler. The
one executable starts either game, with --game totala or --game kingdoms.
--arch selects the package:

  x64   64-bit Windows (x86_64-w64-mingw32), build-windows/
  x86   32-bit Windows (i686-w64-mingw32), build-windows-i686/
  arm   64-bit ARM Windows (aarch64-w64-mingw32), build-windows-arm64/
  xp    32-bit Windows XP (i686, OA_WINDOWS_XP), build-windows-i686-xp/

Without --arch the triple is OA_MINGW_TRIPLE (x86_64-w64-mingw32, or
i686-w64-mingw32). Executables are *.exe with the run-time libraries linked
statically. They run on Windows, or here under Wine when wine is on PATH and
a game directory is named (tools/test_windows.sh provides a container with
the x86-64 toolchain and Wine on macOS and Linux). A tree that is not tagged
with its version puts the commit in the package folder name.

  --arch ARCH       The package to build: x64, x86, arm or xp
  --xp              Build executables that also run on Windows XP
                    (OA_WINDOWS_XP): SP3 for 32-bit x86, the 64-bit edition
                    for x86-64. --arch xp already selects the 32-bit edition
  --win95           Build executables that also run on Windows 95
                    (OA_WINDOWS_95), 32-bit x86 only. The zip is named
                    windows-95. This is a developer build; the release
                    package is nix build .#win95
  --no-tests        Configure with BUILD_TESTING=OFF
  --run-tests       Run ctest after the build, each test executable through
                    Wine (CMAKE_TEST_LAUNCHER); needs wine on PATH and CMake 3.29+.
                    OA_WINDOWS_CTEST_ARGS adds ctest arguments (e.g. -R or -E).
  --build-type TYPE CMake build type (default: Release)
  --jobs N          Parallel compile jobs (default: 6)
  --target NAME     Build only this target (repeatable). Stops when
                    those targets are built, and does not zip or start
                    whatever executable the build folder already holds
  --source DIR      Configure DIR, a project that adds this one, instead of this
                    tree; its build tree defaults to DIR/build-windows (with the
                    same additions)
  --game-dir DIR    Start the built game headless into Total Annihilation
                    (--game totala) over this folder, under Wine when wine
                    is on PATH
  --kingdoms-game-dir DIR
                    Also start it headless into Kingdoms (--game kingdoms).
                    The script prints "developer start". The suite cases
                    windows-x64-headless-start, windows-x86-headless-start,
                    win11arm-arm64-headless-start and xp-modern-headless-start
                    start Total Annihilation only and are not run here
  -h, --help        Show this help

Environment: OA_MINGW_TRIPLE (x86_64-w64-mingw32, the default,
i686-w64-mingw32, or aarch64-w64-mingw32), OA_WINDOWS_DEPS (default:
local/deps/windows, with the
same additions as the build tree), OA_WINDOWS_BUILD_DIR, OA_BUILD_TYPE,
OA_BUILD_JOBS, OA_WINDOWS_CTEST_ARGS, OA_WINDOWS_CCACHE (0 builds without
ccache), OA_HOST_OA_TOOL (the host build's oa-tool, used to pack Classic
beside the game; when unset, build/oa-tool is passed if that file exists,
and an empty value leaves Classic unpacked). A dependency folder or build
tree made for another target is refused rather than mixed with this one's.
USAGE
}

require_value() {
    if [[ $# -lt 2 || -z "$2" ]]; then
        printf 'build_windows.sh: %s requires a value\n' "$1" >&2
        exit 2
    fi
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        -h|--help) usage; exit 0 ;;
        --build-type) require_value "$@"; build_type="$2"; shift 2 ;;
        --jobs) require_value "$@"; jobs="$2"; shift 2 ;;
        --target) require_value "$@"; targets+=("$2"); shift 2 ;;
        --source) require_value "$@"; source_dir="$2"; shift 2 ;;
        --arch) require_value "$@"; arch_choice="$2"; shift 2 ;;
        --game-dir) require_value "$@"; game_dir="$2"; shift 2 ;;
        --kingdoms-game-dir) require_value "$@"; kingdoms_game_dir="$2"; shift 2 ;;
        --xp) windows_xp=ON; shift ;;
        --win95) windows_95=ON; shift ;;
        --no-tests) testing=OFF; shift ;;
        --run-tests) run_tests=1; shift ;;
        *) printf 'build_windows.sh: unknown option: %s\n' "$1" >&2; usage >&2; exit 2 ;;
    esac
done

# --arch names the package. It wins over OA_MINGW_TRIPLE.
case "$arch_choice" in
    "") ;;
    x64) triple=x86_64-w64-mingw32 ;;
    x86) triple=i686-w64-mingw32 ;;
    arm) triple=aarch64-w64-mingw32 ;;
    xp) triple=i686-w64-mingw32; windows_xp=ON ;;
    *)
        printf 'build_windows.sh: --arch %s is not x64, x86, arm or xp\n' "$arch_choice" >&2
        exit 2
        ;;
esac
if [[ "$arch_choice" == xp && "$windows_95" == ON ]]; then
    printf 'build_windows.sh: --arch xp and --win95 are different packages\n' >&2
    exit 2
fi

# The targets this script builds, each with a toolchain file of its own.
case "$triple" in
    x86_64-w64-mingw32) name=windows; debian_package=g++-mingw-w64-x86-64; package_id=windows-x64 ;;
    i686-w64-mingw32) name=windows-i686; debian_package=g++-mingw-w64-i686; package_id=windows-x86 ;;
    aarch64-w64-mingw32) name=windows-arm64; debian_package=g++-mingw-w64-aarch64; package_id=windows-arm64 ;;
    *)
        printf 'build_windows.sh: OA_MINGW_TRIPLE=%s is not a target this script builds; ' "$triple" >&2
        printf 'it builds x86_64-w64-mingw32 (the default), i686-w64-mingw32 and aarch64-w64-mingw32\n' >&2
        exit 2
        ;;
esac
toolchain="$repo_dir/cmake/toolchains/$triple.cmake"
target="$triple"
if [[ "$windows_xp" == ON ]]; then
    name="$name-xp"
    target="$triple for Windows XP"
    if [[ "$triple" == i686-w64-mingw32 ]]; then package_id=windows-xp; fi
elif [[ "$windows_95" == ON ]]; then
    name="$name-95"
    target="$triple for Windows 95"
    package_id=windows-95
fi

if ! command -v "$triple-g++" >/dev/null 2>&1; then
    cat >&2 <<EOF
build_windows.sh: $triple-g++ is not installed.
  macOS:          brew install mingw-w64
  Debian/Ubuntu:  sudo apt-get install $debian_package
EOF
    exit 1
fi
if ! command -v cmake >/dev/null 2>&1; then
    printf 'build_windows.sh: CMake 3.24+ is required.\n' >&2
    exit 1
fi
# The tests run through Wine, which ctest puts in front of every test
# executable it starts.
launcher_args=()
if [[ "$run_tests" == 1 ]]; then
    if [[ "$testing" == OFF || ${#targets[@]} -gt 0 ]]; then
        printf 'build_windows.sh: --run-tests needs the whole tree with tests; drop --no-tests and --target\n' >&2
        exit 2
    fi
    if ! command -v wine >/dev/null 2>&1; then
        printf 'build_windows.sh: --run-tests needs wine on PATH (tools/test_windows.sh provides it)\n' >&2
        exit 1
    fi
    launcher_args=("-DCMAKE_TEST_LAUNCHER=$(command -v wine)")
fi
case "$source_dir" in /*) ;; *) source_dir="$PWD/$source_dir" ;; esac
case "$build_dir" in "") ;; /*) ;; *) build_dir="$PWD/$build_dir" ;; esac
if [[ -z "$build_dir" ]]; then build_dir="$source_dir/build-$name"; fi
if [[ -z "$deps" ]]; then deps="$repo_dir/local/deps/$name"; fi
case "$deps" in /*) ;; *) deps="$PWD/$deps" ;; esac

# A build tree keeps the compiler and options of its first configure, so one
# made for another target would build the wrong thing.
cache="$build_dir/CMakeCache.txt"
if [[ -f "$cache" ]]; then
    tree_toolchain="$(sed -n 's/^CMAKE_TOOLCHAIN_FILE:[A-Z]*=//p' "$cache")"
    tree_target="$(basename -- "${tree_toolchain:-no toolchain file}" .cmake)"
    case "$(sed -n 's/^OA_WINDOWS_XP:[A-Z]*=//p' "$cache" | tr '[:upper:]' '[:lower:]')" in
        1|on|yes|true|y) tree_target="$tree_target for Windows XP" ;;
    esac
    if [[ "$tree_target" != "$target" ]]; then
        printf 'build_windows.sh: %s was configured for %s, not %s; remove it or name another tree with OA_WINDOWS_BUILD_DIR\n' \
            "$build_dir" "$tree_target" "$target" >&2
        exit 2
    fi
fi
# The dependency folder records the target its libraries were built for. One
# without the record that holds libraries was made when this script built
# for x86-64 alone.
deps_record="$deps/.oa-windows-target"
deps_target="$target"
if [[ -f "$deps_record" ]]; then
    deps_target="$(<"$deps_record")"
elif [[ -d "$deps/zlib" || -d "$deps/sdl" ]]; then
    deps_target=x86_64-w64-mingw32
fi
if [[ "$deps_target" != "$target" ]]; then
    printf 'build_windows.sh: %s holds dependencies built for %s, not %s; remove it or name another folder with OA_WINDOWS_DEPS\n' \
        "$deps" "$deps_target" "$target" >&2
    exit 2
fi

# ccache, when installed, keeps compiled objects between builds (CCACHE_DIR says
# where); OA_WINDOWS_CCACHE=0 turns it off. Ninja, when installed, generates a
# new build tree; an existing tree keeps the generator it was made with.
compiler_launcher=""
if [[ "${OA_WINDOWS_CCACHE:-1}" != 0 ]] && command -v ccache >/dev/null 2>&1; then
    compiler_launcher=ccache
fi
generator_args=()
if [[ ! -f "$cache" ]] && command -v ninja >/dev/null 2>&1; then
    generator_args=(-G Ninja)
fi

bootstrap_args=(--prefix-root "$deps" --toolchain "$toolchain" --jobs "$jobs")
if [[ "$windows_xp" == ON ]]; then bootstrap_args+=(--xp); fi
if [[ "$windows_95" == ON ]]; then bootstrap_args+=(--win95); fi

printf 'Preparing Windows dependencies (%s) under %s...\n' "$target" "$deps"
mkdir -p "$deps"
printf '%s\n' "$target" >"$deps_record"
python3 "$repo_dir/tools/bootstrap_windows_deps.py" "${bootstrap_args[@]}"
python3 "$repo_dir/tools/bootstrap_text_fonts.py" --fonts-only
python3 "$repo_dir/tools/bootstrap_page_fonts.py" --deps "$repo_dir/local/deps"
# The screen-reader DLL. A Windows 95 build compiles the bridge out and
# ships no DLL, so it does not fetch AccessKit.
if [[ "$windows_95" != ON ]]; then
    python3 "$repo_dir/tools/bootstrap_accesskit.py"
fi
page_font_args=()
if [[ "$windows_95" != ON ]]; then
    page_font_args=("-DOA_FONTS_DIR=$repo_dir/local/deps/fonts")
fi

# A cross build cannot run the oa-tool it compiles. Classic is packed with
# the host build's oa-tool when one is named. An empty OA_HOST_OA_TOOL is
# passed through, so the configure leaves Classic unpacked on purpose.
host_tool_args=()
if [[ -n "${OA_HOST_OA_TOOL+x}" && -z "$OA_HOST_OA_TOOL" ]]; then
    host_tool_args=("-DOA_HOST_OA_TOOL=")
else
    host_oa_tool="${OA_HOST_OA_TOOL:-}"
    if [[ -z "$host_oa_tool" ]]; then
        for candidate in "$source_dir/build/oa-tool" "$repo_dir/build/oa-tool"; do
            if [[ -x "$candidate" && ! -d "$candidate" ]]; then
                host_oa_tool=$candidate
                break
            fi
        done
    fi
    if [[ -n "$host_oa_tool" ]]; then
        if [[ ! -x "$host_oa_tool" || -d "$host_oa_tool" ]]; then
            printf 'build_windows.sh: OA_HOST_OA_TOOL=%s is not an executable\n' "$host_oa_tool" >&2
            exit 2
        fi
        case "$host_oa_tool" in
            /*) ;;
            *) host_oa_tool="$(cd -- "$(dirname -- "$host_oa_tool")" && pwd)/$(basename -- "$host_oa_tool")" ;;
        esac
        host_tool_args=("-DOA_HOST_OA_TOOL=$host_oa_tool")
        printf 'Packing Classic with the host oa-tool %s\n' "$host_oa_tool"
    fi
fi

# The 32-bit packages keep the low-memory build, even if the dependency
# folder or an earlier configure supplied a shader compiler.
shader_compiler=ON
if [[ "$triple" == i686-w64-mingw32 ]]; then shader_compiler=OFF; fi

printf 'Configuring %s (%s, %s)...\n' "$build_dir" "$target" "$build_type"
cmake -S "$source_dir" -B "$build_dir" ${generator_args[@]+"${generator_args[@]}"} -DCMAKE_TOOLCHAIN_FILE="$toolchain" \
    "-DCMAKE_C_COMPILER_LAUNCHER=$compiler_launcher" "-DCMAKE_CXX_COMPILER_LAUNCHER=$compiler_launcher" \
    "-DCMAKE_BUILD_TYPE=$build_type" "-DOA_WINDOWS_DEPS=$deps" "-DOA_WINDOWS_XP=$windows_xp" \
    "-DOA_WINDOWS_95=$windows_95" "-DOA_SHADER_COMPILER=$shader_compiler" \
    -DOA_BUILD_PLATFORM=ON -DOA_BUILD_INTRO_PLAYER=ON "-DBUILD_TESTING=$testing" \
    ${page_font_args[@]+"${page_font_args[@]}"} \
    ${host_tool_args[@]+"${host_tool_args[@]}"} \
    ${launcher_args[@]+"${launcher_args[@]}"}

if [[ ${#targets[@]} -gt 0 ]]; then
    for build_target in "${targets[@]}"; do
        cmake --build "$build_dir" --target "$build_target" --parallel "$jobs"
    done
    count="$(find "$build_dir" -name '*.exe' | wc -l | tr -d ' ')"
    printf 'Windows cross-build complete (%s): %s executables under %s\n' "$target" "$count" "$build_dir"
    # A named target must not zip or start an executable left by an earlier
    # whole-tree build under this commit's package name.
    exit 0
fi
cmake --build "$build_dir" --parallel "$jobs"

count="$(find "$build_dir" -name '*.exe' | wc -l | tr -d ' ')"
printf 'Windows cross-build complete (%s): %s executables under %s\n' "$target" "$count" "$build_dir"
if [[ -f "$build_dir/open-annihilation.exe" ]]; then
    printf 'open-annihilation.exe: %s\n' "$build_dir/open-annihilation.exe"
else
    printf 'open-annihilation.exe was not built; see the build output above.\n'
fi

# The package is the game, the notices and the programs built beside it.
# shellcheck source=../platforms/package-identity.sh
source "$repo_dir/platforms/package-identity.sh"
if [[ -f "$build_dir/open-annihilation.exe" ]]; then
    project_version="$(sed -n 's/^project(open_annihilation VERSION \([0-9.]*\).*/\1/p' "$repo_dir/CMakeLists.txt")"
    package="$(oa_package_folder_name "$repo_dir" "$project_version" "$package_id")"
    package_dir="$build_dir/package/$package"
    rm -rf "$package_dir" "$build_dir/package/$package.zip"
    mkdir -p "$package_dir"
    cp -p "$build_dir/open-annihilation.exe" "$package_dir/"
    for extra in oa-intro.exe oa-tool.exe oa-update.exe accesskit.dll; do
        [[ -f "$build_dir/$extra" ]] && cp -p "$build_dir/$extra" "$package_dir/"
    done
    cp -p "$repo_dir/LICENSE" "$repo_dir/ATTRIBUTIONS.md" "$package_dir/"
    cp -R "$repo_dir/licenses" "$package_dir/licenses"
    python3 - "$build_dir/package" "$package" <<'PY'
import sys
import zipfile
from pathlib import Path
root = Path(sys.argv[1])
name = sys.argv[2]
with zipfile.ZipFile(root / f"{name}.zip", "w", compression=zipfile.ZIP_DEFLATED) as archive:
    for path in sorted((root / name).rglob("*")):
        if path.is_file():
            archive.write(path, path.relative_to(root).as_posix())
PY
    printf 'package name: %s\n' "$package"
    printf 'package: %s\n' "$build_dir/package/$package.zip"
fi

if [[ -n "$game_dir" || -n "$kingdoms_game_dir" ]]; then
    exe="$build_dir/open-annihilation.exe"
    [[ -f "$exe" ]] || { printf 'build_windows.sh: no open-annihilation.exe to start\n' >&2; exit 1; }
    if ! command -v wine >/dev/null 2>&1; then
        printf 'build_windows.sh: wine is not on PATH, so %s was not started\n' "$package_id" >&2
        exit 1
    fi
    case "$game_dir" in /*|"") ;; *) game_dir="$PWD/$game_dir" ;; esac
    case "$kingdoms_game_dir" in /*|"") ;; *) kingdoms_game_dir="$PWD/$kingdoms_game_dir" ;; esac
    wine_bin="$(command -v wine)"
    if [[ -n "$game_dir" ]]; then
        oa_start_one_game "$package_id" \
            "$build_dir/package/start-totala.log" totala "$game_dir" -- \
            "$wine_bin" "$exe"
    fi
    if [[ -n "$kingdoms_game_dir" ]]; then
        oa_start_one_game "$package_id" \
            "$build_dir/package/start-kingdoms.log" kingdoms "$kingdoms_game_dir" -- \
            "$wine_bin" "$exe"
    fi
fi

if [[ "$run_tests" == 1 ]]; then
    # The scripted checks start the executables they drive through the same
    # runner, which ctest's launcher does not reach.
    OA_TEST_RUNNER="$(command -v wine)"
    export OA_TEST_RUNNER
    printf 'Running the Windows tests under %s...\n' "$(wine --version 2>/dev/null || echo wine)"
    ctest_args=()
    if [[ -n "${OA_WINDOWS_CTEST_ARGS:-}" ]]; then
        read -r -a ctest_args <<<"$OA_WINDOWS_CTEST_ARGS"
    fi
    ctest --test-dir "$build_dir" --output-on-failure --parallel "$jobs" \
        ${ctest_args[@]+"${ctest_args[@]}"}
fi
