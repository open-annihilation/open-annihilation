// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "campaign_restore.hpp"
#include "oa/kingdoms/platform/mission_settings.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>

namespace {
using namespace oa::kingdoms;
namespace sb = oa::data::save_bank;
namespace end = sim::scenario::mission_end;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/app/tests/cases/campaign_restore_test.txt"};

enum RestoreBuffer : int8_t { restore_game, restore_bank, restore_app };

struct RestoreCase {
    oa::test::Ref account{};
    uint32_t game_end{};
    uint32_t app_settings{};
    oa::test::Ref runtime{};
    oa::test::Ref world{};
    uint32_t result{};
    /// Index into restore_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RestoreCalled : uint8_t { restore_calls_summary, restore_calls_exists, restore_calls_read, restore_calls_limit, restore_calls_scores, restore_calls_camera, restore_calls_features, restore_calls_plots, restore_calls_mapping, restore_calls_units, restore_calls_end_lists };
using RestoreCall = oa::test::Call<RestoreCalled, 3>;

inline const auto& restore_cases = reference_file.cases<RestoreCase, 2>("restore");
inline const auto& restore_calls = reference_file.calls<RestoreCalled, 3, 20>("restore");

enum ApplyUnitLimitBuffer : int8_t { apply_unit_limit_rules };

struct ApplyUnitLimitCase {
    oa::test::Ref settings{};
    int32_t value{};
    int32_t rules_unit_limit{};
    /// Index into apply_unit_limit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& apply_unit_limit_cases = reference_file.cases<ApplyUnitLimitCase, 11>("apply_unit_limit");
inline const auto& apply_unit_limit_changes = reference_file.changes<44>("apply_unit_limit");

// clang-format on

void check_limits() {
    using Bytes = std::array<uint8_t, sizeof(KingdomsMatchSettings)>;
    for (const auto& sample : apply_unit_limit_cases) {
        Bytes expected{};
        expected.fill(0xa5);
        auto settings = std::bit_cast<KingdomsMatchSettings>(expected);
        OA_CHECK(settings.unit_modulus == sample.rules_unit_limit);
        const auto changes = std::span<const oa::test::Change>(apply_unit_limit_changes)
                                 .subspan(sample.first_change, sample.change_count);
        for (const auto& change : changes)
            expected.at(change.offset) = change.value;
        // The original game holds a limit to 500. A match here can go up to the highest
        // limit in Settings, so only that end of the range differs.
        auto kept = std::bit_cast<KingdomsMatchSettings>(expected);
        if (sample.value > OA_KINGDOMS_RELEASED_UNIT_MODULUS_MAX) {
            OA_CHECK(kept.unit_modulus == OA_KINGDOMS_RELEASED_UNIT_MODULUS_MAX);
            kept.unit_modulus = std::min(sample.value, OA_KINGDOMS_UNIT_MODULUS_MAX);
        }
        platform::platform_favoriteunitsperplayer_near(settings, sample.value);
        OA_CHECK(std::bit_cast<Bytes>(settings) == std::bit_cast<Bytes>(kept));
    }
}

struct Load {
    sb::Bank bank{};
    KingdomsGame game{};
    std::array<sim::map::MapPlot, 2> plots{};
    std::array<uint8_t, 1> sight{};
    std::array<uint8_t, 1> packed{};
    std::span<const RestoreCall> calls;
    KingdomsMatchSettings settings{};
    int32_t expected_limit{};
    bool closed{};
    bool terrain_present{};

    // Follow the recorded calls at the boundaries between account readers.
    void observe(RestoreCalled section) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return;
        OA_CHECK(calls.front().called == section);
        const auto& call = calls.front();
        const auto account = call.arguments[call.argument_count - 1];
        OA_CHECK(account.buffer == restore_bank && account.offset == 0);
        calls = calls.subspan(1);
    }

    static void place(void* context, KingdomsGame& game, int32_t x, int32_t z, int32_t) {
        auto& load = *static_cast<Load*>(context);
        OA_CHECK(&game == &load.game && game.local_seat == 3);
        OA_CHECK(load.settings.unit_modulus == load.expected_limit);
        load.observe(restore_calls_scores);
        OA_CHECK(x == 109 && z == 207);
        load.observe(restore_calls_camera);
    }

    static void open_features(void* context) {
        auto& load = *static_cast<Load*>(context);
        OA_CHECK(load.plots[0].metal == 0 && load.sight[0] == 0);
        load.observe(restore_calls_features);
    }

    static void close_features(void* context) { static_cast<Load*>(context)->closed = true; }

    static KingdomsUnit* restore_unit(void* context, uint16_t slot, sb::Bank& saved) {
        auto& load = *static_cast<Load*>(context);
        OA_CHECK(load.closed);
        if (load.terrain_present) {
            OA_CHECK(load.plots[0].metal == 5 && load.plots[1].metal == 12);
            OA_CHECK(load.sight[0] == 0x97);
        } else {
            // Opening missing accounts appends them in the actual read order.
            const auto& accounts = *saved.accounts;
            OA_CHECK(accounts.count >= 3);
            if (accounts.count >= 3) {
                const auto* last = accounts.items + accounts.count;
                OA_CHECK(std::string_view(last[-3].name) == "Features");
                OA_CHECK(std::string_view(last[-2].name) == "PlayerFeatures");
                OA_CHECK(std::string_view(last[-1].name) == "Mapping");
            }
        }
        load.observe(restore_calls_plots);
        load.observe(restore_calls_mapping);
        OA_CHECK(&saved == &load.bank && slot == 184);
        load.observe(restore_calls_units);
        return nullptr;
    }

    static void condition(void* context, oa_ref32 id, sb::Bank& saved) {
        auto& load = *static_cast<Load*>(context);
        OA_CHECK(&saved == &load.bank && id == 29);
        if (!load.calls.empty())
            OA_CHECK(load.calls.front().arguments[0].offset == load.game.mission_end);
        load.observe(restore_calls_end_lists);
    }

    void populate() {
        sb::bank_open_account(&bank, "Players");
        sb::bank_set_int(&bank, "Human Player", 3);
        sb::bank_open_account(&bank, "Camera");
        sb::bank_set_int(&bank, "X Position", 109);
        sb::bank_set_int(&bank, "Z Position", 207);
        if (terrain_present) {
            sb::bank_open_account(&bank, "PlayerFeatures");
            sb::bank_open_blob_name(&bank, "Plotmap");
            const uint8_t metal = 0x5c;
            sb::bank_blob_write(&bank, &metal, 1);
            sb::bank_blob_seek(&bank, 0);
            sb::bank_open_account(&bank, "Mapping");
            sb::bank_open_blob_name(&bank, "Data");
            const uint8_t grid = 0x97;
            sb::bank_blob_write(&bank, &grid, 1);
            sb::bank_blob_seek(&bank, 0);
        }
        sb::bank_open_account(&bank, "Units");
        sb::bank_set_int(&bank, "Version", 44);
        sb::bank_set_int(&bank, "Number of Units", 1);
        sb::bank_open_blob_id(&bank, 0);
        data::persist::SavedUnit saved{};
        saved.slot[0] = 184;
        sb::bank_blob_write(&bank, &saved, sizeof saved);
    }

    void run(const RestoreCase& sample, bool with_terrain) {
        terrain_present = with_terrain;
        OA_CHECK(sb::bank_reset(&bank));
        calls = std::span<const RestoreCall>(restore_calls)
                    .subspan(sample.first_call, sample.call_count);
        OA_CHECK(calls[0].called == restore_calls_summary);
        OA_CHECK(calls[1].called == restore_calls_exists);
        const bool has_limit = calls[1].result.offset != 0;
        calls = calls.subspan(2);
        sb::bank_open_account(&bank, "Summary");
        settings.unit_modulus = 307;
        expected_limit = 307;
        if (has_limit) {
            const auto& read = calls[0];
            const auto& apply = calls[1];
            OA_CHECK(read.called == restore_calls_read && read.arguments[2].offset == 0);
            OA_CHECK(apply.called == restore_calls_limit);
            OA_CHECK(apply.arguments[0].offset == sample.app_settings);
            sb::bank_set_int(&bank, "maxunits", static_cast<int32_t>(read.result.offset));
            expected_limit = static_cast<int32_t>(apply.arguments[1].offset);
            calls = calls.subspan(2);
        }
        populate();
        game.mission_end = sample.game_end;
        OA_CHECK(restore() == sample.result);
        OA_CHECK(settings.unit_modulus == expected_limit);
        OA_CHECK(calls.empty());
        sb::bank_destroy(&bank);
    }

    /// Whether a save with this one number changed is refused with the match as it was.
    bool refuses(const char* account, const char* field, int32_t value) {
        OA_CHECK(sb::bank_reset(&bank));
        populate();
        sb::bank_open_account(&bank, account);
        sb::bank_set_int(&bank, field, value);
        game.local_seat = 6;
        game.players[2].score = 77;
        bool refused = false;
        try {
            (void)restore();
        } catch (const std::runtime_error&) {
            refused = true;
        }
        sb::bank_destroy(&bank);
        return refused && game.local_seat == 6 && game.players[2].score == 77 && !closed;
    }

    /// Restores the open bank over a map of two cells.
    uint32_t restore() {
        game.map_tiles_x = 2;
        game.map_tiles_y = 1;
        game.sight_grid = 41;
        uint32_t random{};
        uint8_t progress{};
        sim::features::FeatureObjects objects{game, plots};
        sim::features::FeatureEvents events{objects, random};
        sim::features::FeatureTable table{game, {}, this};
        sim::features::FeatureRestore definitions{
            table, progress, {}, {}, {}, {}, open_features, close_features
        };
        sim::map::ViewShiftHooks view{};
        view.context = this;
        view.place_view = place;
        data::persist::PlayerScoreHooks scores{};
        data::persist::UnitSaveHooks units{};
        units.context = this;
        units.restore = restore_unit;
        end::EndHooks hooks{};
        hooks.context = this;
        hooks.load = condition;
        end::EndState state{};
        state.lists.victory_count = 1;
        state.lists.victory[0] = 29;
        end::MissionHeader mission{1};
        app::SessionRestore match{
            events,
            definitions,
            packed,
            {41, sight},
            state,
            mission,
            hooks,
            scores,
            view,
            units,
            settings
        };
        return app::campaign_load_session_state(bank, match);
    }
};

/// The pool of a saved match opens with the limit it was saved with, whatever the room holds.
void check_saved_limit() {
    sb::Bank bank{};
    OA_CHECK(sb::bank_reset(&bank));
    KingdomsMatchSettings settings{};
    settings.unit_modulus = 150;
    app::take_saved_rules(bank, settings);
    OA_CHECK(settings.unit_modulus == 150);
    for (const int32_t saved : {OA_KINGDOMS_UNIT_MODULUS_MAX, 501, 500, 20}) {
        sb::bank_open_account(&bank, "Summary");
        sb::bank_set_int(&bank, "maxunits", saved);
        app::take_saved_rules(bank, settings);
        OA_CHECK(settings.unit_modulus == saved);
    }
    sb::bank_destroy(&bank);
}

/// A saved skirmish brings its room rules back. Start locations, mapping and
/// line of sight are on only for the value one, and a chapter has no such rules.
void check_saved_rules() {
    sb::Bank bank{};
    OA_CHECK(sb::bank_reset(&bank));
    const auto taken = [&](uint8_t before) {
        KingdomsMatchSettings settings{};
        settings.monarch_death = before;
        settings.random_start_locations = settings.mapping_on = settings.los_on = before;
        settings.crusades_balance = before;
        app::take_saved_rules(bank, settings);
        return std::array<int32_t, 5>{
            settings.monarch_death,
            settings.random_start_locations,
            settings.mapping_on,
            settings.los_on,
            settings.crusades_balance
        };
    };
    using Rules = std::array<int32_t, 5>;
    sb::bank_open_account(&bank, "Summary");
    sb::bank_set_int(&bank, "Gametype", 1);
    sb::bank_set_int(&bank, "LineOfSight", 1);
    OA_CHECK((taken(0) == Rules{0, 0, 0, 0, 0}));
    sb::bank_open_account(&bank, "Summary");
    sb::bank_set_int(&bank, "Gametype", 2);
    OA_CHECK((taken(0) == Rules{1, 1, 1, 1, 0}));
    // The unit set is the saved one, never the room's.
    OA_CHECK((taken(1) == Rules{1, 1, 1, 1, 0}));
    for (const int32_t saved : {0, 1, 2}) {
        sb::bank_open_account(&bank, "Summary");
        for (const char* rule : {"CommanderDeath", "Location", "Mapping", "LineOfSight"})
            sb::bank_set_int(&bank, rule, saved);
        const int32_t on = saved == 1;
        OA_CHECK((taken(1) == Rules{saved, on, on, on, 0}));
    }
    // Each rule is read from its own name.
    constexpr const char* rules[] = {"CommanderDeath", "Location", "Mapping", "LineOfSight"};
    for (std::size_t off = 0; off < std::size(rules); ++off) {
        sb::bank_open_account(&bank, "Summary");
        for (std::size_t rule = 0; rule < std::size(rules); ++rule)
            sb::bank_set_int(&bank, rules[rule], rule != off);
        Rules expected{1, 1, 1, 1, 0};
        expected[off] = 0;
        OA_CHECK(taken(1) == expected);
    }
    sb::bank_open_account(&bank, "UnitBalance");
    OA_CHECK(taken(1)[4] == 0);
    sb::bank_open_account(&bank, "UnitBalance");
    sb::bank_set_int(&bank, "V3Units", 0);
    OA_CHECK(taken(0)[4] == 1);
    sb::bank_destroy(&bank);
}
} // namespace

/// A player number out of range stops the restore before it reaches the match.
void check_player_numbers() {
    struct Case {
        const char* account{};
        const char* field{};
        int32_t value{};
    };

    constexpr Case cases[] = {
        {"Players", "Human Player", 10},
        {"Players", "Human Player", -1},
        {"Player2", "Logo", 10},
        {"Player2", "Team", 5},
    };
    for (const auto& entry : cases) {
        const auto load = std::make_unique<Load>();
        OA_CHECK(load->refuses(entry.account, entry.field, entry.value));
    }
}

int main() {
    check_limits();
    check_player_numbers();
    check_saved_limit();
    check_saved_rules();
    for (const auto& sample : restore_cases)
        for (bool with_terrain : {false, true})
            std::make_unique<Load>()->run(sample, with_terrain);
    return oa::test::check_exit_status();
}
