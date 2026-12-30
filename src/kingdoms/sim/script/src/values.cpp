// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/script.hpp"

#include "oa/sim/script_vm/piece.hpp"
#include "oa/sim/unit_script.hpp"

#include <iterator>
#include <utility>

namespace oa::kingdoms::sim::script::values {

namespace {

namespace us = oa::sim::unit_script;

us::UnitValueFields<KingdomsUnit, uint32_t> unit_fields() noexcept {
    return {
        .flags = &KingdomsUnit::flags,
        .live_mask = OA_KINGDOMS_UNIT_ALIVE,
        .move_order_mask = OA_KINGDOMS_UNIT_MOVE_ORDER,
        .move_order_shift = 16,
        .fire_order_mask = OA_KINGDOMS_UNIT_FIRE_ORDER,
        .fire_order_shift = 18,
        .activity = &KingdomsUnit::activity,
        .script_bits = &KingdomsUnit::script_bits,
        .changed = &KingdomsUnit::dirty_bits,
        .changed_bit = OA_KINGDOMS_UNIT_SCRIPT_DIRTY,
        .health = &KingdomsUnit::health,
        .build_remaining = &KingdomsUnit::build_remaining,
        .heading = &KingdomsUnit::heading,
        .pos_x = &KingdomsUnit::pos_x,
        .pos_y = &KingdomsUnit::pos_y,
        .pos_z = &KingdomsUnit::pos_z,
    };
}

us::UnitDefFields<KingdomsUnitDef> definition_fields() noexcept {
    return {
        .max_damage = &KingdomsUnitDef::max_damage,
        .model_height = &KingdomsUnitDef::extent_or_model,
        .health_divides_signed = true,
    };
}

constexpr uint16_t cached_piece = 2;
constexpr uint16_t retained_weapon_bits = 0xff07;
constexpr uint16_t every_weapon_bit = 0xffff;
constexpr uint16_t weapon_bit_three = 8;
constexpr uint16_t weapon_bit_four = 16;
constexpr uint32_t script_flag = 0x20000000u;

template <class T>
T required(T service, const char* name) noexcept {
    if (!service)
        not_implemented(name);
    return service;
}

uint32_t packed(int16_t x, int16_t z) noexcept {
    return static_cast<uint16_t>(x) | (static_cast<uint32_t>(z) << 16);
}

int32_t read_extra(
    const ValueWorld* world, const KingdomsUnit* unit, int32_t selector, int32_t first, int32_t
) {
    const auto& links = world->links;
    switch (selector) {
    case 24:
        return static_cast<uint16_t>(required(world->grid.game, "game")->wind_dir) - unit->heading;
    case 25:
        return static_cast<int32_t>(
            static_cast<uint32_t>(required(world->grid.game, "game")->wind_speed) << 4
        );
    case 27:
        return unit->heading;
    case 28:
    case 29:
    case 30:
    case 33:
    case 34: {
        if (!unit->motion)
            return 0;
        const auto& motion = *required(links.motion, "motion");
        if (selector == 28)
            return (motion.flags & calls::water_turn_scale) != 0;
        if (selector == 34)
            return (motion.flags & calls::road_turn_scale) != 0;
        if (selector == 29)
            return required(world->speed, "sim_speed_percent")(motion, *unit, links);
        if (selector == 30)
            return required(world->signed_speed, "sim_signed_speed_percent")(motion, *unit, links);
        return required(world->turn, "sim_turn_rate_percent")(motion, *unit, links);
    }
    case 32:
        return required(world->veteran_level, "veteran_level")(world->health_context, *unit);
    case 40:
    case 41:
    case 42:
        return required(world->angle, "cob_read_script_short")(
            world->table, static_cast<uint32_t>(first), static_cast<uint32_t>(selector - 40)
        );
    case 43:
    case 44:
    case 45:
        return required(world->position, "cob_read_static_var")(
            world->table, static_cast<uint32_t>(first), static_cast<uint32_t>(selector - 43)
        );
    case 46:
        return static_cast<int32_t>((unit->flags & OA_KINGDOMS_UNIT_UNIT_ORDER) >> 20);
    default:
        return 0;
    }
}

/// Clears, then sets, flags of the weapon slot a script names. A unit without that slot is left
/// as it was.
void change_weapon(KingdomsUnit& unit, int32_t slot, uint16_t kept, uint16_t set) noexcept {
    if (slot < 0 || std::cmp_greater_equal(slot, std::size(unit.weapons)))
        return;
    auto& weapon = unit.weapons[slot];
    weapon.flags = static_cast<uint16_t>((weapon.flags & kept) | set);
}

void write_extra(const ValueWorld* world, KingdomsUnit* unit, int32_t selector, int32_t value) {
    switch (selector) {
    case 21:
        change_weapon(*unit, value, retained_weapon_bits, 0);
        break;
    case 22:
        change_weapon(*unit, value, every_weapon_bit, weapon_bit_three);
        break;
    case 23:
        change_weapon(*unit, value, every_weapon_bit, weapon_bit_four);
        break;
    case 26:
        unit->flags |= script_flag;
        break;
    case 31: {
        const auto index = unit->script_machine - 1U;
        if (!world->object && index >= world->machines.size())
            not_implemented("script_machine");
        auto& machine = world->object ? *world->object : world->machines[index];
        machine.silhouette = 1;
        machine.use_opacity = 1;
        machine.no_shadow = 1;
        machine.opacity = 1.0f;
        break;
    }
    }
}

} // namespace

/// Resolves a target slot up to and including the match's last unit.
static const KingdomsUnit* world_unit_at(const ValueWorld* world, uint32_t slot) {
    const auto& grid = world->grid;
    if (!grid.units || std::cmp_greater(slot, grid.units_end - grid.units))
        return nullptr;
    return grid.units + slot;
}

/// Resolves the definition of the caller or of a target.
static const KingdomsUnitDef* world_unit_def_of(const ValueWorld* world, const KingdomsUnit* unit) {
    const auto& grid = world->grid;
    if (std::cmp_greater_equal(unit->def, grid.definition_count))
        return nullptr;
    return grid.definitions + unit->def;
}

int32_t
cob_read_static_var(const calls::PieceTable& table, uint32_t piece, uint32_t axis) noexcept {
    if (piece >= table.pieces.size())
        return 0;
    const auto offset = table.pieces[piece].offset;
    return oa::sim::script_vm::piece_position(offset, axis);
}

void cob_write_static_var(
    calls::PieceMachine& machine,
    std::span<calls::ScriptPiece> pieces,
    uint32_t piece,
    uint32_t axis,
    int32_t value
) noexcept {
    if (piece >= pieces.size())
        return;
    auto& state = pieces[piece];
    auto offset = state.offset;
    if (oa::sim::script_vm::set_piece_position(offset, axis, value)) {
        state.offset = offset;
        state.transform_stamp = 0;
        machine.transform_dirty = 1;
        if ((state.flags & cached_piece) != 0)
            machine.draw_count = 0;
    }
}

int32_t
cob_read_script_short(const calls::PieceTable& table, uint32_t piece, uint32_t axis) noexcept {
    if (piece >= table.pieces.size())
        return 0;
    const auto& state = table.pieces[piece];
    return oa::sim::script_vm::piece_angle(axis, state.pitch, state.heading, state.bank);
}

void sim_set_yard_bit(const ValueWorld& world, KingdomsUnit& unit, int32_t value) {
    const auto& hooks = world.footprint;
    if (!required(world.clear, "map_footprint_clear_of_units")(unit, value, world.grid, hooks))
        return;
    unit.script_bits = static_cast<uint8_t>(
        (unit.script_bits & ~map::script_bit_yard_low) | ((static_cast<uint32_t>(value) & 1U) << 2)
    );
    unit.flags |= map::unit_footprint_pending;
    required(world.stamp, "map_stamp_footprint")(unit, world.grid, hooks);
    required(hooks.refresh_window, "refresh_window")(
        hooks.context,
        packed(unit.cell[0], unit.cell[1]),
        packed(unit.footprint_x, unit.footprint_z)
    );
}

int32_t cob_query_unit_value(
    const ValueWorld& world, KingdomsUnit& unit, int32_t selector, int32_t first, int32_t second
) {
    auto direction = world.direction;
    const us::UnitValueServices services{
        &direction,
        [](void*, const ValueWorld* game, KingdomsUnit* owner, uint32_t piece) {
            return required(game->piece_world, "piece_world_position")(
                *owner, game->table, static_cast<int32_t>(piece)
            );
        },
        [](void* context, int32_t x, int32_t z) {
            return required(*static_cast<decltype(direction)*>(context), "direction")(x, z);
        },
        [](void*, int32_t x, int32_t z) {
            return oa::base::game_math::distance(x, z, oa::base::game_math::SumOfSquares{});
        },
        [](void*, const ValueWorld* game, int32_t x, int32_t z) {
            return required(game->ground, "map_ground_height")(
                *required(game->grid.game, "game"),
                {game->grid.plots, game->plot_count},
                {.x = x, .z = z}
            );
        },
        nullptr,
        nullptr,
        read_extra,
        nullptr
    };
    return us::unit_script_get_value(
        &world, &unit, selector, first, second, services, unit_fields(), definition_fields()
    );
}

void cob_set_unit_value(
    const ValueWorld& world, KingdomsUnit& unit, int32_t selector, int32_t value
) {
    const us::UnitValueServices services{
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        [](void*, const ValueWorld* game, KingdomsUnit* owner, uint8_t mask, bool enabled) {
            required(game->activity, "net_send_unit_activity")(*owner, mask, enabled, game->orders);
        },
        [](void*, const ValueWorld* game, KingdomsUnit* owner, int32_t request) {
            sim_set_yard_bit(*game, *owner, request);
        },
        nullptr,
        write_extra
    };
    us::unit_script_set_value(&world, &unit, selector, value, services, unit_fields());
}

} // namespace oa::kingdoms::sim::script::values
