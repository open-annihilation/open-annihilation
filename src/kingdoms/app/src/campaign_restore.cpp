// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "campaign_restore.hpp"
#include "oa/data/saves/session.hpp"
#include "oa/kingdoms/platform/mission_settings.hpp"

namespace oa::kingdoms::app {
namespace {
using oa::data::save_bank::Bank;

/// The Kingdoms readers use one open bank and the same live map throughout.
struct Sections {
    SessionRestore& match;
    KingdomsGame& game;

    void unit_limit(int32_t saved) {
        platform::platform_favoriteunitsperplayer_near(match.settings, saved);
    }

    void players(Bank& bank) { data::persist::save_read_player_scores(game, bank, match.scores); }

    void camera(Bank& bank) { present::view::render_load_camera_presets(game, bank, match.view); }

    void features(Bank& bank) {
        sim::features::net_describe_feature_counts(bank, match.events, match.definitions);
    }

    void plots(Bank& bank) {
        sim::map::map_load_plot_nibbles(
            game, match.events.objects.plots, match.packed_plots, &bank
        );
    }

    void mapping(Bank& bank) { data::persist::save_read_terrain_mapping(game, bank, match.sight); }

    void units(Bank& bank) { data::persist::save_read_units(bank, match.units); }

    void conditions(Bank& bank) {
        sim::scenario::mission_end::sim_load_end_lists(
            match.end, match.mission, bank, match.conditions
        );
    }
};
} // namespace

uint32_t campaign_load_session_state(Bank& bank, SessionRestore& match) {
    Sections sections{match, match.events.objects.game};
    oa::data::saves::restore_session(bank, sections);
    if (match.generator && match.runtime_seed && match.impact_seed && match.shot_count) {
        match.restored_clock = data::persist::save_read_resume_state(
            bank,
            match.events.objects.game,
            *match.generator,
            *match.runtime_seed,
            *match.impact_seed,
            match.live_units,
            match.live_pools,
            match.live_shots,
            *match.shot_count,
            &match.resume_refused
        );
    }
    return 1;
}

} // namespace oa::kingdoms::app
