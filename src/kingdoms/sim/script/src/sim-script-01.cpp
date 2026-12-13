// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A clamped turn, piece angles packed with the unit, the blood piece, and the
// occupy code a script hears at sea.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/base/game_math.hpp"
#include "oa/sim/occupy.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::script::calls {
namespace {

/// Divisor of the road and water multipliers. They are stored in 16.16.
constexpr int32_t scale_divisor = 65536;

/// Low sixteen bits, kept as a signed step.
[[nodiscard]] int16_t low16(int32_t value) noexcept {
    return static_cast<int16_t>(static_cast<uint16_t>(value));
}

/// `multiplier * rate / 65536`, truncated toward zero.
///
/// Both factors are whole numbers whose product fits in a double's significand,
/// and the divisor is a power of two, so the truncation is exact.
[[nodiscard]] int32_t scaled_limit(int32_t multiplier, uint16_t rate) noexcept {
    const double product = static_cast<double>(multiplier) * static_cast<double>(rate);
    const double scaled = product * (1.0 / static_cast<double>(scale_divisor));
    return oa::base::game_math::truncate_low32(scaled);
}

/// Limits `step` by the low sixteen bits of `full`, as an unsigned bound.
[[nodiscard]] int16_t clamp_to_full(int16_t step, int32_t full) noexcept {
    const int32_t step_s = step;
    const uint32_t bound = static_cast<uint16_t>(full);
    if (step_s >= static_cast<int32_t>(bound))
        return low16(full);
    if (step_s > -static_cast<int32_t>(bound))
        return step;
    const uint32_t negated = 0u - static_cast<uint32_t>(full);
    return low16(static_cast<int32_t>(negated));
}

/// Sixteen-bit sum of a piece angle and a unit angle.
[[nodiscard]] int16_t add_angle(int16_t piece_angle, uint16_t unit_angle) noexcept {
    return static_cast<int16_t>(static_cast<uint16_t>(piece_angle) + unit_angle);
}

/// Wrapped 32-bit sum.
[[nodiscard]] int32_t add32(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

/// Wrapped 32-bit difference.
[[nodiscard]] int32_t sub32(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

/// Unit fields the sea occupy update reads. The height is the whole vertical
/// position; the update keeps its high word.
struct OccupyUnit {
    KingdomsUnit* unit{};
    const ScriptCallHooks* hooks{};

    /// Returns the layer word.
    [[nodiscard]] uint32_t flags() const noexcept { return unit->flags; }

    /// Returns the unit's 16.16 vertical position.
    [[nodiscard]] int32_t altitude() const noexcept { return unit->pos_y; }

    /// Returns the occupy code last stored.
    [[nodiscard]] int32_t occupy_code() const noexcept {
        return static_cast<int32_t>(unit->sfx_occupy);
    }

    /// Stores the occupy code the script was told.
    void store_occupy_code(int32_t code) noexcept {
        unit->sfx_occupy = static_cast<uint32_t>(code);
    }
};

/// Definition fields the sea occupy update reads. The model top is the whole
/// model extent; the update keeps its high word.
struct OccupyDefinition {
    const KingdomsUnitDef* definition{};

    /// Returns the waterline byte.
    [[nodiscard]] uint8_t water_line() const noexcept { return definition->waterline; }

    /// Returns the model extent, 16.16.
    [[nodiscard]] int32_t model_height() const noexcept { return definition->extent_or_model; }
};

/// Map sea level, one unsigned byte.
struct OccupySea {
    uint8_t level{};

    /// Returns the sea level in whole world units.
    [[nodiscard]] uint8_t sea_level() const noexcept { return level; }
};

/// Starts setSFXoccupy with the new code. The stored code is still the old one.
void tell_occupy(void* context, int32_t code) {
    auto* viewed = static_cast<OccupyUnit*>(context);
    const ScriptCallHooks& hooks = *viewed->hooks;
    if (hooks.start_named_script == nullptr)
        oa::kingdoms::sim::script::not_implemented("start_named_script");
    hooks.start_named_script(
        hooks.context, viewed->unit->script, "setSFXoccupy", 0, 1, 1, code, 0, 0, 0
    );
}

} // namespace

void turn_direction(
    TurnStep& turn,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    uint16_t steering,
    int16_t step,
    int32_t in_place,
    const ScriptCallHooks& hooks
) noexcept {
    if (step == 0) {
        turn.clamped_step = 0;
    } else {
        const uint16_t rate = in_place != 0 ? definition.turn_in_place_rate : definition.turn_rate;
        int16_t clamped = 0;
        if ((steering & road_turn_scale) != 0)
            clamped = clamp_to_full(step, scaled_limit(definition.road_multiplier, rate));
        else if ((steering & water_turn_scale) != 0)
            clamped = clamp_to_full(step, scaled_limit(definition.water_multiplier, rate));
        else
            clamped = clamp_to_full(step, static_cast<int32_t>(rate));
        turn.clamped_step = clamped;
        unit.heading = static_cast<uint16_t>(
            static_cast<uint16_t>(unit.heading) + static_cast<uint16_t>(clamped)
        );
        unit.flags |= heading_changed_bit;
    }

    const int32_t degrees = static_cast<int32_t>(step) / angle_units_per_degree;
    const int32_t previous = turn.started_degrees;
    const int32_t product = previous * degrees;
    if (product < 0 || (product == 0 && previous + degrees != 0)) {
        if (hooks.start_named_script == nullptr)
            oa::kingdoms::sim::script::not_implemented("start_named_script");
        hooks.start_named_script(
            hooks.context, unit.script, "TurnDirection", 0, 1, 1, degrees, 0, 0, 0
        );
        turn.started_degrees = static_cast<int16_t>(degrees);
    }
}

void pack_piece_angles(
    PackedPieceAngles& out, const KingdomsUnit& unit, const ScriptPiece* pieces, int32_t piece_index
) noexcept {
    const ScriptPiece& piece = pieces[piece_index];
    out.bank = add_angle(piece.bank, unit.bank);
    out.heading = add_angle(piece.heading, unit.heading);
    out.pitch = add_angle(piece.pitch, unit.pitch);
}

bool query_blood_point(
    KingdomsUnit* unit,
    const ScriptPiece* pieces,
    const ScriptPiecePoints* points,
    WorldVec& point,
    WorldVec& direction,
    const ScriptCallHooks& hooks
) noexcept {
    if (unit == nullptr)
        return false;
    if (hooks.query_script == nullptr)
        oa::kingdoms::sim::script::not_implemented("query_script");
    int32_t piece_index = -1;
    hooks.query_script(hooks.context, unit->script, "QueryBlood", &piece_index, 0, 0, 0);
    if (piece_index == -1)
        return false;
    if (hooks.refresh_piece_transforms == nullptr)
        oa::kingdoms::sim::script::not_implemented("refresh_piece_transforms");
    hooks.refresh_piece_transforms(hooks.context, unit);

    const ScriptPiecePoints& sample = points[pieces[piece_index].points_slot];
    const int32_t world_x = add32(unit->pos_x, sample.origin_x);
    const int32_t world_y = add32(unit->pos_y, sample.origin_y);
    const int32_t world_z = sub32(unit->pos_z, sample.origin_z);
    point.x = world_x;
    point.y = world_y;
    point.z = world_z;
    direction.x = sub32(add32(unit->pos_x, sample.second_x), world_x);
    direction.y = sub32(add32(unit->pos_y, sample.second_y), world_y);
    direction.z = sub32(sub32(unit->pos_z, sample.second_z), world_z);
    return true;
}

void update_sfx_occupy(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    uint8_t sea_level,
    const ScriptCallHooks& hooks
) noexcept {
    OccupyUnit viewed{&unit, &hooks};
    const OccupyDefinition defined{&definition};
    const OccupySea sea{sea_level};
    oa::sim::occupy::OccupyPolicy policy{};
    policy.waterline_first = false;
    policy.air_uses_bands = false;
    policy.air_code = air_occupy_code;
    oa::sim::occupy::ScriptCall script{};
    script.context = &viewed;
    script.changed = tell_occupy;
    oa::sim::occupy::update_sea_occupy(viewed, defined, sea, policy, script);
}

} // namespace oa::kingdoms::sim::script::calls
