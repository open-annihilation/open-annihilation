// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Order text and the checks an order makes on a unit.

#include "oa/kingdoms/sim/orders/order_text.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/orders.hpp"
#include "oa/sim/unit_events/carry.hpp"
#include "oa/sim/unit_tests_shared/script.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>

namespace oa::kingdoms::sim::orders {
namespace {

/// Map units in one world unit. A coordinate is multiplied by this, then
/// truncated toward zero.
constexpr double position_units = 65536.0;

/// Ticks in one second of a height or a wait time.
constexpr double time_units = 30.0;

/// Flag bits kept by standing fire mode 2. Bits 17, 18, and 20 are cleared.
constexpr uint32_t standing_keep_mode_two = 0xffe9ffffu;

/// Move 1, fire 2, and unit order 2.
constexpr uint32_t standing_set_mode_two = 0x290000u;

/// Flag bits kept by standing fire mode 1. Bits 16, 17, 18, and 21 are cleared.
constexpr uint32_t standing_keep_mode_one = 0xffd8ffffu;

/// Fire 2 and unit order 1.
constexpr uint32_t standing_set_mode_one = 0x180000u;

/// Clears move, fire, and unit order. Every other flag bit is kept.
constexpr uint32_t standing_keep_mode_other = 0xffc0ffffu;

/// Mode value that selects the second standing fire pattern.
constexpr int32_t standing_mode_two = 2;

/// Mode value that selects the first standing fire pattern.
constexpr int32_t standing_mode_one = 1;

/// Low two flag bits. They are the occupy kind stored on the unit.
constexpr uint32_t occupy_bits = 3u;

/// Occupy kind a lift requires.
constexpr uint32_t occupy_ready = 1u;

/// An order refuses the unit while this flag bit is set.
constexpr uint32_t order_refuses_unit = 0x1000u;

constexpr int32_t default_build_count = 1;
constexpr int32_t append_order = 1;
constexpr uint32_t reclaim_command = 12;

[[noreturn]] void missing_call(const char* name) noexcept {
    std::fprintf(stderr, "missing call: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

[[noreturn]] void bad_index(const char* name) noexcept {
    std::fprintf(stderr, "bad index: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

/// Match links advance by a whole unit record. The order tables can also
/// supply links already resolved to slots, with zero reserved for no link.
template <class Contribution>
int32_t cargo_total(
    const KingdomsUnit& carrier,
    std::span<const KingdomsUnit> units,
    oa_ref32 first,
    Contribution contribution
) noexcept {
    constexpr uint32_t stride = sizeof(KingdomsUnit);
    const oa_ref32 self = first ? first + static_cast<uint32_t>(&carrier - units.data()) * stride
                                : carrier.slot_index;
    auto resolve = [units, first](oa_ref32 link) -> const KingdomsUnit* {
        if (link == 0)
            return nullptr;
        if (first) {
            const uint32_t delta = link - first;
            if (link < first || delta % stride != 0)
                bad_index("carried units");
            link = delta / stride;
        }
        if (link >= units.size())
            bad_index("carried units");
        return &units[link];
    };
    return oa::sim::unit_events::attached_child_count(
        self,
        carrier.chain,
        resolve,
        [](const KingdomsUnit& child) { return child.carrier; },
        [](const KingdomsUnit& child) { return child.chain_next; },
        std::nullopt,
        contribution
    );
}

/// True when `value` is zero, with either sign, or is not a number.
[[nodiscard]] bool zero_or_unordered(float value) noexcept {
    return value == 0.0f || std::isnan(value);
}

[[nodiscard]] int32_t scale_coord(float value, int32_t mission_scale) noexcept {
    const int32_t truncated =
        oa::base::game_math::truncate_low32(static_cast<double>(value) * position_units);
    return static_cast<int32_t>(
        static_cast<uint32_t>(truncated) * static_cast<uint32_t>(mission_scale)
    );
}

/// True when `value` is zero, with either sign, or is not a number.
[[nodiscard]] bool zero_sets_c3(float value) noexcept {
    return value == 0.0f || std::isnan(value);
}

[[nodiscard]] int32_t signed_high_half(int32_t value) noexcept {
    return static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(value) >> 16));
}

[[nodiscard]] int32_t target_rise(const KingdomsUnit& target, const KingdomsUnitDef& def) noexcept {
    return signed_high_half(def.extent_or_model) + signed_high_half(target.pos_y);
}

} // namespace

bool OrderArguments::integer(int32_t& value) noexcept {
    return oa::sim::unit_tests_shared::scan_integer(remaining, value);
}

bool OrderArguments::number(float& value) noexcept {
    return oa::sim::unit_tests_shared::scan_decimal(remaining, value);
}

bool OrderArguments::point(OrderPoint& value, int32_t mission_scale) noexcept {
    float x{}, z{};
    if (!number(x) || !number(z))
        return false;
    value = {scale_coord(x, mission_scale), 0, scale_coord(z, mission_scale)};
    return true;
}

bool OrderArguments::ticks(int32_t& value) noexcept {
    float seconds{};
    if (!number(seconds))
        return false;
    value = oa::base::game_math::truncate_low32(static_cast<double>(seconds) * time_units);
    return true;
}

std::string_view OrderArguments::name(bool allow_underscore) noexcept {
    return oa::sim::unit_tests_shared::scan_name(remaining, allow_underscore);
}

uint8_t OrderTextHooks::choose(
    uint32_t command, KingdomsUnit& unit, KingdomsUnit* target, const OrderPoint* point
) const noexcept {
    const bool skip_sight = command == reclaim_command && point != nullptr;
    return sim_choose_order_script(
        choice, game, view, assist, command, unit, target, point, skip_sight
    );
}

void issue_weapon_order(
    const OrderTextHooks& hooks, KingdomsUnit& unit, std::string_view token
) noexcept {
    if (token.size() < 3 || (token[0] != 'b' && token[0] != 'B') ||
        (token[1] != 'w' && token[1] != 'W'))
        return;
    const char selector = token[2];
    if (selector != ' ' && (selector < '1' || selector > '3'))
        return;
    const int32_t slot = selector == ' ' ? 0 : selector - '1';
    int32_t count = default_build_count;
    (void)OrderArguments{token.substr(3)}.integer(count);
    if (!hooks.choice.script_index)
        missing_call("script_index");
    const uint8_t script = hooks.choice.script_index(hooks.choice.context, "BUILDWEAPON");
    if (!hooks.issue_order)
        missing_call("issue_order");
    hooks.issue_order(
        script, append_order, unit, nullptr, nullptr, slot, count, 0, 0, nullptr, nullptr
    );
}

int32_t build_list_has_type(
    const KingdomsUnitDef& definition, std::span<const int16_t> build_ids, int32_t type_id
) noexcept {
    const int32_t count = static_cast<int32_t>(definition.build_list_a);
    const uint16_t want = static_cast<uint16_t>(type_id);
    for (int32_t index = 0; index < count; ++index) {
        if (static_cast<std::size_t>(index) >= build_ids.size())
            bad_index("build list");
        if (static_cast<uint16_t>(build_ids[static_cast<std::size_t>(index)]) == want)
            return 1;
    }
    return 0;
}

void set_standing_fire_order(KingdomsUnit* unit, int32_t mode) noexcept {
    if (unit == nullptr)
        return;
    if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return;
    if (mode == standing_mode_two)
        unit->flags = (unit->flags & standing_keep_mode_two) | standing_set_mode_two;
    else if (mode == standing_mode_one)
        unit->flags = (unit->flags & standing_keep_mode_one) | standing_set_mode_one;
    else
        unit->flags &= standing_keep_mode_other;
}

void notify_unit_callbacks(
    const KingdomsUnit& unit,
    std::span<const UnitCallbackNode> nodes,
    int32_t code,
    void (*notify)(oa_ref32, int32_t)
) noexcept {
    for (oa_ref32 link = unit.callback_list; link != 0; link = nodes[link].next) {
        if (link >= nodes.size())
            bad_index("unit callbacks");
        const oa_ref32 object = nodes[link].object;
        if (object == 0)
            continue;
        if (notify == nullptr)
            missing_call("unit callback");
        notify(object, code);
    }
}

int32_t carrier_may_lift(
    const KingdomsUnit& carrier,
    const KingdomsUnitDef& carrier_def,
    const KingdomsPlayer& carrier_seat,
    const KingdomsUnit* target,
    const KingdomsUnitDef* target_def,
    const KingdomsPlayer* target_seat,
    uint8_t sea_level
) noexcept {
    if (target == nullptr || target == &carrier)
        return 0;
    if (target_def == nullptr)
        bad_index("unit definition");
    if (target_seat == nullptr)
        bad_index("seat");
    if ((target->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return 0;
    if ((target->flags & order_refuses_unit) != 0)
        return 0;
    if (!zero_sets_c3(target->build_remaining))
        return 0;
    if ((carrier_def.capability_flags & OA_KINGDOMS_CAP_BUILDER) == 0)
        return 0;
    const uint32_t health = static_cast<uint32_t>(static_cast<int32_t>(target->health));
    if (health == target_def->max_damage)
        return 0;
    if ((target->flags & occupy_bits) != occupy_ready)
        return 0;
    if (target_seat->index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        return 0;
    if (carrier_seat.allied[target_seat->index] == 0)
        return 0;
    const bool water = (carrier_def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    const bool amphibious = (carrier_def.trait_flags & OA_KINGDOMS_TRAIT_AMPHIBIOUS) != 0;
    const int32_t rise = target_rise(*target, *target_def);
    if (water && !amphibious) {
        if (rise < static_cast<int32_t>(sea_level))
            return 0;
    }
    if (!water) {
        const int32_t floor =
            static_cast<int32_t>(sea_level) - static_cast<int32_t>(carrier_def.max_water_depth);
        if (rise < floor)
            return 0;
    }
    return 1;
}

int32_t unfinished_build_target(
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const KingdomsPlayer& seat,
    const KingdomsUnit* target,
    const KingdomsPlayer* target_seat,
    std::span<const int16_t> build_ids
) noexcept {
    if (target == nullptr || target == &unit)
        return 0;
    if ((target->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return 0;
    if ((target->flags & order_refuses_unit) != 0)
        return 0;
    if (zero_or_unordered(target->build_remaining))
        return 0;
    if (target_seat != &seat)
        return 0;
    if ((definition.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) == 0)
        return 0;
    if (unit.motion == 0)
        return 0;
    if ((definition.capability_flags & OA_KINGDOMS_CAP_BUILDER_LIMITED) != 0 &&
        build_list_has_type(definition, build_ids, target->type_index) == 0) {
        return 0;
    }
    return 1;
}

KingdomsUnit* find_placed_unit(const char*, const PlacedUnits&, const KingdomsUnit*) noexcept {
    not_implemented("find_placed_unit");
}

void sim_parse_order_text(
    const OrderTextHooks&,
    KingdomsUnit&,
    const KingdomsUnitDef&,
    std::span<const int16_t>,
    const char*,
    const PlacedUnits&,
    int32_t
) noexcept {
    not_implemented("sim_parse_order_text");
}

int32_t can_repair_target(
    const KingdomsUnit&,
    const KingdomsUnitDef&,
    const KingdomsPlayer&,
    const KingdomsUnit*,
    const KingdomsUnitDef*,
    const KingdomsPlayer*,
    uint8_t
) noexcept {
    not_implemented("can_repair_target");
}

int32_t util_count_children(
    const KingdomsUnit& carrier, std::span<const KingdomsUnit> units, oa_ref32 first
) noexcept {
    return cargo_total(carrier, units, first, oa::sim::unit_events::OneChild{});
}

int32_t carried_cargo_size(
    const KingdomsUnit& carrier,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsUnitDef> definitions,
    oa_ref32 first
) noexcept {
    return cargo_total(carrier, units, first, [definitions](const KingdomsUnit& child) {
        if (child.def >= definitions.size())
            bad_index("unit definitions");
        return definitions[child.def].transported_size;
    });
}

int32_t transport_can_load(
    const KingdomsUnit&,
    const KingdomsUnitDef&,
    const KingdomsPlayer&,
    const KingdomsUnit*,
    const KingdomsUnitDef*,
    const KingdomsPlayer*,
    std::span<const KingdomsUnit>,
    std::span<const KingdomsUnitDef>,
    uint8_t
) noexcept {
    not_implemented("transport_can_load");
}

} // namespace oa::kingdoms::sim::orders
