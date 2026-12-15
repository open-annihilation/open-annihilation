// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Campaign titles and schema placements.

#include "oa/kingdoms/sim/scenario/mission_files.hpp"

#include "oa/data/mission_bind.hpp"
#include "oa/data/mission_table.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace oa::kingdoms::sim::scenario::mission_files {
namespace {

using mission_state::Mission;
using orders::MissionPlacement;
namespace bind = oa::data::mission_bind;
namespace table = oa::data::mission_table;
namespace tdf = oa::formats::tdf;

/// Stops a load that exceeds the storage supplied by the match.
[[noreturn]] void full(const char* list) noexcept {
    std::fprintf(stderr, "mission %s full\n", list);
    std::abort();
}

/// Reserves exactly the rows counted by the document.
template <class Row>
Row* reserve(std::span<Row>& rows, size_t count, const char* list) noexcept {
    if (count > rows.size())
        full(list);
    rows = rows.first(count);
    return rows.data();
}

struct Placements {
    static constexpr uint32_t pool_granule = 8192;
    static constexpr uint32_t string_limit = 8192;
    static constexpr uint8_t mission_critical = 0x10;
    static constexpr uint8_t ai_ignore = 0x20;
    static constexpr uint8_t ai_priority = 0x40;
    static constexpr uint8_t immunity_bit = 0x80;
    static constexpr uint8_t initial_group_mask = 0x0f;
    static constexpr int32_t rule_none = 0;
    static constexpr int32_t rule_start = 1;

    PlacementStore& store;

    /// Reads the scale selected for this map.
    static int32_t horizontal_scale(const Mission& mission) noexcept { return mission.cell_scale; }

    /// Opens an otherwise absent opponent seat when its first unit appears.
    static void note_player(Mission* mission, uint8_t player) noexcept {
        constexpr uint8_t first_opponent = 2;
        constexpr uint8_t opponent_alliance = 2;
        if (player < first_opponent || player > OA_KINGDOMS_PLAYER_COUNT)
            return;
        auto seat = mission->seats[player - 1];
        if (!seat.present) {
            seat.present = 1;
            seat.units_live = 1;
            seat.alliance = opponent_alliance;
            mission->seats[player - 1] = seat;
        }
    }

    /// Reads the unit's starting kill count.
    static void extra_keys(Mission*, MissionPlacement& unit, const tdf::Block* entry) noexcept {
        unit.kills = static_cast<int16_t>(tdf::get_int(entry, "Kills", 0));
    }

    /// Binds the unit array and the pool immediately following it.
    MissionPlacement*
    units(Mission& mission, uint32_t count, size_t bytes, char*& strings) const noexcept {
        auto* rows = reserve(store.units, count, "units");
        strings = reserve(store.strings, bytes - store.units.size_bytes(), "unit strings");
        mission.units = store.unit_base;
        return rows;
    }

    /// Keeps the three string references relative to the same unit block.
    void set_names(MissionPlacement& unit, const char* const* names) const noexcept {
        const auto reference = [&](const char* name) -> oa_ref32 {
            if (name == nullptr)
                return 0;
            const auto offset = static_cast<size_t>(name - store.strings.data());
            return store.unit_base + static_cast<oa_ref32>(store.units.size_bytes() + offset);
        };
        unit.unit_name = reference(names[0]);
        unit.identifier = reference(names[1]);
        unit.initial_mission = reference(names[2]);
    }

    /// Binds the start markers in section order.
    ScenarioMarker* rules(Mission& mission, uint32_t count) const noexcept {
        mission.rules = store.rule_base;
        return reserve(store.rules, count, "rules");
    }

    /// Replaces the previous scenery in the match's reusable storage.
    MissionFeature* features(Mission& mission, uint32_t count) const noexcept {
        mission.features = store.feature_base;
        return reserve(store.features, count, "features");
    }
};

} // namespace

const char* map_get_mission_name(const Mission& mission) noexcept {
    return bind::mission_name<Mission, &Mission::kingdom>(&mission);
}

int32_t map_get_mission_file_size(const Mission& mission) noexcept {
    return bind::mission_index(&mission);
}

int32_t map_get_mission_index(const Mission& mission) noexcept {
    return bind::mission_file_size(&mission);
}

int32_t sim_load_mission_list(
    Mission& mission,
    tdf::Document& campaign,
    std::span<const oa_ref32> sections,
    std::string_view language,
    std::span<char>& titles
) noexcept {
    if (!mission.campaign_name[0])
        return 0;
    tdf::reset_cursor(&campaign);
    mission.tree.section = 0;
    const int32_t count = table::count_missions(campaign.root, std::numeric_limits<int32_t>::max());
    if (!count)
        return 0;
    if (static_cast<size_t>(count) > sections.size())
        full("sections");
    constexpr size_t title_bytes = 256;
    if (static_cast<size_t>(count) > titles.size() / title_bytes)
        full("titles");
    titles = titles.first(static_cast<size_t>(count) * title_bytes);
    char* next = titles.data();
    for (int32_t i = 0; i < count; ++i) {
        tdf::set_cursor(&campaign, table::mission_block(campaign.root, i));
        mission.tree.section = sections[static_cast<size_t>(i)];
        char title[title_bytes];
        table::mission_title(campaign.cursor, language, title, sizeof title);
        std::memcpy(next, title, std::strlen(title) + 1);
        next += std::strcspn(next, "\n") + 1;
    }
    return count;
}

void sim_load_mission_units(
    Mission& mission, const char* schema, tdf::Document& document, PlacementStore& store
) noexcept {
    if (!bind::parse_schema<Mission, MissionPlacement, ScenarioMarker, MissionFeature, Placements>(
            &mission, schema, &document, "units", Placements{store}
        ))
        full("units");
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    static constexpr std::string_view pending[] = {"sim_write_scenario_summary"};
    return pending;
}

} // namespace oa::kingdoms::sim::scenario::mission_files
