// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms match save writes the Mutators account the same way a Total
// Annihilation save does, and writes nothing when the loadout text is empty.
#include "campaign_save.hpp"

#include "oa/data/saves/save_mutators.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/data/persist/match_sections.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace oa::kingdoms;
namespace sb = oa::data::save_bank;
namespace scenario = sim::scenario;
namespace persist = data::persist;

constexpr const char* kPath = "SavedGames\\Walk\\mutators.tak";

struct Save {
    KingdomsGame game{};
    KingdomsMatchSettings settings{};
    scenario::mission_state::Mission mission{};
    KingdomsPlayerInfo info{};
    scenario::ActiveMapScript active{};
    std::vector<uint8_t> file;
    bool wrote{};

    static bool write(void* context, const char* path, const uint8_t* bytes, size_t size) {
        auto& save = *static_cast<Save*>(context);
        OA_CHECK(!save.wrote);
        OA_CHECK(std::string_view(path) == kPath);
        save.file.assign(bytes, bytes + size);
        save.wrote = true;
        return true;
    }

    static bool read(void* context, const char* path, sb::ByteImage* out) {
        const auto& bytes = static_cast<Save*>(context)->file;
        OA_CHECK(std::string_view(path) == kPath);
        return sb::byte_image_assign(out, bytes.data(), static_cast<uint32_t>(bytes.size()));
    }

    bool write_match(const char* loadout) {
        file.clear();
        wrote = false;
        game = {};
        game.match_phase = 3;
        game.map_tiles_x = 2;
        game.map_tiles_y = 1;
        game.sight_grid = 41;
        game.build_date = 1;
        game.build_time = 2;
        info.side = 0;
        std::memcpy(game.sides[0].name, "Side name", 10);
        mission.header.kind = 2;
        active.kind = scenario::MapScriptKind::plain;
        std::array<uint8_t, 1> grid{0x87};
        std::array<uint8_t, 1> packed{};
        std::array<sim::map::MapPlot, 2> plots{};
        for (auto& plot : plots)
            plot.feature = OA_KINGDOMS_NO_FEATURE;
        sim::features::FeatureObjects terrain{game, plots};
        std::array<KingdomsUnit, 2> units{};
        persist::UnitSaveHooks unit_hooks{};
        persist::PlayerScoreHooks scores{};
        scores.context = &info;
        scores.info = [](void* context, oa_ref32) -> KingdomsPlayerInfo& {
            return *static_cast<KingdomsPlayerInfo*>(context);
        };
        scenario::mission_end::EndState end{};
        scenario::mission_end::EndHooks conditions{};
        scenario::map_script::MapScriptHooks script_hooks{};
        std::unique_ptr<ui::hud::Radar> radar;
        app::SessionSave match{
            .mission = mission,
            .settings = settings,
            .terrain = terrain,
            .names = {},
            .packed_plots = packed,
            .sight = {41, grid},
            .units = units,
            .unit_hooks = unit_hooks,
            .scores = scores,
            .end = end,
            .conditions = conditions,
            .script = active,
            .script_hooks = script_hooks,
            .radar = radar,
            .context = this,
            .text = [](void*, oa_ref32) { return "Day"; },
            .capture =
                [](void*, ui::hud::Radar&, uint32_t& width, uint32_t& height) {
                    width = 5;
                    height = 3;
                    return std::make_unique<uint8_t[]>(30);
                },
            .mutator_loadout = loadout,
        };
        return app::sim_write_scenario_summary(match, kPath, "Saved", 1, {this, write});
    }

    std::optional<std::string> read_loadout() const {
        auto saved = persist::save_open_kingdoms_saved_game(kPath, {const_cast<Save*>(this), read});
        OA_CHECK(saved != nullptr);
        if (!saved)
            return std::nullopt;
        return oa::data::saves::save_read_mutators(saved.get());
    }
};

void empty_writes_no_account() {
    Save save;
    OA_CHECK(save.write_match(nullptr));
    OA_CHECK(save.wrote);
    OA_CHECK(!save.read_loadout().has_value());
    OA_CHECK(save.write_match(""));
    OA_CHECK(!save.read_loadout().has_value());
}

void loadout_round_trip() {
    Save save;
    OA_CHECK(save.write_match("keep-range 1"));
    const auto text = save.read_loadout();
    OA_CHECK(text.has_value());
    if (text)
        OA_CHECK(*text == "keep-range 1");
    OA_CHECK(save.write_match("q"));
    const auto one = save.read_loadout();
    OA_CHECK(one.has_value());
    if (one)
        OA_CHECK(*one == "q");
}

void exact_limit_round_trips() {
    Save save;
    const std::string text(65536, 'x');
    OA_CHECK(save.write_match(text.c_str()));
    const auto loaded = save.read_loadout();
    OA_CHECK(loaded.has_value());
    if (loaded)
        OA_CHECK(*loaded == text);
}

void one_past_the_limit_is_refused() {
    Save save;
    const std::string text(65537, 'x');
    bool threw = false;
    try {
        save.write_match(text.c_str());
    } catch (const std::runtime_error& error) {
        threw = true;
        OA_CHECK(std::string_view(error.what()) == "the mutators' account cannot be saved");
    }
    OA_CHECK(threw);
    OA_CHECK(!save.wrote);
    OA_CHECK(save.file.empty());
}

void empty_blob_reads_as_none() {
    sb::Bank bank;
    sb::bank_init(&bank);
    OA_CHECK(sb::bank_reset(&bank));
    // Creating an account returns false. The blob index shows it opened.
    sb::bank_open_account(&bank, "Mutators");
    OA_CHECK(sb::bank_find_blob_name(&bank, "Loadout", true) >= 0);
    OA_CHECK(!oa::data::saves::save_read_mutators(&bank).has_value());
    sb::bank_destroy(&bank);
}

void null_bank_writes_nothing() {
    OA_CHECK(!oa::data::saves::save_write_mutators(nullptr, "keep-range 1"));
}

// An empty loadout on a live bank is refused and leaves no Loadout blob.
// The scenario writer never calls the account writer for an empty text, so
// this is the call that observes that refusal.
void empty_text_on_a_bank_writes_nothing() {
    sb::Bank bank;
    sb::bank_init(&bank);
    OA_CHECK(sb::bank_reset(&bank));
    OA_CHECK(!oa::data::saves::save_write_mutators(&bank, ""));
    OA_CHECK(sb::bank_find_blob_name(&bank, "Loadout", false) < 0);
    OA_CHECK(!oa::data::saves::save_read_mutators(&bank).has_value());
    sb::bank_destroy(&bank);
}

void oversize_is_refused() {
    Save save;
    const std::string text(oa::data::saves::save_mutators_most_bytes + 1, 'x');
    bool threw = false;
    try {
        save.write_match(text.c_str());
    } catch (const std::runtime_error& error) {
        threw = true;
        OA_CHECK(std::string_view(error.what()) == "the mutators' account cannot be saved");
    }
    OA_CHECK(threw);
    OA_CHECK(!save.wrote);
    OA_CHECK(save.file.empty());
}

} // namespace

int main() {
    empty_writes_no_account();
    loadout_round_trip();
    exact_limit_round_trips();
    one_past_the_limit_is_refused();
    empty_blob_reads_as_none();
    null_bank_writes_nothing();
    empty_text_on_a_bank_writes_nothing();
    oversize_is_refused();
    return oa::test::check_exit_status();
}
