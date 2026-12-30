// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "campaign_restore.hpp"
#include "oa/data/saves/session.hpp"
#include "oa/kingdoms/platform/mission_settings.hpp"

#include <stdexcept>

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

    void players(Bank& bank) {
        if (!data::persist::saved_players_fit(bank))
            throw std::runtime_error("a player's seat, logo or team is out of range");
        data::persist::save_read_player_scores(game, bank, match.scores);
    }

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

void take_saved_rules(Bank& bank, KingdomsMatchSettings& settings) {
    using namespace oa::data::save_bank;
    constexpr int32_t skirmish = 2;
    if (bank_open_account(&bank, "Summary")) {
        if (bank_has_field(&bank, "maxunits"))
            platform::platform_favoriteunitsperplayer_near(
                settings, bank_get_int(&bank, "maxunits", 0)
            );
        if (bank_get_int(&bank, "Gametype", 0) == skirmish) {
            settings.monarch_death = bank_get_int(&bank, "CommanderDeath", 1);
            settings.random_start_locations = bank_get_int(&bank, "Location", 1) == 1;
            settings.mapping_on = bank_get_int(&bank, "Mapping", 1) == 1;
            settings.los_on = bank_get_int(&bank, "LineOfSight", 1) == 1;
        }
    }
    settings.crusades_balance =
        bank_open_account(&bank, "UnitBalance") && bank_has_field(&bank, "V3Units");
}

uint32_t campaign_load_session_state(Bank& bank, SessionRestore& match) {
    Sections sections{match, match.events.objects.game};
    oa::data::saves::restore_session(bank, sections);
    return 1;
}

} // namespace oa::kingdoms::app
