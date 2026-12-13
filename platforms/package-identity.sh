#!/usr/bin/env bash
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# One executable starts either game, with --game totala or --game kingdoms.
# A package built from a commit that is not tagged with its version takes
# the commit's name in its file name, so a later build of the same version
# is a different file and a download cache cannot serve the earlier one.
# A tagged commit whose tree is clean keeps the stable name
# open-annihilation-vX.Y.Z-<platform>. A tagged commit with uncommitted
# changes still takes the commit and -dirty, so that build never uses the
# release's file name.
#
# Source this file. A start this helper runs prints "developer start". The
# suite's headless cases of similar names start Total Annihilation only.

# Prints the package folder name (no .zip). VERSION may start with v.
# PLATFORM is the package id: macos-universal, windows-x64, linux-arm64, ...
oa_package_folder_name() {
    local repo="$1" version="$2" platform="$3" rev="" dirty=""
    version="v${version#v}"
    if [[ -n "$(git -C "$repo" status --porcelain 2>/dev/null)" ]]; then
        dirty=1
    fi
    if [[ -n "$dirty" ]] || ! git -C "$repo" tag --points-at HEAD 2>/dev/null | grep -qxF -- "$version"; then
        rev="$(git -C "$repo" rev-parse --short=12 HEAD)"
        if [[ -n "$dirty" ]]; then
            rev="${rev}-dirty"
        fi
    fi
    if [[ -n "$rev" ]]; then
        printf 'open-annihilation-%s-%s-%s\n' "$version" "$rev" "$platform"
    else
        printf 'open-annihilation-%s-%s\n' "$version" "$platform"
    fi
}

# A Windows program sees the host's files under Z:.
oa_windows_guest_path() {
    local path="$1"
    case "$path" in
        [A-Za-z]:*) printf '%s\n' "$path" ;;
        /*) printf 'Z:%s\n' "$(printf '%s' "$path" | sed 's#/#\\#g')" ;;
        *) printf '%s\n' "$path" ;;
    esac
}

# Runs the packaged executable headless into one game and prints
# "developer start LABEL --game GAME: PASS" or fails. LABEL says which copy
# was started. It is not a suite case. Arguments after the game directory
# are the command that starts the executable, without the game's own arguments.
#   oa_start_one_game LABEL LOG GAME DIR -- COMMAND...
oa_start_one_game() {
    local case_name="$1" log="$2" game="$3" dir="$4"
    shift 4
    [[ "${1:-}" == -- ]] || {
        printf 'oa_start_one_game: expected -- before the command\n' >&2
        return 2
    }
    shift
    local pref="${log}.conf"
    local guest_dir="$dir"
    local guest_pref="$pref"
    rm -f "$pref" "$log"
    local runner="${1:-}"
    case "$runner" in
        wine | */wine | wine64 | */wine64)
            guest_dir="$(oa_windows_guest_path "$dir")"
            guest_pref="$(oa_windows_guest_path "$pref")"
            ;;
    esac
    local -a game_args
    if [[ "$game" == kingdoms ]]; then
        # Kingdoms accepts only these options besides --game.
        game_args=(--game kingdoms --game-dir "$guest_dir" --skip-intro --mute --preferences-file "$guest_pref")
    elif [[ "$game" == totala ]]; then
        game_args=(--game totala --game-dir "$guest_dir" --skip-intro --mute --headless-check --frames 60
            --preferences-file "$guest_pref")
    else
        printf 'oa_start_one_game: unknown game %s\n' "$game" >&2
        return 2
    fi
    if ! env SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
        "$@" "${game_args[@]}" >"$log" 2>&1; then
        cat "$log" >&2
        printf 'developer start %s --game %s: FAIL\n' "$case_name" "$game" >&2
        return 1
    fi
    if [[ "$game" == kingdoms ]]; then
        if ! grep -q 'Archives mounted:' "$log" || ! grep -q 'The intro is not played.' "$log"; then
            cat "$log" >&2
            printf 'developer start %s --game %s: FAIL\n' "$case_name" "$game" >&2
            return 1
        fi
    else
        local checks
        checks="$(grep -c 'native check:' "$log" || true)"
        if [[ "$checks" -lt 3 ]]; then
            cat "$log" >&2
            printf 'developer start %s --game %s: FAIL\n' "$case_name" "$game" >&2
            return 1
        fi
    fi
    printf 'developer start %s --game %s: PASS\n' "$case_name" "$game"
}
