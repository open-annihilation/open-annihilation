// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Saving and resuming a battle: reading a saved chapter or skirmish back, and
// writing the running match.

#include "match_setup.hpp"

#include "oa/data/saves/save_profile.hpp"

#include "campaign.hpp"
#include "campaign_restore.hpp"
#include "campaign_save.hpp"
#include "skirmish.hpp"
#include "terrain.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/text.hpp"
#include "oa/data/save_bank/bank.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/data/defs_features.hpp"
#include "oa/kingdoms/data/persist/match_sections.hpp"
#include "oa/kingdoms/data/persist/sight_grid.hpp"
#include "oa/kingdoms/netgame/lobby/roster.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/core/remote.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/features/archive.hpp"
#include "oa/kingdoms/sim/orders/squad_slots.hpp"
#include "oa/kingdoms/ui/hud/radar_blips.hpp"
#include "oa/kingdoms/ui/hud/radar_preview.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

namespace {

/// Storage shared by the campaign reader and writer.
data::persist::SightGridStorage saved_sight(Setup& state) {
    const auto grid = std::span(state.sight_words);
    return {state.game.sight_grid, {reinterpret_cast<uint8_t*>(grid.data()), grid.size_bytes()}};
}

data::persist::PlayerScoreHooks chapter_scores(Setup& state) {
    return {
        .context = &state,
        .info = [](void* owner, oa_ref32 ref) -> KingdomsPlayerInfo& {
            return *player_info(owner, ref);
        },
        .pool = [](void* owner, oa_ref32 ref) -> KingdomsPlayerPool& {
            return match(owner).pools.at(ref - 1);
        },
        .mission_kind = state.hooks.session_kind,
        .set_team =
            [](void* owner, KingdomsPlayer& player, uint8_t team) {
                auto& active = match(owner);
                auto& info = *player_info(owner, player.player_info);
                sim::core::phases::info_alliance_mark(info).mark = team;
                sim::core::remote::sim_rebuild_alliance_rows(active.game, active.load.allies);
            },
        .team = [](void* owner, const KingdomsPlayer& player) -> uint8_t {
            auto& info = *player_info(owner, player.player_info);
            return sim::core::phases::info_alliance_mark(info).mark;
        }
    };
}

/// True when the bank already names a Resume account.
/// Opening a missing name would create it, so only stored names are compared.
bool save_carries_resume(const oa::data::save_bank::Bank& bank) {
    const auto* table = bank.accounts;
    if (table == nullptr)
        return false;
    for (int32_t i = 0; i < table->count; ++i) {
        if (oa::base::text::iequals(table->items[i].name, "resume"))
            return true;
    }
    return false;
}

/// True when every seat has a player this game saves, every unit has a slot, a
/// seat and a squad in the match, and the orders of all of them fit its store.
bool saved_units_fit(oa::data::save_bank::Bank& bank) {
    namespace sb = oa::data::save_bank;
    using oa::base::bytes::load_le16;
    using oa::base::bytes::load_le32;
    KingdomsMatchSettings rules{};
    rules.unit_modulus = OA_KINGDOMS_RELEASED_UNIT_MODULUS_MAX;
    take_saved_rules(bank, rules);
    const auto seats = saved_seat_modes(bank);
    // A battle played alone has the player, computers and empty seats.
    if (std::ranges::any_of(seats, [](int32_t mode) {
            return mode < 0 || mode > sim::core::tick::seat_mode_remote;
        }))
        return false;
    if (!sb::bank_open_account(&bank, "Players"))
        return false;
    const int32_t local = sb::bank_get_int(&bank, "Human Player", OA_KINGDOMS_PLAYER_COUNT);
    if (local < 0 || local >= OA_KINGDOMS_PLAYER_COUNT || !seats[static_cast<std::size_t>(local)])
        return false;
    if (!sb::bank_open_account(&bank, "Units"))
        return true;
    const auto slots = pool_slots(rules.unit_modulus);
    const int32_t count = sb::bank_get_int(&bank, "Number of Units", 0);
    if (count > 0 && static_cast<std::size_t>(count) >= slots)
        return false;
    uint64_t orders = 0;
    for (const int32_t index : data::persist::saved_unit_ids(bank)) {
        if (!sb::bank_open_blob_id(&bank, index))
            continue;
        data::persist::SavedUnit unit{};
        // An older, shorter record is not restored.
        if (sb::bank_blob_read(&bank, &unit, sizeof unit) != sizeof unit)
            continue;
        orders += load_le32(unit.order_count);
        if (unit.seat >= seats.size() || !seats[unit.seat] || load_le16(unit.slot) >= slots ||
            static_cast<int32_t>(load_le32(unit.squad_index)) >= sim::orders::seat_squad_slots)
            return false;
    }
    // The first order record is never used.
    return orders < order_slots(rules.unit_modulus);
}

/// Gives the match's rules back what a save kept for them. A save without a table leaves it as
/// the match started it.
void restore_rule_state(Setup& state, oa::data::save_bank::Bank& bank) {
    start_rule_state(state);
    if (state.rule_state.count == 0 || !oa::data::saves::save_read_profile(&bank))
        return;
    for (const auto& table : std::span(state.rule_state.tables).first(state.rule_state.count)) {
        const auto bytes = oa::data::saves::save_read_rule_state(&bank, table.name);
        if (bytes && !table.restore(table.context, *bytes))
            throw std::runtime_error("a table of the mod's rules has another size");
    }
}

void restore_chapter(void* owner, oa_ref32 ref) {
    auto& state = match(owner);
    auto& bank = chapter_bank(owner, ref);
    // Resume holds words an earlier engine build wrote. A file that still
    // carries that account is refused before any of its sections are applied.
    if (save_carries_resume(bank)) {
        state.load_failure = damaged_save;
        return;
    }
    // Feature names may include definitions first encountered after map loading.
    std::vector<sim::features::SavedFeatureName> names(features::feature_table_limit);
    std::vector<uint16_t> indices(names.size());
    uint8_t progress = state.game.plot_load_percent;
    sim::features::FeatureRestore terrain{
        state.features,
        progress,
        names,
        indices,
        state.wreck_queue,
        state.load.wreck,
        [](void* context) {
            auto& active = match(static_cast<MapFeatures*>(context)->objects.hooks.context);
            active.load.services.open_features(&active);
        },
        [](void* context) {
            auto& active = match(static_cast<MapFeatures*>(context)->objects.hooks.context);
            active.load.services.close_features(&active);
        }
    };
    const auto scores = chapter_scores(state);
    // The battle goes on from the view it was saved with, as the player does.
    auto view = battle_view(state);
    view.place_view = [](void* owner, KingdomsGame& game, int32_t x, int32_t y, int32_t glide) {
        auto& active = match(owner);
        place_fixed_view(active, x, y, glide);
        battle_view(active).place_view(owner, game, x, y, glide);
    };
    std::vector<uint8_t> packed(state.feature_objects.plots.size() / 2);
    SessionRestore load{
        state.feature_events,
        terrain,
        packed,
        saved_sight(state),
        state.end,
        state.selected.header,
        state.end_hooks,
        scores,
        view,
        state.saved_units,
        state.rules
    };
    try {
        campaign_load_session_state(bank, load);
        restore_rule_state(state, bank);
    } catch (const std::runtime_error& damage) {
        // The match is half restored. Its start stops here and the match is dropped.
        state.load_failure = damaged_save;
        *state.report << "Could not restore the saved battle: " << damage.what() << ".\n";
        return;
    }
    state.sites.count = static_cast<int32_t>(state.feature_objects.site_count);
    *state.report << "Restored chapter at tick " << state.game.sim_tick << ".\n";
}

} // namespace

namespace match_calls {

oa::data::save_bank::Bank& chapter_bank(void* owner, oa_ref32 ref) {
    auto& state = match(owner);
    if (!state.resume || !*state.resume || !ref || ref != state.game.mission_script)
        records::not_implemented("campaign save bank");
    return **state.resume;
}

void bind_resume(Setup& state) {
    auto& hooks = state.hooks;
    hooks.open_account = [](void* owner, oa_ref32 ref, const char* name) {
        bank_open_account(&chapter_bank(owner, ref), name);
    };
    hooks.section_has_key = [](void* owner, oa_ref32 ref, const char* key) -> int32_t {
        return bank_has_field(&chapter_bank(owner, ref), key);
    };
    hooks.load_controllers = [](void* owner, oa_ref32 ref) {
        auto& active = match(owner);
        netgame::lobby::net_load_seat_controllers(
            active.game, chapter_bank(owner, ref), match_roster(active)
        );
    };
    hooks.load_campaign = restore_chapter;
    hooks.free_account = [](void* owner, oa_ref32 ref) { bank_destroy(&chapter_bank(owner, ref)); };
    hooks.release_script = [](void* owner, oa_ref32 ref) {
        auto& active = match(owner);
        (void)chapter_bank(owner, ref);
        active.resume.reset();
    };
    state.load.script_hooks.saved_bank = chapter_bank;
}

std::string saved_map_name(oa::data::save_bank::Bank& bank) {
    if (!bank_open_account(&bank, "Summary"))
        return {};
    const char* ground = bank_get_text(&bank, "Map", "");
    return ground[0] ? ground : bank_get_text(&bank, "Mission", "");
}

SeatModes saved_seat_modes(oa::data::save_bank::Bank& bank) {
    SeatModes modes{};
    for (std::size_t seat = 0; seat < modes.size(); ++seat) {
        const auto account = "Player" + std::to_string(seat);
        if (bank_open_account(&bank, account.c_str()))
            modes[seat] = bank_get_int(&bank, "Controller", 0);
    }
    return modes;
}

int32_t saved_seat_side(const KingdomsGame& game, oa::data::save_bank::Bank& bank, int seat) {
    // Seats are Player0 through Player9. The buffer fits any int so the
    // formatted name is never cut off.
    char account[32];
    std::snprintf(account, sizeof account, "Player%i", seat);
    if (!bank_open_account(&bank, account))
        return -1;
    const char* stored = bank_get_text(&bank, "Side", nullptr);
    if (stored == nullptr || stored[0] == '\0')
        return -1;
    const int32_t limit = static_cast<int32_t>(OA_KINGDOMS_SIDE_SLOT_COUNT);
    const int32_t count = game.side_count < limit ? game.side_count : limit;
    for (int32_t index = 0; index < count; ++index) {
        const char* name = game.sides[index].name;
        std::size_t length = 0;
        while (length < OA_KINGDOMS_SIDE_TEXT_BYTES && name[length] != '\0')
            ++length;
        if (oa::base::text::iequals(std::string_view(name, length), stored))
            return index;
    }
    return -1;
}

bool write_battle_save(Setup& state, const char* path, const oa::data::save_bank::FileSink* files) {
    if (state.room || state.game.match_phase != 3)
        return false;
    const auto scores = chapter_scores(state);
    std::vector<sim::features::SavedFeatureName> names(state.feature_objects.definitions.size());
    std::vector<uint8_t> packed(state.feature_objects.plots.size() / 2);
    SessionSave save{
        .mission = state.selected,
        .settings = state.rules,
        .terrain = state.feature_objects,
        .names = names,
        .packed_plots = packed,
        .sight = saved_sight(state),
        .units = state.slots,
        .unit_hooks = state.saved_units,
        .scores = scores,
        .end = state.end,
        .conditions = state.end_hooks,
        .script = state.script,
        .script_hooks = state.load.script_hooks.owner,
        .radar = state.battle_map,
        .unit_balance = state.rules.crusades_balance != 0,
        .context = &state,
        .text =
            [](void*, oa_ref32 ref) {
                if (!ref || ref > std::size(build_labels))
                    records::not_implemented("saved build label");
                return build_labels[ref - 1].data();
            },
        .capture =
            [](void* owner, ui::hud::Radar& radar, uint32_t& width, uint32_t& height) {
                auto& active = match(owner);
                return ui::hud::render_load_effect_palette(
                    active.game,
                    radar,
                    radar_layout(active),
                    active.radar_images.setup().display,
                    active.ground.ramp,
                    active.effect_colours.ramp,
                    width,
                    height
                );
            },
        .mutator_loadout = state.mutator_loadout.c_str(),
        .mod = state.saved_mod ? &*state.saved_mod : nullptr,
        .rule_state = &state.rule_state,
    };
    return sim_write_scenario_summary(
        save,
        path,
        "No Description",
        0,
        files != nullptr ? *files : oa::data::save_bank::stdio_file_sink()
    );
}

} // namespace match_calls

bool resume_file_readable(const char* path) {
    auto bank = data::persist::save_open_kingdoms_saved_game(
        path, oa::data::save_bank::stdio_file_source()
    );
    return bank && !save_carries_resume(*bank) && data::persist::saved_players_fit(*bank) &&
           saved_units_fit(*bank) && sim::features::saved_features_fit(*bank);
}

std::string saved_battle_problem(
    const char* path,
    const AssetStore& store,
    const std::string& map,
    bool chapter,
    const oa::data::mod_profile::ModProfile* profile
) {
    const auto bank = data::persist::save_open_kingdoms_saved_game(
        path, oa::data::save_bank::stdio_file_source()
    );
    if (!bank)
        return damaged_save;
    if (auto reason = check_saved_mod(*bank, played_mod_of(profile)); !reason.empty())
        return reason;
    MapMeasure ground;
    if (auto reason = measure_map(store, map, chapter, played_side_of(profile), ground);
        !reason.empty())
        return reason;
    const auto modes = saved_seat_modes(*bank);
    std::size_t players = 0;
    for (std::size_t seat = 0; seat < modes.size(); ++seat) {
        const auto account = "Player" + std::to_string(seat);
        // A seat that watches needs no start on the map.
        if (modes[seat] != 0 && bank_open_account(bank.get(), account.c_str()) &&
            bank_get_int(bank.get(), "Watching", 0) == 0)
            ++players;
    }
    if (!chapter && players > ground.starts)
        return "This saved game has " + std::to_string(players) + " players. Its map, " + map +
               ", has room for " + std::to_string(ground.starts) + ".";
    if (!sim::features::saved_features_fit(*bank, ground.columns, ground.rows) ||
        !saved_scripts_fit(*bank, store))
        return damaged_save;
    return {};
}

std::optional<ChapterLocation> prepare_chapter_resume(
    LiveBattle& battle, const Campaign& story, const AssetStore& store, const char* path
) {
    if (!resume_file_readable(path))
        return std::nullopt;
    auto bank = data::persist::save_open_kingdoms_saved_game(
        path, oa::data::save_bank::stdio_file_source()
    );
    if (!bank || !bank_open_account(bank.get(), "Summary") ||
        bank_get_int(bank.get(), "Gametype", 0) != 1 ||
        bank_has_field(bank.get(), "BetweenMissions"))
        return std::nullopt;
    const auto chapter = story.find_chapter(
        store, bank_get_text(bank.get(), "Campaign", ""), bank_get_text(bank.get(), "Mission", "")
    );
    if (!chapter || !bank_open_account(bank.get(), "Players") ||
        !bank_open_account(bank.get(), "Units") ||
        bank_get_int(bank.get(), "Number of Units", 0) <= 0)
        return std::nullopt;
    battle.resume.emplace(std::move(bank));
    return chapter;
}

bool save_match(LiveBattle& battle, const char* path, const oa::data::save_bank::FileSink* files) {
    if (!battle.state)
        return false;
    return write_battle_save(*battle.state, path, files);
}

std::optional<std::string> prepare_skirmish_resume(LiveBattle& battle, const char* path) {
    if (!resume_file_readable(path))
        return std::nullopt;
    auto bank = data::persist::save_open_kingdoms_saved_game(
        path, oa::data::save_bank::stdio_file_source()
    );
    if (!bank || !bank_open_account(bank.get(), "Summary") ||
        bank_get_int(bank.get(), "Gametype", 0) != 2 ||
        bank_has_field(bank.get(), "BetweenMissions"))
        return std::nullopt;
    if (!bank_open_account(bank.get(), "Players") || !bank_open_account(bank.get(), "Units") ||
        bank_get_int(bank.get(), "Number of Units", 0) <= 0)
        return std::nullopt;
    auto map = saved_map_name(*bank);
    if (map.empty())
        return std::nullopt;
    battle.resume.emplace(std::move(bank));
    return map;
}

} // namespace oa::kingdoms::app
