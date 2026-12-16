// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Order text and the checks an order makes on a unit.

#include "oa/kingdoms/sim/orders/order_text.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/orders.hpp"
#include "unit_callback.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/sim/unit_events/carry.hpp"
#include "oa/sim/unit_tests_shared.hpp"
#include "oa/sim/unit_tests_shared/script.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <utility>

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

[[nodiscard]] int32_t signed_high_half(int32_t value) noexcept {
    return static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(value) >> 16));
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
        hooks.choice.context,
        script,
        append_order,
        unit,
        nullptr,
        nullptr,
        slot,
        count,
        0,
        0,
        nullptr,
        nullptr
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

uint8_t* callbacks::goal_link(const GoalStore* goals, oa_ref32 token) noexcept {
    const auto goal = token & ~flying;
    if (!goals || !goals->bytes || !goals->in_use || !goal || goal > goals->slot_count ||
        !goals->in_use[goal - 1])
        bad_index("unit callbacks");
    return goals->bytes + static_cast<size_t>(goal - 1) * goal_slot_bytes +
           offsetof(map::FlyingGoal, block_after_unit);
}

UnitCallbackNode callbacks::read(
    std::span<const KingdomsOrder> orders, const GoalStore* goals, oa_ref32 token
) noexcept {
    if (token & flying) {
        UnitCallbackNode link{};
        std::memcpy(&link, goal_link(goals, token), sizeof link);
        return link;
    }
    if (token >= orders.size())
        bad_index("unit callbacks");
    const auto& order = orders[token];
    return {order.callback_method, order.target, order.link_next, order.self};
}

void notify_unit_callbacks(
    const KingdomsUnit& unit,
    std::span<const KingdomsOrder> orders,
    int32_t code,
    void* context,
    void (*notify)(void*, oa_ref32, int32_t),
    const GoalStore* goals
) noexcept {
    // A notification can change the current link's successor.
    for (oa_ref32 link = unit.callback_list; link;
         link = callbacks::read(orders, goals, link).extra) {
        const oa_ref32 object = callbacks::read(orders, goals, link).tail;
        if (object == 0)
            continue;
        if (notify == nullptr)
            missing_call("unit callback");
        notify(context, object, code);
    }
}

int32_t can_repair_target(
    const KingdomsUnit& builder,
    const KingdomsUnitDef& builder_def,
    const KingdomsPlayer& builder_seat,
    const KingdomsUnit* target,
    const KingdomsUnitDef* target_def,
    const KingdomsPlayer* target_seat,
    uint8_t sea_level
) noexcept {
    if (target == nullptr || target == &builder)
        return 0;
    if (target_def == nullptr)
        bad_index("unit definition");
    if (target_seat == nullptr)
        bad_index("seat");
    if ((target->flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (target->flags & order_refuses_unit) ||
        !zero_or_unordered(target->build_remaining))
        return 0;
    if (target_seat->index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        return 0;

    struct RepairFields {
        uint32_t target_health;
        uint32_t target_max_health;
        int32_t target_height;
        int32_t target_y;
        int32_t source_waterline;
        uint8_t sea_level;
    };

    const RepairFields fields{
        static_cast<uint32_t>(static_cast<int32_t>(target->health)),
        target_def->max_damage,
        signed_high_half(target_def->extent_or_model),
        signed_high_half(target->pos_y),
        builder_def.max_water_depth,
        sea_level
    };
    return oa::sim::unit_tests_shared::can_repair_target(
               fields,
               {
                   .can_repair = (builder_def.capability_flags & OA_KINGDOMS_CAP_BUILDER) != 0,
                   .aircraft = (builder_def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0,
                   .amphibious = (builder_def.trait_flags & OA_KINGDOMS_TRAIT_AMPHIBIOUS) != 0,
                   .target_allowed = (target->flags & occupy_bits) == occupy_ready &&
                                     builder_seat.allied[target_seat->index] != 0,
               }
           )
               ? 1
               : 0;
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

KingdomsUnit*
find_placed_unit(const char* name, const PlacedUnits& placed, const KingdomsUnit* after) noexcept {
    if (placed.count <= 0)
        return nullptr;
    const auto count = static_cast<std::size_t>(placed.count);
    if (count > placed.rows.size() || count > placed.units.size())
        bad_index("mission placements");
    const auto text = [&](oa_ref32 ref) -> const char* {
        if (!ref)
            return nullptr;
        if (ref >= placed.names.size())
            bad_index("placement names");
        return placed.names[ref];
    };

    struct Table {
        std::span<const MissionPlacement> schema;
        std::span<KingdomsUnit* const> units;
        int32_t count;
    };

    const Table table{placed.rows, placed.units, placed.count};
    return oa::sim::unit_tests_shared::find_script_unit(
        table, name, after, [&](const MissionPlacement& row) {
            return std::pair{text(row.identifier), text(row.unit_name)};
        }
    );
}

namespace {

constexpr uint32_t selectable_bit = 0x20u;
constexpr uint32_t move_command = 2;
constexpr uint32_t attack_command = 3;
constexpr uint32_t unload_command = 5;
constexpr uint32_t guard_command = 7;
constexpr uint32_t patrol_command = 9;
constexpr int32_t attack_move = -1;
constexpr int32_t mobile_build_count = 1;
constexpr int32_t no_piece = -1;
constexpr int32_t mark_carry = 1;
constexpr int32_t destruct = 1;
constexpr int32_t reclaim_area = 1;
constexpr uint32_t move_shift = 16;
constexpr uint32_t fire_shift = 18;
constexpr uint32_t standing_mask = OA_KINGDOMS_UNIT_MOVE_ORDER | OA_KINGDOMS_UNIT_FIRE_ORDER;

using oa::sim::unit_tests_shared::DecimalNumbers;
using oa::sim::unit_tests_shared::ScriptEffect;
using CommandFields = oa::sim::unit_tests_shared::ArgumentReader<DecimalNumbers>;

/// Applies a standing move and fire pair, or the single fire mode if the pair is invalid.
void standing_orders(KingdomsUnit& unit, OrderArguments args) noexcept {
    int32_t move{}, fire{};
    if (!args.integer(move) || move < 0 || move > standing_mode_two)
        return;
    if (!args.integer(fire) || fire < 0 || fire > standing_mode_two) {
        set_standing_fire_order(&unit, move);
        return;
    }
    unit.flags = (unit.flags & ~standing_mask) | (static_cast<uint32_t>(move) << move_shift) |
                 (static_cast<uint32_t>(fire) << fire_shift);
}

} // namespace

void sim_parse_order_text(
    const OrderTextHooks& hooks,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    std::span<const int16_t> build_ids,
    const char* text,
    const PlacedUnits& placed,
    int32_t mission_scale
) noexcept {
    const auto named = [&](const char* name) {
        if (!hooks.choice.script_index)
            missing_call("script_index");
        return hooks.choice.script_index(hooks.choice.context, name);
    };
    const auto type_id = [&](const char* name) {
        if (!hooks.find_unit_type_id)
            missing_call("find_unit_type_id");
        return hooks.find_unit_type_id(hooks.choice.context, name);
    };
    const auto queue = [&](uint8_t script,
                           KingdomsUnit* target = nullptr,
                           const OrderPoint* point = nullptr,
                           int32_t value = 0,
                           int32_t count = 0,
                           const OrderPoint* first = nullptr,
                           const OrderPoint* last = nullptr) {
        if (!hooks.issue_order)
            missing_call("issue_order");
        hooks.issue_order(
            hooks.choice.context,
            script,
            append_order,
            unit,
            target,
            point,
            value,
            count,
            0,
            first ? reclaim_area : 0,
            first,
            last
        );
    };
    const auto command = [&](KingdomsUnit& actor, char letter, CommandFields fields) {
        OrderArguments args{fields.at};
        char name[oa::sim::unit_tests_shared::token_bytes]{};
        OrderPoint point{};
        const auto chosen = [&](uint32_t code,
                                KingdomsUnit* target,
                                const OrderPoint* where,
                                int32_t value = 0,
                                int32_t count = 0) {
            const uint8_t script = hooks.choose(code, actor, target, where);
            if (!script)
                return ScriptEffect::none;
            queue(script, target, where, value, count);
            if (code == patrol_command || (code == attack_command && where))
                return ScriptEffect::explicit_selection;
            return ScriptEffect::ordered;
        };
        switch (letter) {
        case 'a':
        case 'A':
            if (args.point(point, mission_scale))
                return chosen(attack_command, nullptr, &point);
            if (fields.name(name).read == 0)
                break;
            if (const uint16_t type = type_id(name)) {
                queue(named("ATTACKUTYPE"), nullptr, nullptr, type);
                return ScriptEffect::ordered;
            }
            if (auto* target = find_placed_unit(name, placed, nullptr))
                return chosen(attack_command, target, nullptr);
            break;
        case 'b':
        case 'B': {
            if (*fields.at == 'w' || *fields.at == 'W') {
                issue_weapon_order(hooks, actor, fields.at - 1);
                break;
            }
            int32_t count = default_build_count;
            if (fields.name(name).integer(count).read == 0)
                break;
            if (!actor.motion) {
                if (const uint16_t type = type_id(name)) {
                    queue(named("BUILDINGBUILD"), nullptr, nullptr, type, count);
                    return ScriptEffect::ordered;
                }
                break;
            }
            if (fields.stopped || !OrderArguments{fields.at}.point(point, mission_scale))
                break;
            const uint16_t type = type_id(name);
            if (type && build_list_has_type(definition, build_ids, type)) {
                const bool flies = (definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
                queue(
                    named(flies ? "VTOL_MobileBuild" : "MOBILEBUILD"),
                    nullptr,
                    &point,
                    type,
                    mobile_build_count
                );
                return ScriptEffect::ordered;
            }
            break;
        }
        case 'c':
        case 'C':
            if (definition.cloak_cost > 0.0f)
                actor.flags |= OA_KINGDOMS_UNIT_CLOAKED;
            break;
        case 'd':
        case 'D':
            queue(named("SELFDESTRUCTFG"), nullptr, nullptr, destruct);
            return ScriptEffect::explicit_selection;
        case 'g':
        case 'G':
        case 'i':
        case 'I': {
            if (fields.name(name).read == 0)
                break;
            auto* target = find_placed_unit(name, placed, nullptr);
            if (!target)
                break;
            if (letter == 'g' || letter == 'G')
                return chosen(guard_command, target, nullptr);
            if (!hooks.send_carry_link)
                missing_call("send_carry_link");
            hooks.send_carry_link(hooks.choice.context, actor, *target, no_piece, 0, mark_carry);
            break;
        }
        case 'm':
        case 'M': {
            const bool attack = *fields.at == 'a' || *fields.at == 'A';
            if (attack)
                args.remaining.remove_prefix(1);
            if (args.point(point, mission_scale))
                return chosen(move_command, nullptr, &point, 0, attack ? attack_move : 0);
            break;
        }
        case 'o':
        case 'O':
            standing_orders(actor, args);
            break;
        case 'p':
        case 'P': {
            if (!args.point(point, mission_scale))
                break;
            int32_t dwell{};
            (void)args.ticks(dwell);
            return chosen(patrol_command, nullptr, &point, dwell);
        }
        case 'r':
        case 'R': {
            if (!args.point(point, mission_scale))
                break;
            float x{}, z{};
            if (!args.number(x))
                return chosen(reclaim_command, nullptr, &point);
            if (!args.number(z))
                break;
            const OrderPoint last{scale_coord(x, mission_scale), 0, scale_coord(z, mission_scale)};
            if (const uint8_t script = hooks.choose(reclaim_command, actor, nullptr, nullptr)) {
                queue(script, nullptr, nullptr, 0, 0, &point, &last);
                return ScriptEffect::ordered;
            }
            break;
        }
        case 's':
        case 'S':
            queue(named("MAKESELECTABLE"));
            return ScriptEffect::explicit_selection;
        case 'u':
        case 'U':
            if (args.point(point, mission_scale))
                return chosen(unload_command, nullptr, &point);
            break;
        case 'v':
        case 'V': {
            float level{};
            if (args.number(level))
                actor.level_override = level;
            break;
        }
        case 'w':
        case 'W': {
            if (*fields.at == 'a' || *fields.at == 'A') {
                ++fields.at;
                auto* target = fields.name(name, false).read
                                   ? find_placed_unit(name, placed, nullptr)
                                   : &actor;
                if (!target)
                    break;
                queue(named("WAITFORATTACK"), target);
            } else {
                int32_t duration{}, radius{};
                if (!args.ticks(duration))
                    break;
                (void)args.integer(radius);
                const uint32_t scaled =
                    static_cast<uint32_t>(radius) * static_cast<uint32_t>(mission_scale);
                queue(named("WAIT"), nullptr, nullptr, duration, static_cast<int32_t>(scaled));
            }
            return ScriptEffect::ordered;
        }
        default:
            break;
        }
        return ScriptEffect::none;
    };
    oa::sim::unit_tests_shared::run_unit_script<DecimalNumbers>(
        unit,
        text,
        selectable_bit,
        oa::sim::unit_tests_shared::LongCommand::skip,
        command,
        [&](KingdomsUnit&) { queue(named("MAKESELECTABLE")); }
    );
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
    const KingdomsUnit& transport,
    const KingdomsUnitDef& transport_def,
    const KingdomsPlayer& transport_seat,
    const KingdomsUnit* cargo,
    const KingdomsUnitDef* cargo_def,
    const KingdomsPlayer* cargo_seat,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsUnitDef> definitions,
    uint8_t sea_level,
    oa_ref32 first
) noexcept {
    const auto ready = [](const KingdomsUnit& unit) {
        constexpr uint8_t unavailable = 0x10;
        return (unit.flags & (OA_KINGDOMS_UNIT_ALIVE | order_refuses_unit)) ==
                   OA_KINGDOMS_UNIT_ALIVE &&
               zero_or_unordered(unit.build_remaining) && !(unit.activity & unavailable);
    };
    if (!ready(transport) || !cargo || cargo == &transport || !ready(*cargo))
        return 0;
    if (!cargo_def || !cargo_seat)
        bad_index("cargo");
    if (cargo_seat != &transport_seat || !transport_seat.occupied ||
        (transport_seat.status != 1 && transport_seat.status != 2))
        return 0;

    struct LoadFields {
        int32_t loaded_count;
        uint16_t source_capacity;
        bool target_present;
        uint16_t target_footprint;
        uint16_t source_size;
        int16_t target_waterline;
        int32_t target_y_offset;
        int32_t target_y;
        uint8_t sea_level;
        float target_progress;
    };

    const LoadFields fields{
        util_count_children(transport, units, first),
        transport_def.transport_capacity,
        cargo->motion != 0,
        cargo_def->transported_size,
        transport_def.transport_size,
        cargo_def->min_water_depth,
        cargo_def->extent_or_model,
        cargo->pos_y,
        sea_level,
        cargo->build_remaining
    };
    constexpr uint32_t airborne = 2;
    const oa::sim::unit_tests_shared::LoadRules rules{
        .can_load = (transport_def.capability_flags & OA_KINGDOMS_CAP_CAN_TRANSPORT) != 0,
        .aircraft = (transport_def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0,
        .target_allowed = (cargo_def->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0 &&
                          (cargo_def->capability_flags & OA_KINGDOMS_CAP_CANT_TRANSPORT) == 0 &&
                          (cargo->flags & occupy_bits) != airborne,
    };
    if (!oa::sim::unit_tests_shared::can_load_target(fields, rules))
        return 0;
    const auto occupied = carried_cargo_size(transport, units, definitions, first);
    const auto total = static_cast<uint32_t>(occupied) + cargo_def->transported_size;
    return static_cast<int32_t>(total) <= transport_def.transport_size_capacity;
}

} // namespace oa::kingdoms::sim::orders
