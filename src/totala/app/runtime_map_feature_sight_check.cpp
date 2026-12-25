// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// --check-map-feature-sight: a skirmish on Slated Fate under a profile with
// ui.map-features-ignore-los on at its default owner, true line of sight and
// no mapping. Each dragon's tooth the map placed that the fog hides out of
// sight must be drawn with the hack on and hidden with it off, while the
// match runs.
#include "oa/app/runtime.hpp"

#include "engine_settings_state.hpp"

#include "oa/core/map_plot.h"
#include "oa/data/mod_profile.hpp"
#include "oa/present/world_renderer/world_fog.hpp"
#include "oa/sim/feature_runtime.hpp"
#include "oa/ui/console/game_fields.hpp"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace oa::app {

namespace {

/// Exit code of a check that skipped, which ctest reports as skipped.
constexpr int skipped_code = 77;

/// The map: its lines of dragon's teeth hide under the gray fog.
constexpr std::string_view kMapName = "Slated Fate";

[[noreturn]] void fail(const std::string& what) {
    throw std::runtime_error("map feature sight check: " + what);
}

void require(bool condition, const std::string& what) {
    if (!condition)
        fail(what);
}

} // namespace

int Runtime::check_map_feature_sight() {
    namespace mod_profile = oa::data::mod_profile;
    namespace visibility = oa::ui::console::visibility_flag;
    namespace wr = oa::present::world_renderer;
    if (sdl_.renderer == nullptr || sdl_.window == nullptr)
        fail("needs the SDL renderer");
    const auto& rule = ui_rules().map_features_ignore_los;
    require(
        rule.enabled && rule.feature_owner == wr::sight_free_feature_owner,
        "needs a profile with ui.map-features-ignore-los on at owner 11"
    );
    // The profile the rules are read from, and the same profile with the
    // hack off.
    auto& profile_slot = engine_settings_ && engine_settings_->layered ? engine_settings_->latest
                                                                       : options_.mod_profile;
    require(profile_slot != nullptr, "plays no profile");
    const std::shared_ptr<const mod_profile::ModProfile> played = profile_slot;
    auto hack_off = std::make_shared<mod_profile::ModProfile>(*played);
    hack_off->ui.map_features_ignore_los.enabled = false;

    struct ProfileHold {
        std::shared_ptr<const mod_profile::ModProfile>& slot;
        std::shared_ptr<const mod_profile::ModProfile> kept;

        ~ProfileHold() { slot = kept; }
    } hold{profile_slot, played};

    exercise_click(menu::resource_name(menu::Button::single_player));
    exercise_click(entry::resource_name(entry::Button::skirmish));
    skirmish_settings_.map_name = std::string(kMapName);
    if (select_map(kMapName) == 0) {
        std::cout << "map feature sight check: skipped, the game has no " << kMapName << '\n';
        return skipped_code;
    }
    state_.player_count = 2;
    exercise_click(skirmish::resource_name(skirmish::Button::start));
    require(screen_ == Screen::match && match_, "the skirmish on Slated Fate did not start");
    apply_output_mode();
    // A few ticks, so that the match's plots and sight are its own.
    for (int tick = 0; tick < 4; ++tick)
        idle_tick();

    // True line of sight and no mapping: ground out of sight is greyed.
    auto& flags = match_->state().game.visibility_flags;
    flags = static_cast<uint8_t>(
        (flags & ~(visibility::mapping | visibility::line_of_sight)) | visibility::line_of_sight
    );
    reset_sight_presentation();

    const auto& spatial = match_->spatial();
    const auto plot_owner = [&](int32_t cell_x, int32_t cell_z) -> int {
        if (cell_x < 0 || cell_z < 0 || spatial.terrain_width == 0)
            return -1;
        const auto plot = static_cast<std::size_t>(cell_z) * spatial.terrain_width +
                          static_cast<std::size_t>(cell_x);
        if (plot >= spatial.map_plots.size())
            return -1;
        return static_cast<int>(
            (spatial.map_plots[plot].flags & OA_PLOT_FLAG_PLAYER_FEATURE_MASK) >>
            oa::sim::feature_runtime::plot_player_shift
        );
    };

    // Every feature the fog hides with the hack off whose plot keeps the
    // map's owner slot: the map's features out of sight.
    int map_features = 0;
    int drawn_with_hack = 0;
    const auto weigh = [&](uint16_t feature_index, int32_t cell_x, int32_t cell_z) {
        profile_slot = hack_off;
        const bool hidden_off = feature_hidden_by_fog(feature_index, cell_x, cell_z);
        profile_slot = played;
        const bool hidden_on = feature_hidden_by_fog(feature_index, cell_x, cell_z);
        if (!hidden_off) {
            // A feature drawn without the hack stays drawn with it.
            require(
                !hidden_on,
                "a feature drawn with the hack off is hidden with it on at cell " +
                    std::to_string(cell_x) + "," + std::to_string(cell_z)
            );
            return;
        }
        if (plot_owner(cell_x, cell_z) != wr::map_feature_owner)
            return;
        ++map_features;
        if (!hidden_on)
            ++drawn_with_hack;
    };
    for (const auto& feature : match_features_)
        weigh(feature.feature_index, feature.cell_x, feature.cell_z);
    for (const auto& feature : match_gaf_features_)
        weigh(feature.feature_index, feature.cell_x, feature.cell_z);

    std::cout << "map feature sight check: " << kMapName << ", " << map_features
              << " map features hidden out of sight with the hack off, " << drawn_with_hack
              << " of them drawn with it on\n";
    require(map_features > 0, "no feature the map placed is hidden out of sight");
    require(
        drawn_with_hack == map_features,
        std::to_string(map_features - drawn_with_hack) +
            " map features stay hidden out of sight with the hack on"
    );
    return 0;
}

} // namespace oa::app
