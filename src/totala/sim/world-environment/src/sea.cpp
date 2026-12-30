// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's sea occupy update: its own unit, definition and sea
// level, with an air unit on the same bands as a ground unit. The bands
// themselves are the shared update.
#include "oa/sim/world_environment/wind.hpp"

#include "oa/sim/occupy.hpp"

#include <cstring>

namespace oa::sim::world_environment {
namespace {

static_assert(sea_occupy_none == oa::sim::occupy::occupy_none);
static_assert(sea_occupy_surface == oa::sim::occupy::occupy_surface);
static_assert(sea_occupy_waterline == oa::sim::occupy::occupy_waterline);
static_assert(sea_occupy_submerged == oa::sim::occupy::occupy_submerged);
static_assert(sea_occupy_above == oa::sim::occupy::occupy_above);
static_assert(sea_occupy_ground_layer == oa::sim::occupy::ground_layer);
static_assert(sea_occupy_air_layer == oa::sim::occupy::air_layer);
static_assert(sea_surface_depth_limit == oa::sim::occupy::surface_depth_limit);
static_assert(OA_UNIT_FLAG_OCCUPANCY_MASK == oa::sim::occupy::layer_mask);

/// The live unit, read and written by the shared update.
struct UnitRecord {
    Unit* unit{};

    /// Returns the unit's layer flags.
    [[nodiscard]] uint32_t flags() const { return unit->flags; }

    /// Returns the unit's 16.16 height.
    [[nodiscard]] int32_t altitude() const { return unit->position.y; }

    /// Returns the occupy code last stored for the unit.
    [[nodiscard]] int32_t occupy_code() const {
        int32_t code = 0;
        std::memcpy(&code, unit->last_occupy_code, sizeof(code));
        return code;
    }

    /// Stores the occupy code the script was told.
    void store_occupy_code(int32_t code) {
        std::memcpy(unit->last_occupy_code, &code, sizeof(code));
    }
};

/// The unit's definition: the waterline byte and the model's 16.16 top.
struct DefinitionRecord {
    const UnitDef* definition{};

    /// Returns the waterline as the byte the sea check reads.
    [[nodiscard]] uint8_t water_line() const {
        return static_cast<uint8_t>(definition->water_line);
    }

    /// Returns the model's 16.16 top.
    [[nodiscard]] int32_t model_height() const { return definition->model_height; }
};

/// The map's sea level, one byte of whole world units.
struct SeaRecord {
    uint8_t level{};

    /// Returns the sea level in whole world units.
    [[nodiscard]] uint8_t sea_level() const { return level; }
};

/// Runs the unit script's setSFXoccupy for the shared update.
struct ScriptBridge {
    const SeaOccupyHost* host{};
    Unit* unit{};
};

/// Runs setSFXoccupy with the new occupy code.
///
/// @param context the bridge to this unit and its script hook
/// @param code the occupy code the script hears
void run_script(void* context, int32_t code) {
    auto* bridge = static_cast<ScriptBridge*>(context);
    bridge->host->set_sfx_occupy(bridge->host->context, *bridge->unit, code);
}

} // namespace

int32_t sea_occupy(const Unit& unit) noexcept {
    int32_t code = 0;
    std::memcpy(&code, unit.last_occupy_code, sizeof(code));
    return code;
}

void update_sea_occupy(
    Unit& unit, const UnitDef& def, uint8_t sea_level, const SeaOccupyHost& host
) {
    UnitRecord unit_record{&unit};
    const DefinitionRecord definition{&def};
    const SeaRecord sea{sea_level};
    oa::sim::occupy::OccupyPolicy policy{};
    policy.waterline_first = host.reordered;
    policy.air_uses_bands = true;
    ScriptBridge bridge{&host, &unit};
    oa::sim::occupy::ScriptCall script{};
    script.context = &bridge;
    if (host.set_sfx_occupy != nullptr)
        script.changed = run_script;
    oa::sim::occupy::update_sea_occupy(unit_record, definition, sea, policy, script);
}

} // namespace oa::sim::world_environment
