// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The frame bench's files (tools/bench) the classic and idle scenes play,
// built into the game (cmake/OaEmbedText.cmake), so that a game without the
// source tree plays them as tools/bench/run.sh does.
#pragma once

#include <string_view>

namespace oa::app::benchmark_suite {

/// Returns tools/bench/battle.stage: the 550-unit battle on Lava Highground.
///
/// @return the file's text
[[nodiscard]] std::string_view classic_battle_stage() noexcept;

/// Returns tools/bench/idle.stage: the same match with nothing added.
///
/// @return the file's text
[[nodiscard]] std::string_view classic_idle_stage() noexcept;

/// Returns tools/bench/low-across.bench: the still view low across the battle.
///
/// @return the file's text
[[nodiscard]] std::string_view classic_low_across_view() noexcept;

/// Returns tools/bench/turning.bench: that view turning 6 degrees a second.
///
/// @return the file's text
[[nodiscard]] std::string_view classic_turning_view() noexcept;

/// Returns tools/bench/idle.bench: the low view over the idle match.
///
/// @return the file's text
[[nodiscard]] std::string_view classic_idle_view() noexcept;

/// Returns tools/bench/preferences.conf: the preferences the frame bench's
/// runs start from.
///
/// @return the file's text
[[nodiscard]] std::string_view classic_preferences() noexcept;

} // namespace oa::app::benchmark_suite
