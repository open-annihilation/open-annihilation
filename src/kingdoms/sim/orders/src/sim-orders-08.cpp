// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Units gathered near a point, the build drawn from that picture, and the cell class.

#include "oa/kingdoms/sim/orders/nearby_units.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/map/search.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/orders/builder_squads.hpp"
#include "oa/kingdoms/sim/orders/seat_grids.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::orders {
namespace {

/// Held unit. The unit record does not name this flag yet.
constexpr uint32_t k_unit_held = 0x1000u;

/// Low two flag bits. 1 is ground and 2 is air.
constexpr uint32_t k_occupy_mask = 3u;
constexpr uint32_t k_occupy_ground = 1u;
constexpr uint32_t k_occupy_air = 2u;

/// Activity low bit kept by the yard gather.
constexpr uint32_t k_activity_yard = 0x1u;

/// Activity bit a weapon nibble of 4 rejects.
constexpr uint32_t k_activity_nibble = 0x10u;

/// Capability bit that rejects the hold behavior. The unit record does not name it yet.
constexpr uint32_t k_capability_blocks_hold = 0x100000u;

/// Weapon flag nibble that gates the paralyze and activity tests.
constexpr uint32_t k_weapon_nibble_gate = 4u;
constexpr uint32_t k_weapon_nibble_mask = 0xfu;

/// Weapon flag bits that require, or reject, an air occupant.
constexpr uint32_t k_weapon_require_air = 0x4000u;
constexpr uint32_t k_weapon_reject_air = 0x8000u;

/// Motion marks. Bit 0x800 selects the road scale. Bit 0x1000 selects the water scale.
constexpr uint16_t k_motion_road = 0x800u;
constexpr uint16_t k_motion_water = 0x1000u;

/// Yard byte bit.
constexpr uint8_t k_yard_bit = 0x80u;

/// How many candidates a pick scores.
constexpr int32_t k_pick_attempts = 50;

/// Starting score. A score that is not lower does not win.
constexpr int32_t k_score_none = 0x7fffffff;

/// Largest positive bound a fire-at-will score draws from, before the divisor.
constexpr int32_t k_fire_bound = 0x7fffffff;

/// Weight scale: the product times 100, divided by 10000 toward zero.
constexpr int32_t k_weight_num = 100;
constexpr int32_t k_weight_den = 10000;

/// Heading gap is multiplied by this before the turn divides it.
constexpr int32_t k_heading_scale = 250;

/// A turn at or above this adds no heading term. Zero is raised to 1.
constexpr int32_t k_turn_skip = 1000;
constexpr int32_t k_turn_floor = 1;

/// Scale applied to a road or water turn rate. One part in 65536.
constexpr double k_turn_scale = 1.0 / 65536.0;

/// World shift of a snapped cell.
constexpr int32_t k_cell_shift = 19;

/// Map width shift of the reflected anchor.
constexpr int32_t k_map_shift = 16;

/// Classes packed in one grid word.
constexpr int32_t k_class_row_shift = 3;
constexpr uint32_t k_class_mask = 7u;
constexpr int32_t k_class_span = 4;

/// Margin, in cells, that returns class 5 when the sight bit is clear.
constexpr int32_t k_sight_margin = 1;

/// Extra cells around a class-2 origin that still return class 2.
constexpr int32_t k_class_two_before = 9;
constexpr int32_t k_class_two_after = 8;

/// Gate walk steps.
constexpr int32_t k_gate_inner = 3;

/// Category list that is the unit's own, after the three weapon lists.
constexpr int32_t k_category_self = 3;

/// Score multiplied when the range or the build is not settled.
constexpr int32_t k_score_penalty = 10;

[[noreturn]] void end_named(const char* name) noexcept {
    std::fprintf(stderr, "missing: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

[[noreturn]] void end_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <typename Fn>
Fn* need(Fn* fn, const char* name) {
    if (fn == nullptr) {
        std::fprintf(stderr, "not implemented: %s\n", name);
        std::fflush(stderr);
        std::abort();
    }
    return fn;
}

[[nodiscard]] int32_t add_wrap(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

[[nodiscard]] int32_t sub_wrap(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

[[nodiscard]] int32_t wrap_mul(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) * static_cast<uint32_t>(right));
}

[[nodiscard]] int32_t high_square(int32_t value) noexcept {
    const auto product = static_cast<int64_t>(value) * static_cast<int64_t>(value);
    return static_cast<int32_t>(static_cast<uint64_t>(product) >> 32);
}

/// A score multiplied by the penalty, wrapping in 32 bits.
[[nodiscard]] int32_t penalised(int32_t score) noexcept {
    return static_cast<int32_t>(
        static_cast<uint32_t>(score) * static_cast<uint32_t>(k_score_penalty)
    );
}

[[nodiscard]] int32_t radius_squared(int32_t radius) noexcept {
    return wrap_mul(radius, radius);
}

[[nodiscard]] bool
inside_radius(const KingdomsUnit& unit, const WorldPoint& point, int32_t squared) noexcept {
    const int32_t sum = add_wrap(
        high_square(sub_wrap(point.x, unit.pos_x)), high_square(sub_wrap(point.z, unit.pos_z))
    );
    return sum <= squared;
}

[[nodiscard]] bool listed_unit(const KingdomsUnit& unit) noexcept {
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (unit.flags & k_unit_held) == 0;
}

[[nodiscard]] bool seat_in_range(int32_t seat) noexcept {
    return seat >= 0 && seat < k_seat_count;
}

/// The seat's picture, or null for a seat outside the table or one with no picture.
[[nodiscard]] SeatPicture* picture_or_null(int32_t seat, SeatPicture* const* seats) noexcept {
    if (!seat_in_range(seat))
        return nullptr;
    if (seats == nullptr)
        return nullptr;
    return seats[seat];
}

[[nodiscard]] SeatPicture& picture_at(int32_t seat, SeatPicture* const* seats) noexcept {
    SeatPicture* picture = picture_or_null(seat, seats);
    if (picture == nullptr)
        end_named("seat picture");
    return *picture;
}

[[nodiscard]] const KingdomsUnitDef&
definition_of(const KingdomsUnit& unit, const NearbyHooks& hooks) {
    const KingdomsUnitDef* definition =
        need(hooks.unit_definition, "unit_definition")(hooks.context, unit);
    if (definition == nullptr)
        end_named("unit_definition");
    return *definition;
}

void append_unit(NearbyUnitList& list, KingdomsUnit* unit) noexcept {
    if (list.units == nullptr)
        end_full("nearby units");
    if (static_cast<uint32_t>(list.count) >= static_cast<uint32_t>(list.capacity))
        end_full("nearby units");
    if (list.count >= k_nearby_unit_limit)
        end_full("nearby units");
    list.units[list.count] = unit;
    list.count = add_wrap(list.count, 1);
}

void append_listed(
    const NearbyUnitList& source, const WorldPoint& point, int32_t squared, NearbyUnitList& out
) noexcept {
    if (source.units == nullptr)
        return;
    for (int32_t index = 0; index < source.count; ++index) {
        KingdomsUnit* unit = source.units[index];
        if (unit == nullptr || !listed_unit(*unit) || !inside_radius(*unit, point, squared))
            continue;
        append_unit(out, unit);
    }
}

[[nodiscard]] bool list_empty(const NearbyUnitList& list) noexcept {
    return list.units == nullptr || list.count <= 0;
}

void erase_at(NearbyUnitList& list, int32_t index) noexcept {
    const int32_t last = list.count - 1;
    list.units[index] = list.units[last];
    list.count = last;
}

[[nodiscard]] int32_t draw_bounded(uint32_t& state, int32_t bound) noexcept {
    return static_cast<int32_t>(
        oa::base::game_math::random_bounded(state, static_cast<uint32_t>(bound))
    );
}

[[nodiscard]] int32_t half_toward_zero(int32_t value) noexcept {
    return value / 2;
}

[[nodiscard]] int32_t scaled_turn(uint16_t rate, int32_t multiplier) noexcept {
    const double value = static_cast<double>(static_cast<int32_t>(rate)) *
                         static_cast<double>(multiplier) * k_turn_scale;
    return static_cast<int32_t>(value);
}

[[nodiscard]] bool category_bit(const uint32_t* words, uint16_t category) noexcept {
    if (words == nullptr)
        end_named("category words");
    const uint32_t bit = 1u << (category & 31u);
    return (words[category >> 5] & bit) != 0;
}

[[nodiscard]] bool same_side(const char* left, const char* right) noexcept {
    if (left == nullptr)
        end_named("side text");
    if (right == nullptr)
        end_named("side text");
    for (;;) {
        const auto first_left = static_cast<unsigned char>(left[0]);
        const auto first_right = static_cast<unsigned char>(right[0]);
        if (first_left != first_right)
            return false;
        if (first_left == 0)
            return true;
        const auto second_left = static_cast<unsigned char>(left[1]);
        const auto second_right = static_cast<unsigned char>(right[1]);
        if (second_left != second_right)
            return false;
        if (second_left == 0)
            return true;
        left += 2;
        right += 2;
    }
}

[[nodiscard]] bool yard_on(const NearbyHooks& hooks, const KingdomsUnitDef& definition) {
    const uint8_t* mark = need(hooks.yard_mark, "yard_mark")(hooks.context, definition);
    if (mark == nullptr)
        return false;
    return (*mark & k_yard_bit) != 0;
}

/// True when the value is zero or not a number, as the compare of the build fraction sees it.
[[nodiscard]] bool zero_or_unordered(float value) noexcept {
    return !(value < 0.0f) && !(value > 0.0f);
}

[[nodiscard]] bool ready_target(const KingdomsUnit& unit) noexcept {
    return listed_unit(unit) && zero_or_unordered(unit.build_remaining);
}

[[nodiscard]] int32_t gate_result(
    const map::MapPlot* plot,
    KingdomsUnit* pool_begin,
    KingdomsUnit* pool_end,
    uint8_t seat,
    const NearbyHooks& hooks
) {
    if (plot == nullptr || (plot->marks & plot_mark_gate_list) == 0 || plot->ground_unit == 0)
        return 0;
    if (static_cast<std::ptrdiff_t>(plot->ground_unit) > pool_end - pool_begin)
        return 0;
    const KingdomsUnit* unit = pool_begin + plot->ground_unit;
    if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return 0;
    const KingdomsUnitDef& definition = definition_of(*unit, hooks);
    if ((definition.capability_flags & OA_KINGDOMS_CAP_GATE) == 0)
        return 0;
    if (unit->seat_byte == seat)
        return 4;
    return 3;
}

} // namespace

int32_t read_picture_build_dword(int32_t seat, SeatPicture* const* seats) noexcept {
    return picture_at(seat, seats).build_dword;
}

void sim_insert_sorted(
    int32_t seat,
    const WorldPoint& point,
    int32_t radius,
    int32_t ignored,
    NearbyUnitList& out,
    SeatPicture* const* seats
) noexcept {
    (void)ignored;
    const SeatPicture* picture = picture_or_null(seat, seats);
    if (picture == nullptr)
        return;
    const int32_t squared = radius_squared(radius);
    append_listed(picture->primary, point, squared, out);
    if (picture->second_list_flag == 0 || !list_empty(out))
        return;
    append_listed(picture->second, point, squared, out);
}

void append_third_list_inside_radius(
    int32_t seat,
    const WorldPoint& point,
    int32_t radius,
    int32_t ignored,
    NearbyUnitList& out,
    SeatPicture* const* seats
) noexcept {
    (void)ignored;
    const SeatPicture* picture = picture_or_null(seat, seats);
    if (picture == nullptr)
        return;
    append_listed(picture->third, point, radius_squared(radius), out);
}

int32_t any_unit_inside_radius(
    int32_t seat, const WorldPoint& point, int32_t radius, SeatPicture* const* seats
) noexcept {
    const SeatPicture* picture = picture_or_null(seat, seats);
    if (picture == nullptr)
        return 0;
    const NearbyUnitList& list = picture->primary;
    if (list.units == nullptr)
        return 0;
    const int32_t squared = radius_squared(radius);
    for (int32_t index = 0; index < list.count; ++index) {
        const KingdomsUnit* unit = list.units[index];
        if (unit != nullptr && listed_unit(*unit) && inside_radius(*unit, point, squared))
            return 1;
    }
    return 0;
}

int32_t sum_weights_inside_radius(
    int32_t seat, const WorldPoint& point, int32_t radius, SeatPicture* const* seats
) noexcept {
    const SeatPicture* kept = picture_or_null(seat, seats);
    if (kept == nullptr)
        return 0;
    const SeatPicture& picture = *kept;
    const NearbyUnitList& list = picture.primary;
    if (list.units == nullptr)
        return 0;
    const int32_t squared = radius_squared(radius);
    int32_t sum = 0;
    for (int32_t index = 0; index < list.count; ++index) {
        const KingdomsUnit* unit = list.units[index];
        if (unit == nullptr || !listed_unit(*unit) || !inside_radius(*unit, point, squared))
            continue;
        if (picture.weights == nullptr)
            end_named("picture weights");
        const int32_t weight = picture.weights[unit->type_index];
        sum += weight;
    }
    return sum;
}

void refresh_picture_counts(int32_t seat, SeatPicture** seats, const NearbyHooks& hooks) noexcept {
    SeatPicture* picture = picture_or_null(seat, seats);
    if (picture == nullptr)
        return;
    need(hooks.refresh_counts, "refresh_counts")(hooks.context, *picture);
}

void open_seat_picture(
    int32_t seat, SeatPicture* storage, SeatPicture** seats, const NearbyHooks& hooks
) noexcept {
    if (!seat_in_range(seat))
        end_named("seat picture");
    if (seats == nullptr)
        end_named("seat picture");
    if (storage == nullptr) {
        seats[seat] = nullptr;
        need(hooks.write_priorities, "write_priorities")(hooks.context, nullptr);
        return;
    }
    SeatPicture* kept = need(hooks.init_picture, "init_picture")(hooks.context, *storage, seat);
    seats[seat] = kept;
    need(hooks.write_priorities, "write_priorities")(hooks.context, kept);
}

void close_seat_picture(int32_t seat, SeatPicture** seats) noexcept {
    if (!seat_in_range(seat))
        end_named("seat picture");
    if (seats == nullptr)
        end_named("seat picture");
    SeatPicture* picture = seats[seat];
    if (picture == nullptr)
        return;
    picture->primary.count = 0;
    picture->second.count = 0;
    picture->third.count = 0;
    picture->yard.count = 0;
    seats[seat] = nullptr;
}

void append_yard_units_inside_radius(
    int32_t seat,
    const WorldPoint& point,
    int32_t radius,
    NearbyUnitList& out,
    SeatPicture* const* seats,
    const NearbyHooks& hooks
) noexcept {
    const SeatPicture& picture = picture_at(seat, seats);
    const NearbyUnitList& list = picture.yard;
    if (list.units == nullptr)
        return;
    const int32_t squared = radius_squared(radius);
    for (int32_t index = 0; index < list.count; ++index) {
        KingdomsUnit* unit = list.units[index];
        if (unit == nullptr)
            continue;
        const KingdomsUnitDef& definition = definition_of(*unit, hooks);
        if ((definition.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) == 0)
            continue;
        if ((definition.trait_flags & OA_KINGDOMS_TRAIT_AIRBASE) == 0)
            continue;
        if ((unit->activity & k_activity_yard) == 0)
            continue;
        if (!inside_radius(*unit, point, squared))
            continue;
        append_unit(out, unit);
    }
}

namespace {

[[nodiscard]] int32_t heading_term(
    const KingdomsUnit& attacker,
    const KingdomsUnit& target,
    const KingdomsUnitDef& definition,
    int32_t divisor,
    uint32_t& random_state,
    const NearbyHooks& hooks
) {
    if (attacker.motion == 0)
        return 0;
    const uint16_t marks = need(hooks.motion_marks, "motion_marks")(hooks.context, attacker);
    int32_t turn = definition.turn_rate;
    if ((marks & k_motion_road) != 0)
        turn = scaled_turn(definition.turn_rate, definition.road_multiplier);
    else if ((marks & k_motion_water) != 0)
        turn = scaled_turn(definition.turn_rate, definition.water_multiplier);
    turn &= 0xffff;
    if (turn >= k_turn_skip)
        return 0;
    if (turn < k_turn_floor)
        turn = k_turn_floor;
    const WorldPoint from{attacker.pos_x, attacker.pos_y, attacker.pos_z};
    const WorldPoint to{target.pos_x, target.pos_y, target.pos_z};
    const int16_t heading = need(hooks.heading_between, "heading_between")(hooks.context, from, to);
    const auto wrapped = static_cast<uint16_t>(static_cast<uint16_t>(heading) - attacker.heading);
    const int32_t gap = std::abs(static_cast<int32_t>(static_cast<int16_t>(wrapped)));
    // Five, three times, then a left shift. In 32 bits that product is the scale.
    // The gap is at most 32768 and the scale 250, so the product fits.
    const int32_t scaled = gap * k_heading_scale;
    const int32_t along = scaled / turn;
    const int32_t bound = along / divisor;
    int32_t extra = draw_bounded(random_state, bound);
    extra = add_wrap(extra, draw_bounded(random_state, bound));
    return extra;
}

[[nodiscard]] bool passes_behavior(
    const KingdomsUnit& attacker,
    KingdomsUnit& target,
    const KingdomsUnitDef& attacker_def,
    const KingdomsWeapon& weapon,
    int32_t slot_index,
    uint32_t slot,
    int32_t extra,
    int32_t computer,
    uint8_t block_when_clear,
    const NearbyHooks& hooks
) {
    const KingdomsUnitDef& target_def = definition_of(target, hooks);
    if ((target_def.trait_flags & OA_KINGDOMS_TRAIT_SHOOT_ME) == 0 && computer == 0 &&
        block_when_clear == 0)
        return false;
    if ((attacker_def.trait_flags & OA_KINGDOMS_TRAIT_KAMIKAZE) == 0) {
        const uint8_t again = need(hooks.behavior_extra, "behavior_extra")(hooks.context, weapon);
        if ((again & 0xffu) == 0) {
            const int32_t damage =
                need(hooks.weapon_damage, "weapon_damage")(hooks.context, attacker, target, slot);
            if (damage == 0)
                return false;
        }
    }
    const uint32_t* own =
        need(hooks.category_words, "category_words")(hooks.context, attacker_def, k_category_self);
    if (category_bit(own, target.type_index))
        return false;
    const uint8_t stone = need(hooks.behavior_stone, "behavior_stone")(hooks.context, weapon);
    if ((stone & 0xffu) != 0) {
        if ((target_def.special_flags & OA_KINGDOMS_SPECIAL_CANT_STONE) != 0 ||
            !ready_target(target))
            return false;
    }
    const uint8_t freeze = need(hooks.behavior_freeze, "behavior_freeze")(hooks.context, weapon);
    if ((freeze & 0xffu) != 0) {
        if ((target_def.special_flags & OA_KINGDOMS_SPECIAL_CANT_FREEZE) != 0 ||
            !ready_target(target))
            return false;
    }
    const uint8_t hold = need(hooks.behavior_hold, "behavior_hold")(hooks.context, weapon);
    if ((hold & 0xffu) != 0) {
        if ((target_def.capability_flags & k_capability_blocks_hold) != 0 || !ready_target(target))
            return false;
    }
    if ((weapon.flags & k_weapon_nibble_mask) == k_weapon_nibble_gate &&
        (target_def.trait_flags & OA_KINGDOMS_TRAIT_IMMUNE_PARALYZER) != 0)
        return false;
    const KingdomsWeapon* live =
        need(hooks.slot_weapon, "slot_weapon")(hooks.context, attacker, slot_index);
    if (live == nullptr)
        end_named("slot_weapon");
    const uint32_t live_flags = live->flags;
    if ((live_flags & k_weapon_nibble_mask) == k_weapon_nibble_gate &&
        (target.activity & k_activity_nibble) != 0)
        return false;
    if (extra != 0 && (target.flags & k_occupy_mask) != k_occupy_ground)
        return false;
    if ((live_flags & k_weapon_require_air) != 0 && (target.flags & k_occupy_mask) != k_occupy_air)
        return false;
    if ((live_flags & k_weapon_reject_air) != 0 && (target.flags & k_occupy_mask) == k_occupy_air)
        return false;
    const int32_t min_range =
        need(hooks.weapon_min_range, "weapon_min_range")(hooks.context, attacker, target, slot);
    if (min_range != 0 && attacker.motion == 0)
        return false;
    return true;
}

/// The radius a pick gathers over: the weapon's range, or the unit's sight when that is longer.
[[nodiscard]] int32_t search_radius(
    const KingdomsUnit& unit,
    uint32_t slot,
    int32_t use_weapon_range,
    const KingdomsUnitDef& definition,
    const NearbyHooks& hooks
) {
    const int32_t first = need(hooks.weapon_range, "weapon_range")(hooks.context, unit, slot);
    if (use_weapon_range != 0)
        return first;
    const int32_t sight = definition.sight_distance;
    if (sight > first)
        return sight;
    return need(hooks.weapon_range, "weapon_range")(hooks.context, unit, slot);
}

/// The random part of a target's score, before the heading term and the penalties.
[[nodiscard]] int32_t distance_score(
    const KingdomsUnit& unit,
    const KingdomsUnit& target,
    const KingdomsUnitDef& definition,
    int32_t divisor,
    int32_t extra,
    uint32_t& random_state
) noexcept {
    // The first draw is halved and the second is added. One statement each, so the draws come
    // in that order whatever the compiler does.
    if ((definition.capability_flags & OA_KINGDOMS_CAP_FIRE_AT_WILL_RANDOM) != 0) {
        const int32_t bound = k_fire_bound / divisor;
        int32_t score = half_toward_zero(draw_bounded(random_state, bound));
        score = add_wrap(score, draw_bounded(random_state, bound));
        return score;
    }
    const int32_t sum = add_wrap(
        high_square(sub_wrap(unit.pos_x, target.pos_x)),
        high_square(sub_wrap(unit.pos_z, target.pos_z))
    );
    const int32_t bound = sum / divisor;
    int32_t score = half_toward_zero(draw_bounded(random_state, bound));
    score = add_wrap(score, draw_bounded(random_state, bound));
    if (extra != 0) {
        score = add_wrap(score, draw_bounded(random_state, bound));
        score = add_wrap(score, draw_bounded(random_state, bound));
        score = add_wrap(score, draw_bounded(random_state, bound));
    }
    return score;
}

} // namespace

KingdomsUnit* sim_pick_nearby_slot(
    KingdomsUnit& unit,
    uint32_t slot,
    int32_t use_weapon_range,
    SeatPicture* const* seats,
    NearbyUnitList& gathered,
    uint32_t& random_state,
    uint8_t block_when_clear,
    const NearbyHooks& hooks
) noexcept {
    gathered.count = 0;
    const int32_t slot_index = static_cast<int32_t>(slot & 0xffu);
    const KingdomsUnitDef& definition = definition_of(unit, hooks);
    const KingdomsWeapon* weapon =
        need(hooks.defined_weapon, "defined_weapon")(hooks.context, definition, slot_index);
    if (weapon == nullptr)
        return nullptr;
    const int32_t extra =
        need(hooks.behavior_extra, "behavior_extra")(hooks.context, *weapon) & 0xff;
    KingdomsPlayer* owner = need(hooks.unit_owner, "unit_owner")(hooks.context, unit);
    if (owner == nullptr)
        end_named("unit_owner");
    const bool computer = owner->occupied != 0 && owner->status == 2;
    int32_t ordinary_score = k_score_none;
    int32_t category_score = k_score_none;
    KingdomsUnit* ordinary = nullptr;
    KingdomsUnit* category = nullptr;
    const int32_t radius = search_radius(unit, slot, use_weapon_range, definition, hooks);
    const WorldPoint point{unit.pos_x, unit.pos_y, unit.pos_z};
    sim_insert_sorted(static_cast<int32_t>(unit.seat_byte), point, radius, 0, gathered, seats);
    int32_t attempts = 0;
    while (gathered.units != nullptr && gathered.count > 0) {
        const int32_t index = draw_bounded(random_state, gathered.count);
        KingdomsUnit* target = gathered.units[index];
        erase_at(gathered, index);
        if (target != nullptr && listed_unit(*target) &&
            passes_behavior(
                unit,
                *target,
                definition,
                *weapon,
                slot_index,
                slot,
                extra,
                computer,
                block_when_clear,
                hooks
            )) {
            const int32_t divisor =
                need(hooks.damage_divisor, "damage_divisor")(hooks.context, *weapon, *target);
            if (divisor != 0) {
                int32_t score =
                    distance_score(unit, *target, definition, divisor, extra, random_state);
                score = add_wrap(
                    score, heading_term(unit, *target, definition, divisor, random_state, hooks)
                );
                const int32_t ranged = need(hooks.weapon_min_range, "weapon_min_range")(
                    hooks.context, unit, *target, slot
                );
                if (ranged != 0)
                    score = penalised(score);
                if (!ready_target(*target))
                    score = penalised(score);
                const uint32_t* bad = need(hooks.category_words, "category_words")(
                    hooks.context, definition, slot_index
                );
                if (category_bit(bad, target->type_index)) {
                    if (score < category_score) {
                        category_score = score;
                        category = target;
                    }
                } else if (score < ordinary_score) {
                    ordinary_score = score;
                    ordinary = target;
                }
            }
        }
        attempts = add_wrap(attempts, 1);
        if (attempts >= k_pick_attempts)
            break;
    }
    gathered.count = 0;
    if (ordinary != nullptr)
        return ordinary;
    return category;
}

void copy_picture_anchor(int32_t seat, WorldPoint& out, SeatPicture* const* seats) noexcept {
    const WorldPoint& anchor = picture_at(seat, seats).anchor;
    out.x = anchor.x;
    out.y = anchor.y;
    out.z = anchor.z;
}

void copy_picture_anchor_mirrored(
    int32_t seat,
    int32_t ignored,
    WorldPoint& out,
    SeatPicture* const* seats,
    const KingdomsGame& game
) noexcept {
    (void)ignored;
    const SeatPicture& picture = picture_at(seat, seats);
    const int32_t shifted =
        static_cast<int32_t>(static_cast<uint32_t>(game.map_pixels_x) << k_map_shift);
    out.x = sub_wrap(shifted, picture.anchor.x);
    out.y = 0;
    out.z = sub_wrap(shifted, picture.anchor.z);
}

int32_t build_type_weight(
    int32_t seat, uint32_t type_id, SeatPicture* const* seats, const NearbyHooks& hooks
) noexcept {
    const SeatPicture& picture = picture_at(seat, seats);
    const int32_t index = static_cast<int32_t>(type_id & 0xffffu);
    if (picture.limits == nullptr)
        end_named("picture limits");
    if (picture.limit_counts == nullptr)
        end_named("picture limits");
    if (picture.priorities == nullptr)
        end_named("picture limits");
    const int32_t limit_word = picture.limits[index];
    const int32_t allowed =
        need(hooks.type_limit, "type_limit")(hooks.context, seat, type_id, limit_word);
    if (allowed == 0)
        return 0;
    const int32_t count = static_cast<int32_t>(picture.limit_counts[index]);
    const int32_t priority = picture.priorities[index];
    // A count of at most 255 and a priority of at most 128 either way, times 100: it fits.
    const int32_t product = count * priority;
    return product * k_weight_num / k_weight_den;
}

int32_t draw_build_entry(
    int32_t seat,
    const KingdomsUnit& factory,
    int32_t yard_selector,
    const KingdomsUnitDef* definitions,
    SeatPicture* const* seats,
    uint32_t& random_state,
    const NearbyHooks& hooks
) noexcept {
    const KingdomsUnitDef& factory_def = definition_of(factory, hooks);
    const int32_t count = static_cast<int32_t>(factory_def.build_list_a);
    if (count <= 0)
        return 0;
    if (definitions == nullptr)
        end_named("unit definitions");
    const uint16_t* entries =
        need(hooks.build_entries, "build_entries")(hooks.context, factory_def);
    if (entries == nullptr)
        end_named("build_entries");
    int32_t chosen = 0;
    int32_t total = 0;
    for (int32_t index = 0; index < count; ++index) {
        const uint16_t type = entries[index];
        const int32_t weight = build_type_weight(seat, type, seats, hooks);
        if (weight <= 0)
            continue;
        const bool yard = yard_on(hooks, definitions[type]);
        if (yard_selector != 0) {
            if (!yard)
                continue;
        } else if (yard) {
            continue;
        }
        total += weight;
        const int32_t draw = draw_bounded(random_state, total);
        if (draw < weight)
            chosen = type;
    }
    if ((chosen & 0xffff) == 0)
        return 0;
    const KingdomsUnitDef& drawn = definitions[chosen & 0xffff];
    const char* drawn_side = need(hooks.side_text, "side_text")(hooks.context, drawn);
    const char* factory_side = need(hooks.side_text, "side_text")(hooks.context, factory_def);
    if (!same_side(drawn_side, factory_side))
        return 0;
    return chosen & 0xffff;
}

uint8_t snap_build_cell(
    int32_t seat,
    const WorldPoint& origin,
    uint32_t cell,
    const KingdomsUnitDef& definition,
    WorldPoint& out,
    SeatPicture* const* seats,
    const NearbyHooks& hooks
) noexcept {
    SeatPicture& picture = picture_at(seat, seats);
    const uint8_t accepted =
        yard_on(hooks, definition)
            ? need(hooks.feature_cell, "feature_cell")(
                  hooks.context, picture, definition, origin, cell
              )
            : need(hooks.yard_cell, "yard_cell")(hooks.context, picture, definition, origin, cell);
    if ((accepted & 0xffu) == 0)
        return 0;
    const int32_t cell_x = static_cast<int16_t>(cell);
    const int32_t cell_z = static_cast<int16_t>(cell >> 16);
    const int32_t sum_x = static_cast<int32_t>(definition.footprint_x) + cell_x * 2;
    const int32_t sum_z = static_cast<int32_t>(definition.footprint_z) + cell_z * 2;
    out.x = static_cast<int32_t>(static_cast<uint32_t>(sum_x) << k_cell_shift);
    out.z = static_cast<int32_t>(static_cast<uint32_t>(sum_z) << k_cell_shift);
    return accepted;
}

int32_t read_picture_stored_dword(int32_t seat, SeatPicture* const* seats) noexcept {
    return picture_at(seat, seats).stored_dword;
}

int32_t read_picture_second_list_flag(int32_t seat, SeatPicture* const* seats) noexcept {
    return picture_at(seat, seats).second_list_flag;
}

int32_t classify_search_cell(
    const CellSearch& search,
    const SearchGrid& grid,
    const SearchProbe& probe,
    const SearchViews& views,
    int32_t cell_x,
    int32_t cell_z,
    int32_t ignored,
    const KingdomsGame& game,
    const ActivateGate& squad,
    const ActivateReadiness& readiness,
    KingdomsUnit* pool_begin,
    KingdomsUnit* pool_end,
    const NearbyHooks& hooks
) noexcept {
    (void)ignored;
    if (search.grid == 0)
        end_named("search grid");
    if (static_cast<uint32_t>(cell_x) >= grid.width || static_cast<uint32_t>(cell_z) >= grid.height)
        return 0;
    const map::SightWindow window{grid.span_x, grid.span_z, grid.width, grid.height};
    const int32_t seen = map::map_sight_bit_set(
        window,
        game,
        search.seat,
        static_cast<uint32_t>(cell_x),
        static_cast<uint32_t>(cell_z),
        views.sight
    );
    if (seen == 0) {
        const int32_t origin_x = search.origin_x;
        const int32_t origin_z = search.origin_z;
        const bool x_inside = cell_x >= origin_x - k_sight_margin &&
                              cell_x <= static_cast<int32_t>(grid.span_x) + origin_x;
        if (!x_inside) {
            const bool z_inside = cell_z >= origin_z - k_sight_margin &&
                                  cell_z <= static_cast<int32_t>(grid.span_z) + origin_z;
            if (!z_inside)
                return 5;
        }
    }
    if (grid.classes == 0)
        end_named("search classes");
    const int32_t row = cell_z >> k_class_row_shift;
    const int32_t index = add_wrap(wrap_mul(static_cast<int32_t>(grid.width), row), cell_x);
    if (static_cast<std::size_t>(index) >= views.classes.size())
        end_named("search classes");
    const uint32_t word = views.classes[static_cast<std::size_t>(index)];
    const uint32_t shift = static_cast<uint32_t>(cell_z & 7) * static_cast<uint32_t>(k_class_span);
    const int32_t klass = static_cast<int32_t>((word >> shift) & k_class_mask);
    if (klass == 3) {
        if (search.depth > 1)
            return 3;
        if (search.seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
            end_named("player");
        const KingdomsPlayer& player = game.players[search.seat];
        if (player.squad_group == 0)
            return 3;
        if ((sim_activate_gate(squad, readiness) & 0xffu) == 0)
            return 3;
        if (grid.span_x != grid.span_z)
            return 3;
        const int32_t base = sub_wrap(cell_x, cell_z);
        int32_t current_z = cell_z;
        for (int32_t outer = 0; outer < grid.span_x; ++outer) {
            for (int32_t inner = 0; inner < k_gate_inner; ++inner) {
                bool visit = true;
                int32_t plot_x = cell_x;
                int32_t plot_z = current_z;
                if (inner == 0) {
                    plot_x = base + current_z;
                } else if (outer == 0) {
                    visit = false;
                } else if (inner == 1) {
                    plot_x = base + current_z;
                    plot_z = cell_z;
                }
                if (!visit)
                    continue;
                const map::MapPlot* plot = map::map_plot_cell(game, views.plots, plot_x, plot_z);
                const int32_t found = gate_result(plot, pool_begin, pool_end, search.seat, hooks);
                if (found != 0)
                    return found;
            }
            current_z = add_wrap(current_z, 1);
        }
        return 3;
    }
    if (klass != 2)
        return klass;
    if (search.depth > 1)
        return 2;
    const int32_t origin_x = search.origin_x;
    const bool x_in = cell_x >= origin_x - k_class_two_before &&
                      cell_x <= static_cast<int32_t>(grid.span_x) + origin_x + k_class_two_after;
    if (!x_in) {
        const int32_t origin_z = search.origin_z;
        const bool z_in =
            cell_z >= origin_z - k_class_two_before &&
            cell_z <= static_cast<int32_t>(grid.span_z) + origin_z + k_class_two_after;
        if (!z_in) {
            if (search.probe == 0)
                end_named("probe cells");
            const int32_t along_x = static_cast<int32_t>(probe.cell_x) +
                                    static_cast<int32_t>(static_cast<int16_t>(cell_x)) * 2;
            const int32_t along_z = static_cast<int32_t>(probe.cell_z) +
                                    static_cast<int32_t>(static_cast<int16_t>(cell_z)) * 2;
            const int32_t world_x =
                static_cast<int32_t>(static_cast<uint32_t>(along_x) << k_cell_shift);
            const int32_t world_z =
                static_cast<int32_t>(static_cast<uint32_t>(along_z) << k_cell_shift);
            return need(hooks.occupied_cell, "occupied_cell")(
                hooks.context, probe, world_x, 0, world_z
            );
        }
    }
    return 2;
}

} // namespace oa::kingdoms::sim::orders

static_assert(oa::kingdoms::sim::orders::nearby_units_not_implemented.empty());
