// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The performance statistics over a battle: the shell's panel
// (oa/app/shell/frame_stats_panel.hpp) in the battlefield's top right corner,
// with this game's frames, ticks, units, scripts, renderer and model
// textures. Settings and the console's stats command show and hide it.
#pragma once

#include "oa/app/shell/frame_pacing.hpp"
#include "oa/app/shell/frame_stats_panel.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/game_switch/game_switch.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace oa::platform::text_font {
class FontStack;
}

namespace oa::kingdoms::app {

class Window;
struct LiveBattle;

namespace match_calls {
struct Setup;
}

/// The performance statistics of one run, kept from battle to battle.
struct BattleFrameStats {
    /// Starts with nothing measured and nothing shown.
    ///
    /// @param run_services the run's, which store that the panel shows and outlive it
    explicit BattleFrameStats(const oa::ui::game_switch::GameServices& run_services);
    /// Releases the fonts.
    ~BattleFrameStats();
    BattleFrameStats(const BattleFrameStats&) = delete;
    BattleFrameStats& operator=(const BattleFrameStats&) = delete;

    const oa::ui::game_switch::GameServices& services; ///< the run's

    bool shown{};         ///< the panel is over the battle
    bool settings_read{}; ///< the stored settings have been read for this run
    /// The window the battle is shown in; null in a run without one.
    const Window* window_shown{};
    std::string mod_name{};    ///< the played mod's name; empty without one
    std::string mod_version{}; ///< its version; empty for none

    oa::app::frame_pacing::FrameStatsWindow window{};      ///< the measured seconds
    oa::app::frame_stats_panel::FrameStatsCensus census{}; ///< what was counted last
    /// Where the last frame drew the panel; empty when it drew none.
    std::optional<oa::app::frame_stats_panel::DrawnPanel> place{};
    /// The renderer the last battle frame was drawn with.
    oa::ui::engine_settings::Renderer drawn{oa::ui::engine_settings::Renderer::software};
    std::string driver{};  ///< SDL's name for the window's render driver
    std::string adapter{}; ///< the adapter's name; empty where none was read
    /// A line for the run's report on where the panel went; the caller takes it.
    std::string news{};
    /// The fonts the panel is written in, opened when it is first shown.
    std::unique_ptr<oa::platform::text_font::FontStack> fonts{};

    uint64_t frame_began_ns{}; ///< when the battle frame under way began; 0 between battles
    uint64_t tick_began_ns{};  ///< when the tick under way began; 0 between ticks
    uint64_t frame_ticks_ns{}; ///< how long the frame's ticks took so far
    uint64_t drew_ns{};        ///< how long the last frame took to draw (note_stats_draw)
    uint64_t presented_ns{};   ///< how long the last frame took to present, its wait left out
};

/// Takes the settings in effect: whether the panel shows and the span of its graph.
///
/// @param[in,out] stats the run's statistics
/// @param settings the settings
void apply_stats_settings(
    BattleFrameStats& stats, const oa::ui::engine_settings::EngineSettings& settings
);

/// Begins a battle frame: ends the measured second when it is over and notes
/// how long the frame before took.
///
/// @param[in,out] stats the run's statistics
/// @param window the window the frame is for; null without one
void begin_stats_frame(BattleFrameStats& stats, const Window* window);

/// Notes how long a battle's step took to draw, its ticks left out.
///
/// @param[in,out] stats the run's statistics
/// @param step_began_ns when the step began, on frame_pacing::steady_now_ns
void note_stats_draw(BattleFrameStats& stats, uint64_t step_began_ns);

/// Notes how long a battle frame took to present and its whole work, the
/// window's wait for the frame to be due left out of both.
///
/// @param[in,out] stats the run's statistics
/// @param present_began_ns when presenting began, on frame_pacing::steady_now_ns
/// @param waited_ns how long the window waited within it
void note_stats_present(BattleFrameStats& stats, uint64_t present_began_ns, uint64_t waited_ns);

/// Stops measuring until the next battle frame, so that a menu's time is no frame's.
///
/// @param[in,out] stats the run's statistics
void rest_stats(BattleFrameStats& stats) noexcept;

/// Gives a battle the run's statistics, which its ticks are timed for and its
/// picture shows.
///
/// @param[in,out] battle the battle
/// @param stats the statistics, which outlive it
void set_battle_frame_stats(LiveBattle& battle, BattleFrameStats& stats);

/// Begins timing a tick of the match.
///
/// @param stats the run's statistics; null times nothing
void begin_stats_tick(BattleFrameStats* stats);

/// Ends timing a tick of the match.
///
/// @param stats the run's statistics; null times nothing
void end_stats_tick(BattleFrameStats* stats);

namespace match_calls {

/// Draws the panel over the battle's picture while it is shown, and notes
/// where it went.
///
/// @param[in,out] state the match, whose frame is drawn into
/// @param kept_rows rows at the top of the battlefield the game's own meters
///     and leader board take, which the panel stays below
void draw_frame_stats(Setup& state, int32_t kept_rows);

/// Shows or hides the panel from the console: a bare stats toggles it and
/// stores the choice as Settings does; stats 1 and stats 0 show and hide it
/// for this run.
///
/// @param[in,out] state the match
/// @param asked 1 shows, 0 hides, and a negative number toggles
void toggle_frame_stats(Setup& state, int32_t asked);

/// Lets a player type the console's stats command, which the original lists
/// for developers alone: outside its developer mode the word shows and hides
/// the performance statistics, and inside it stays the original's switch for
/// the unit statistics.
///
/// @param[in,out] state the match, its commands registered
void bind_stats_command(Setup& state);

} // namespace match_calls

} // namespace oa::kingdoms::app
