// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "campaign_save.hpp"

#include "oa/data/saves/save_profile.hpp"

#include "oa/data/mission_bind.hpp"
#include "oa/data/saves/save_mutators.hpp"
#include "oa/data/saves/session.hpp"
#include "oa/kingdoms/present/view/camera.hpp"

#include <stdexcept>

namespace oa::kingdoms::app {
namespace {
using oa::data::save_bank::Bank;
namespace bind = oa::data::mission_bind;
namespace persist = data::persist;

/// The Kingdoms rules and accounts written by the common saved-game writer.
struct Writer {
    SessionSave& match;
    const KingdomsGame& game;

    bool in_match() const { return game.match_phase == 3; }

    const char* build_date() const { return match.text(match.context, game.build_date); }

    const char* build_time() const { return match.text(match.context, game.build_time); }

    int32_t unit_limit() const { return match.settings.unit_modulus; }

    const char* campaign_name() const { return bind::campaign_name_if_loaded(&match.mission); }

    void advance() {
        if (!match.advance)
            persist::not_implemented("defs_load_next_mission");
        match.advance(match.context, match.mission);
    }

    const char* mission_name() const { return bind::mission_name(&match.mission); }

    int32_t player_count() const { return game.player_count; }

    int32_t game_type() const { return bind::campaign_kind(&match.mission.header); }

    int32_t tick() const { return static_cast<int32_t>(game.sim_tick); }

    uint8_t player_side(const KingdomsPlayer& player) const {
        const auto& scores = match.scores;
        if (!scores.info)
            persist::not_implemented("score_info");
        return scores.info(scores.context, player.player_info).side;
    }

    void side(Bank& bank) const {
        if (game.local_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
            persist::not_implemented("saved local seat");
        const auto index = player_side(game.players[game.local_seat]);
        if (index >= OA_KINGDOMS_SIDE_SLOT_COUNT)
            persist::not_implemented("score_side");
        bank_set_text(&bank, "Side", game.sides[index].name);
    }

    void rules(Bank& bank) const {
        if (game_type() == 2) {
            const auto& settings = match.settings;
            oa::data::saves::write_skirmish_rules(
                bank,
                settings.monarch_death,
                settings.random_start_locations,
                settings.mapping_on,
                settings.los_on
            );
        }
    }

    void between_missions(Bank& bank) const {
        bank_set_int(&bank, "Victory", (game.link_flags & OA_KINGDOMS_LINK_CLEARED) != 0);
    }

    void radar(Bank& bank) {
        auto* widget = ui::hud::render_effect_singleton(match.radar);
        if (!widget || !match.capture)
            persist::not_implemented("capture radar image");
        uint32_t width{}, height{};
        auto pixels = match.capture(match.context, *widget, width, height);
        if (!pixels)
            persist::not_implemented("radar image");
        constexpr uint32_t pixel_bytes = 2;
        const oa::data::save_bank::ImageRows image{
            width, height, width * pixel_bytes, pixels.get()
        };
        save_write_image_rows(&image, &bank, pixel_bytes);
    }

    void camera(Bank& bank) const { present::view::render_save_camera_presets(game, bank); }

    void players(Bank& bank) const { persist::save_write_player_scores(game, bank, match.scores); }

    void units(Bank& bank) const {
        persist::save_write_units(bank, game, match.units, match.unit_hooks);
    }

    void mapping(Bank& bank) const { persist::save_write_terrain_mapping(game, bank, match.sight); }

    void features(Bank& bank) const {
        sim::features::net_list_feature_types(bank, match.terrain, match.names);
    }

    void plots(Bank& bank) const {
        sim::map::map_save_plot_nibbles(game, match.terrain.plots, match.packed_plots, &bank);
    }

    void conditions(Bank& bank) {
        sim::scenario::mission_end::sim_save_end_lists(
            match.end, match.mission.header, bank, match.conditions
        );
        using Kind = sim::scenario::MapScriptKind;
        if (match.script.kind == Kind::none)
            persist::not_implemented("saved map controller");
        if (match.script.kind == Kind::cob)
            sim::scenario::map_script::sim_save_map_script(
                match.script.holder, &bank, match.script_hooks
            );
    }

    /// Writes the state of the mod's rules, one blob a table, when they keep any.
    void write_rule_state(Bank& bank) const {
        if (match.rule_state == nullptr || match.rule_state->count == 0 || match.mod == nullptr)
            return;
        std::vector<oa::data::saves::SavedRuleState> tables;
        for (const auto& table : std::span(match.rule_state->tables).first(match.rule_state->count))
            tables.push_back({table.name, table.bytes(table.context)});
        const oa::data::saves::SavedProfile profile{
            .id = match.mod->id, .version = match.mod->version, .sim_hash = match.mod->profile
        };
        if (!oa::data::saves::save_write_profile(&bank, profile, tables))
            throw std::runtime_error("the state of the mod's rules cannot be saved");
    }

    void finish(Bank& bank) const {
        if (!in_match())
            return;
        if (match.unit_balance) {
            bank_open_account(&bank, "UnitBalance");
            bank_set_int(&bank, "V3Units", 1);
        }
        if (game_type() == 2) {
            for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
                const auto& player = game.players[seat];
                if (player.status && player_side(player) == 7) {
                    bank_open_account(&bank, "CreonUnits");
                    bank_set_int(&bank, "CreonUnits", 1);
                    break;
                }
            }
        }
        if (match.mutator_loadout != nullptr && match.mutator_loadout[0] != '\0') {
            if (!oa::data::saves::save_write_mutators(&bank, match.mutator_loadout))
                throw std::runtime_error("the mutators' account cannot be saved");
        }
        if (match.mod != nullptr && !oa::data::saves::save_write_mod(&bank, *match.mod))
            throw std::runtime_error("the mod's account cannot be saved");
        write_rule_state(bank);
    }
};
} // namespace

bool sim_write_scenario_summary(
    SessionSave& match,
    const char* path,
    const char* description,
    int32_t id,
    const oa::data::save_bank::FileSink& files
) {
    if (!match.text)
        persist::not_implemented("match build text");
    Writer writer{match, match.terrain.game};
    return oa::data::saves::write_session(
        writer, path, description, id, &files, persist::savegame_description, persist::bank_layout
    );
}
} // namespace oa::kingdoms::app
