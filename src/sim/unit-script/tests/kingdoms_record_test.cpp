// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared get, set and carry walk over the Kingdoms unit record. The
// record's own masks, changed word and slot chain are passed in. Nothing
// from the other game is linked.

#include "oa/kingdoms/core/unit.h"
#include "oa/sim/unit_script.hpp"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>

namespace us = oa::sim::unit_script;
namespace kg = oa::kingdoms;

namespace kingdoms_record {

struct World {
    kg::KingdomsUnit* units{};
    uint32_t unit_slot_count{};
};

inline const kg::KingdomsUnit* world_unit(const World* world, uint32_t slot) {
    if (world == nullptr || world->units == nullptr || slot == 0 || slot >= world->unit_slot_count)
        return nullptr;
    return &world->units[slot];
}

inline const kg::KingdomsUnit* world_unit_at(const World* world, uint32_t slot) {
    return world_unit(world, slot);
}

inline const kg::KingdomsUnitDef* world_unit_def_of(const World*, const kg::KingdomsUnit*) {
    static kg::KingdomsUnitDef def{};
    def.max_damage = 400;
    return &def;
}

struct GetPast {
    template <class WorldT, class Unit>
    [[nodiscard]] int32_t
    operator()(WorldT*, const Unit*, int32_t selector, int32_t, int32_t) const noexcept {
        return selector == 24 ? 41 : 0;
    }
};

struct SetPast {
    int* wrote{};

    template <class WorldT, class Unit>
    void operator()(WorldT*, Unit*, int32_t selector, int32_t value) const noexcept {
        if (selector == 21 && wrote != nullptr)
            *wrote = value;
    }
};

} // namespace kingdoms_record

namespace {

us::UnitValueFields<kg::KingdomsUnit, uint32_t> fields_of() {
    us::UnitValueFields<kg::KingdomsUnit, uint32_t> fields;
    fields.flags = &kg::KingdomsUnit::flags;
    fields.live_mask = OA_KINGDOMS_UNIT_ALIVE;
    fields.move_order_mask = OA_KINGDOMS_UNIT_MOVE_ORDER;
    fields.move_order_shift = 16;
    fields.fire_order_mask = OA_KINGDOMS_UNIT_FIRE_ORDER;
    fields.fire_order_shift = 18;
    fields.activity = &kg::KingdomsUnit::activity;
    fields.script_bits = &kg::KingdomsUnit::script_bits;
    fields.changed = &kg::KingdomsUnit::dirty_bits;
    fields.changed_bit = OA_KINGDOMS_UNIT_SCRIPT_DIRTY;
    fields.health = &kg::KingdomsUnit::health;
    fields.build_remaining = &kg::KingdomsUnit::build_remaining;
    fields.heading = &kg::KingdomsUnit::heading;
    fields.pos_x = &kg::KingdomsUnit::pos_x;
    fields.pos_y = &kg::KingdomsUnit::pos_y;
    fields.pos_z = &kg::KingdomsUnit::pos_z;
    return fields;
}

void kingdoms_record_reads_and_writes() {
    // A script can own a packed array at an odd address.
    struct alignas(uint32_t) Storage {
        uint8_t prefix{};
        kg::KingdomsUnit records[4]{};
    } storage;

    static_assert(offsetof(Storage, records) == 1);
    auto& units = storage.records;
    kingdoms_record::World world{units, 4};
    units[1].slot_index = 11;
    units[1].pos_x = 0x00100000;
    units[1].pos_z = 0x00300000;
    units[1].health = 100;
    units[1].chain = 2;
    units[2].chain_next = 3;
    units[2].slot_index = 77;
    units[3].slot_index = 9;
    units[3].carrier = 1;

    int wrote = 0;
    using Services = us::UnitValueServices<
        std::nullptr_t,
        std::nullptr_t,
        std::nullptr_t,
        std::nullptr_t,
        kingdoms_record::GetPast,
        kingdoms_record::SetPast>;
    const Services services{
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        {},
        kingdoms_record::SetPast{&wrote}
    };
    const auto fields = fields_of();
    const us::UnitDefFields<kg::KingdomsUnitDef> defs{
        &kg::KingdomsUnitDef::max_damage, nullptr, true
    };
    const auto get = [&](int32_t selector, int32_t argument = 0) {
        return us::unit_script_get_value(
            &world, &units[1], selector, argument, 0, services, fields, defs
        );
    };
    const auto set = [&](int32_t selector, int32_t value) {
        us::unit_script_set_value(&world, &units[1], selector, value, services, fields);
    };

    units[1].flags = OA_KINGDOMS_UNIT_DYING;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::unit_xz), 1) == 0);
    units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::unit_xz), 1) == 0x00100030);

    units[1].flags = 2u << 16;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::standing_move_orders)) == 2);
    units[1].flags = 1u << 18;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::standing_fire_orders)) == 1);

    units[1].script_bits = 0x04;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::yard_open)) == 1);
    units[1].script_bits = 0x08;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::yard_open)) == 0);

    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::health)) == 25);
    units[1].health = -100;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::health)) == -25);
    units[1].health = 100;
    units[1].build_remaining = 0.25f;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::build_percent_left)) == 25);
    OA_CHECK(get(24) == 41);

    units[1].script_bits = 0;
    units[1].dirty_bits = 0x10000u;
    set(static_cast<int32_t>(us::UnitValue::in_build_stance), 1);
    set(static_cast<int32_t>(us::UnitValue::in_build_stance), 1);
    OA_CHECK(units[1].script_bits == 1);
    OA_CHECK(units[1].dirty_bits == (0x10000u | OA_KINGDOMS_UNIT_SCRIPT_DIRTY));

    units[1].dirty_bits = 0;
    wrote = 0;
    set(21, 9);
    OA_CHECK(wrote == 9);
    OA_CHECK(units[1].dirty_bits == OA_KINGDOMS_UNIT_SCRIPT_DIRTY);

    const auto first = [](const kingdoms_record::World* held, const kg::KingdomsUnit* unit) {
        return kingdoms_record::world_unit(held, unit->chain);
    };
    const auto next = [](const kingdoms_record::World* held, const kg::KingdomsUnit* unit) {
        return kingdoms_record::world_unit(held, unit->chain_next);
    };
    const auto parent = [](const kingdoms_record::World* held, const kg::KingdomsUnit* unit) {
        return kingdoms_record::world_unit(held, unit->carrier);
    };
    const auto id_of = [](const kg::KingdomsUnit* unit) {
        return static_cast<uint32_t>(unit->slot_index);
    };
    OA_CHECK(us::unit_script_is_carrying(&world, &units[1], 77, first, next, id_of) == 1);
    OA_CHECK(us::unit_script_is_carrying(&world, &units[1], 5, first, next, id_of) == 0);
    OA_CHECK(us::unit_script_carrier_id(&world, &units[3], parent, id_of) == 11);
    units[3].chain_next = 2;
    OA_CHECK(us::unit_script_is_carrying(&world, &units[1], 8, first, next, id_of) == 0);
}

} // namespace

int main() {
    kingdoms_record_reads_and_writes();
    return oa::test::check_exit_status();
}
