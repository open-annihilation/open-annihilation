// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Squad centres, areas and movement limits.
#include "oa/kingdoms/sim/orders/formation_span.hpp"

#include "oa/kingdoms/sim/ai/squads.hpp"
#include "oa/kingdoms/sim/orders.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <ranges>

namespace oa::kingdoms::sim::orders {
namespace {

constexpr uint32_t listed_mark = 0x01000000;
constexpr uint32_t hold_mark = 0x02000000;
constexpr uint32_t separate_mark = 0x04000000;
constexpr uint32_t held_unit = 0x1000;
constexpr uint16_t on_road = 0x800;
constexpr uint16_t in_water = 0x1000;
constexpr int32_t fraction_bits = 16;
constexpr int32_t cell_width = 16;
constexpr int32_t tightest = 1;
constexpr int32_t tight = 2;
constexpr int32_t loose = 4;
constexpr int32_t loosest = 5;
constexpr int32_t minimum_area = 2;
constexpr int32_t double_area = 2;
constexpr int32_t quadruple_area = 4;
constexpr int32_t squared_diameter_factor = 4;
constexpr int32_t catch_up_ratio = 0x18000;
constexpr int32_t slow_ratio = 0xaa7e;
constexpr uint8_t send_updates = 1;
constexpr uint8_t first_local = 1;
constexpr uint8_t last_local = 2;
constexpr uint8_t remote = 3;

/// All four passes visit the same numbered slots, excluding the spare.
constexpr auto squad_numbers = std::views::iota(int32_t{1}, seat_squad_slots);

/// Resolves a required match binding or record.
template <class T>
T* need(T* value, const char* name) {
    if (!value)
        not_implemented(name);
    return value;
}

/// Adds two words with wraparound.
int32_t add(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

/// Multiplies two words with wraparound.
int32_t multiply(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b));
}

/// Restores the 16.16 scale after signed division in whole world units.
int32_t average(int32_t sum, int32_t count) {
    return static_cast<int32_t>(static_cast<uint32_t>(sum / count) << fraction_bits);
}

/// Computes one more member's contribution from the whole parts of both positions.
int32_t blend_axis(int32_t center, int32_t position, int32_t count) {
    const int32_t total = add(multiply(center >> fraction_bits, count), position >> fraction_bits);
    return average(total, add(count, 1));
}

/// Includes the member in the group's centre.
map::CellPoint
blend_point(map::CellPoint center, const KingdomsUnit& unit, int32_t count, bool repeat_x) {
    const int32_t x = blend_axis(center.x, unit.pos_x, count);
    return {
        x,
        repeat_x ? x : blend_axis(center.y, unit.pos_y, count),
        blend_axis(center.z, unit.pos_z, count)
    };
}

/// Measures horizontal separation in whole world units.
int32_t distance_to(const KingdomsUnit& unit, map::CellPoint point) {
    return sim_order_axis_reach(
        (unit.pos_x >> fraction_bits) - (point.x >> fraction_bits),
        (unit.pos_z >> fraction_bits) - (point.z >> fraction_bits)
    );
}

/// Reads both dimensions as signed cell counts.
int32_t footprint(const KingdomsUnit& unit) {
    return unit.footprint_x * unit.footprint_z;
}

enum class Group { ground, floater, air };

/// Selects the roster. Flight takes precedence over floating.
Group group_of(const KingdomsUnitDef& type) {
    if ((type.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0)
        return Group::air;
    if ((type.trait_flags & OA_KINGDOMS_TRAIT_FLOATER) != 0 && type.min_water_depth > 0)
        return Group::floater;
    return Group::ground;
}

/// The two sets of slot operations for one movement kind.
struct TallyAccess {
    decltype(&sim_ground_roster) count{};
    decltype(&sim_ground_roster_footprint) area{};
    decltype(&sim_copy_ground_roster_average) center{};
    decltype(&sim_set_ground_roster) set_count{};
    decltype(&sim_set_ground_roster_footprint) set_area{};
    decltype(&sim_set_ground_roster_average) set_center{};
};

struct GroupAccess {
    TallyAccess roster{};
    TallyAccess listed{};
};

constexpr GroupAccess ground{
    {sim_ground_roster,
     sim_ground_roster_footprint,
     sim_copy_ground_roster_average,
     sim_set_ground_roster,
     sim_set_ground_roster_footprint,
     sim_set_ground_roster_average},
    {sim_ground_listed,
     sim_ground_listed_footprint,
     sim_copy_ground_listed_average,
     sim_set_ground_listed,
     sim_set_ground_listed_footprint,
     sim_set_ground_listed_average}
};
constexpr GroupAccess floater{
    {sim_floater_roster,
     sim_floater_roster_footprint,
     sim_copy_floater_roster_average,
     sim_set_floater_roster,
     sim_set_floater_roster_footprint,
     sim_set_floater_roster_average},
    {sim_floater_listed,
     sim_floater_listed_footprint,
     sim_copy_floater_listed_average,
     sim_set_floater_listed,
     sim_set_floater_listed_footprint,
     sim_set_floater_listed_average}
};
constexpr GroupAccess air{
    {sim_air_roster,
     sim_air_roster_footprint,
     sim_copy_air_roster_average,
     sim_set_air_roster,
     sim_set_air_roster_footprint,
     sim_set_air_roster_average},
    {sim_air_listed,
     sim_air_listed_footprint,
     sim_copy_air_listed_average,
     sim_set_air_listed,
     sim_set_air_listed_footprint,
     sim_set_air_listed_average}
};

/// Selects the slot operations for this group.
const GroupAccess& access(Group group) {
    if (group == Group::air)
        return air;
    return group == Group::floater ? floater : ground;
}

/// The missing distance exceeds every possible separation of two signed
/// whole coordinates. Area queries read the footprint before the centre.
struct Surface {
    int32_t distance{99999999};
    int32_t count{};
    int32_t area{};
    map::CellPoint point{};
};

/// Finds the nearer surface roster for a flyer, with ground winning a tie.
Surface nearest_surface(const KingdomsUnit& unit, const FormationView& view, bool read_area) {
    Surface nearest{};
    const int32_t slot = static_cast<int32_t>(unit.squad_index);
    for (const auto* roster : {&floater.roster, &ground.roster}) {
        Surface candidate{};
        candidate.count = roster->count(view.seat, slot, view.slots);
        if (candidate.count <= 0)
            continue;
        if (read_area)
            candidate.area = roster->area(view.seat, slot, view.slots);
        roster->center(&candidate.point, view.seat, slot, view.slots);
        candidate.distance = distance_to(unit, candidate.point);
        if (candidate.distance <= nearest.distance)
            nearest = candidate;
    }
    return nearest;
}

/// Checks for a group to follow at the requested tolerance.
bool has_list(Group group, const FormationView& view, int32_t slot) {
    if (group == Group::air && (sim_floater_roster(view.seat, slot, view.slots) != 0 ||
                                sim_ground_roster(view.seat, slot, view.slots) != 0))
        return true;
    return access(group).listed.count(view.seat, slot, view.slots) != 0;
}

} // namespace

map::CellPoint* sim_order_span_point(
    map::CellPoint& out,
    const KingdomsUnit& unit,
    int32_t blend,
    int32_t listed,
    const FormationView& view
) {
    if (!unit.motion) {
        out = {};
        return &out;
    }
    const Group group = group_of(*need(view.definition, "definition"));
    if (group == Group::air) {
        const auto surface = nearest_surface(unit, view, false);
        if (surface.count) {
            out = blend_point(surface.point, unit, surface.count, false);
            return &out;
        }
    }
    const int32_t slot = static_cast<int32_t>(unit.squad_index);
    const auto& ops = access(group);
    const int32_t count = listed ? ops.listed.count(view.seat, slot, view.slots) : 0;
    if (count <= 0)
        return ops.roster.center(&out, view.seat, slot, view.slots);
    if (!blend)
        return ops.listed.center(&out, view.seat, slot, view.slots);
    map::CellPoint center{};
    ops.listed.center(&center, view.seat, slot, view.slots);
    out = blend_point(center, unit, count, group == Group::ground);
    return &out;
}

int32_t sim_order_span(
    const KingdomsUnit& unit, int32_t include, int32_t listed, const FormationView& view
) {
    if (!unit.motion)
        return 1;
    const Group group = group_of(*need(view.definition, "definition"));
    const int32_t slot = static_cast<int32_t>(unit.squad_index);
    const auto& ops = access(group);
    if (group == Group::air) {
        const int32_t air_area = sim_air_roster_footprint(view.seat, slot, view.slots);
        const auto surface = nearest_surface(unit, view, true);
        if (surface.count)
            return std::max(air_area, add(surface.area, footprint(unit)));
    }
    if (!listed || ops.listed.count(view.seat, slot, view.slots) <= 0)
        return ops.roster.area(view.seat, slot, view.slots);
    const int32_t area = ops.listed.area(view.seat, slot, view.slots);
    return include ? add(area, footprint(unit)) : area;
}

int32_t sim_order_within_span(
    const KingdomsUnit& unit, int32_t listed, int32_t level, const FormationView& view
) {
    if (!unit.motion)
        return 0;
    const int32_t slot = static_cast<int32_t>(unit.squad_index);
    if (!sim_slot_occupied(view.seat, slot, view.slots) || level < tightest || level > loosest)
        return 0;
    const Group group = group_of(*need(view.definition, "definition"));
    if (listed && !has_list(group, view, slot) && ++level > loosest)
        return 0;
    const int32_t include =
        listed && unit.node_list && (need(view.order, "order")->marks & separate_mark) != 0;
    map::CellPoint point{};
    (void)sim_order_span_point(point, unit, include, listed, view);
    int32_t area = sim_order_span(unit, include, listed, view);
    const int32_t cells = distance_to(unit, point) / cell_width;
    if (level == loosest)
        area = multiply(area, quadruple_area);
    else if (level == loose)
        area = multiply(area, double_area);
    else if (level == tight)
        area /= double_area;
    else if (level == tightest)
        area /= quadruple_area;
    area = std::max(area, minimum_area);
    if (group == Group::air)
        area = multiply(area, double_area);
    return cells * cells / squared_diameter_factor > area;
}

namespace {

namespace squads = ai::squads;

struct Tally {
    int32_t count{};
    int32_t area{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

struct Members {
    Tally roster{};
    Tally listed{};
};

struct Formation {
    Members land{};
    Members water{};
    Members flying{};
    int32_t land_speed{};
    int32_t water_speed{};
};

/// Keeps zero and unordered build values. Both are treated as complete.
bool eligible(const KingdomsUnit& unit) {
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && !(unit.flags & held_unit) &&
           !(unit.build_remaining < 0 || unit.build_remaining > 0) && unit.motion;
}

/// Visits a seat's inclusive unit range in storage order.
template <class Visit>
void visit_units(map::UnitWindow units, Visit visit) {
    if (!units.begin)
        return;
    for (auto* unit = units.begin; unit <= units.end; ++unit) {
        if (eligible(*unit))
            visit(*unit);
    }
}

/// Applies a signed 16.16 multiplier, rounding down before keeping the low word.
int32_t scale(int32_t speed, int32_t factor) {
    return static_cast<int32_t>((static_cast<int64_t>(speed) * factor) >> fraction_bits);
}

/// Applies the road scale before considering water.
int32_t top_speed(const KingdomsUnitDef& type, const movement::Motion& motion) {
    if (motion.flags & on_road)
        return scale(type.max_velocity, type.road_multiplier);
    if (motion.flags & in_water)
        return scale(type.max_velocity, type.water_multiplier);
    return type.max_velocity;
}

/// Adds this unit's footprint and the whole part of each coordinate.
void collect(Tally& tally, const KingdomsUnit& unit) {
    ++tally.count;
    tally.area = add(tally.area, footprint(unit));
    tally.x = add(tally.x, unit.pos_x >> fraction_bits);
    tally.y = add(tally.y, unit.pos_y >> fraction_bits);
    tally.z = add(tally.z, unit.pos_z >> fraction_bits);
}

/// Counts the two populations. A separate unit still limits its group's pace.
void collect_unit(
    Formation& formation,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& type,
    const movement::Motion& motion,
    const KingdomsOrder* order
) {
    const Group group = group_of(type);
    auto& members = group == Group::air       ? formation.flying
                    : group == Group::floater ? formation.water
                                              : formation.land;
    collect(members.roster, unit);
    if (!order || !(order->marks & listed_mark))
        return;
    if (!(order->marks & separate_mark))
        collect(members.listed, unit);
    if (group == Group::air)
        return;
    auto& limit = group == Group::floater ? formation.water_speed : formation.land_speed;
    const int32_t speed = top_speed(type, motion);
    if (!limit || speed < limit)
        limit = speed;
}

/// Writes counts and footprints even for a group that just lost its last unit.
void publish(
    const KingdomsPlayer& seat,
    int32_t slot,
    SquadSlot* slots,
    const Tally& tally,
    const TallyAccess& ops
) {
    ops.set_count(&seat, slot, tally.count, slots);
    ops.set_area(&seat, slot, tally.area, slots);
    if (tally.count > 0)
        ops.set_center(
            &seat,
            slot,
            average(tally.x, tally.count),
            average(tally.y, tally.count),
            average(tally.z, tally.count),
            slots
        );
}

/// Publishes each roster before its list. Unwatched slots lose occupancy only.
void publish_squad(
    const KingdomsPlayer& seat,
    int32_t slot,
    SquadSlot* slots,
    squads::SquadTable& table,
    const Formation& formation
) {
    bool occupied = false;
    if (squads::sim_squad_field(&seat, slot, table)) {
        publish(seat, slot, slots, formation.land.roster, ground.roster);
        publish(seat, slot, slots, formation.land.listed, ground.listed);
        publish(seat, slot, slots, formation.water.roster, floater.roster);
        publish(seat, slot, slots, formation.water.listed, floater.listed);
        publish(seat, slot, slots, formation.flying.roster, air.roster);
        publish(seat, slot, slots, formation.flying.listed, air.listed);
        occupied = formation.flying.roster.count || formation.land.roster.count ||
                   formation.water.roster.count;
    }
    squads::sim_set_squad_mark(&seat, slot, occupied, table);
    slots[slot].occupied = table[slot].occupied;
    slots[slot].dirty = table[slot].dirty;
    if (occupied) {
        sim_set_ground_top_speed(&seat, slot, formation.land_speed, slots);
        sim_set_floater_top_speed(&seat, slot, formation.water_speed, slots);
    }
}

/// Resolves the seat and squad table named by a unit.
FormationView owner_of(const KingdomsUnit& unit, const FormationHooks& hooks) {
    if (!unit.seat)
        return {};
    auto* seat = need(need(hooks.player, "player")(hooks.context, unit.seat), "player");
    if (!seat->squads)
        return {seat};
    auto* slots = need(need(hooks.slots, "slots")(hooks.context, seat->squads), "slots");
    return {seat, slots->data()};
}

/// Resolves the unit's movement type.
const KingdomsUnitDef& type_of(const KingdomsUnit& unit, const FormationHooks& hooks) {
    return *need(need(hooks.definition, "definition")(hooks.context, unit.def), "definition");
}

/// Resolves the unit's first order, if any.
const KingdomsOrder* head_of(const KingdomsUnit& unit, const FormationHooks& hooks) {
    if (!unit.node_list)
        return nullptr;
    return need(need(hooks.order, "order")(hooks.context, unit.node_list), "order");
}

/// Resolves the unit's nonzero motion reference.
const movement::Motion& motion_of(const KingdomsUnit& unit, const FormationHooks& hooks) {
    return *need(need(hooks.motion, "motion")(hooks.context, unit.motion), "motion");
}

/// Only waypoint paths keep the held and changed marks.
movement::Navigator* waypoint(const movement::Motion& motion, const FormationHooks& hooks) {
    if (!motion.navigator)
        return nullptr;
    auto* path =
        need(need(hooks.navigator, "navigator")(hooks.context, motion.navigator), "navigator");
    return path->kind == movement::navigator_kind_waypoint_path ? path : nullptr;
}

/// Slows a formation for each straggler in turn, using the limit left by the previous one.
void catch_up(const KingdomsUnit& unit, const FormationHooks& hooks) {
    const auto& type = type_of(unit, hooks);
    const Group group = group_of(type);
    if (group == Group::air)
        return;
    auto view = owner_of(unit, hooks);
    const int32_t slot = static_cast<int32_t>(unit.squad_index);
    if (!sim_slot_occupied(view.seat, slot, view.slots))
        return;
    view.definition = &type;
    view.order = head_of(unit, hooks);
    if (!view.order || !(view.order->marks & hold_mark) ||
        !sim_order_within_span(unit, 1, loose, view))
        return;
    auto* slots = need(hooks.slots(hooks.context, view.seat->squads), "slots")->data();
    const bool water = group == Group::floater;
    const auto read = water ? sim_floater_top_speed : sim_ground_top_speed;
    const auto write = water ? sim_set_floater_top_speed : sim_set_ground_top_speed;
    const int32_t threshold = scale(read(view.seat, slot, slots), catch_up_ratio);
    if (top_speed(type, motion_of(unit, hooks)) < threshold)
        write(view.seat, slot, scale(read(view.seat, slot, slots), slow_ratio), slots);
}

/// Notifies all affected units before clearing the first dirty mark.
void notify_changes(
    const KingdomsPlayer& seat, SquadSlot* slots, map::UnitWindow units, const FormationHooks& hooks
) {
    if (std::ranges::none_of(squad_numbers, [&](int32_t slot) {
            return sim_slot_dirty(&seat, slot, slots);
        }))
        return;
    visit_units(units, [&](const KingdomsUnit& unit) {
        const auto view = owner_of(unit, hooks);
        if (sim_slot_dirty(view.seat, static_cast<int32_t>(unit.squad_index), view.slots)) {
            if (auto* path = waypoint(motion_of(unit, hooks), hooks))
                path->flags |= movement::path_mark_changed;
        }
    });
    for (int32_t slot : squad_numbers) {
        if (sim_slot_dirty(&seat, slot, slots))
            sim_set_slot_dirty(&seat, slot, 0, slots);
    }
}

} // namespace

void sim_scan_live_units(const KingdomsGame& game, const FormationHooks& hooks) {
    for (int32_t index = 0; index < OA_KINGDOMS_PLAYER_COUNT; ++index) {
        const auto& seat = game.players[index];
        if (!seat.occupied || seat.status < first_local || seat.status > remote ||
            seat.index == OA_KINGDOMS_PLAYER_COUNT || !seat.squads)
            continue;
        auto& slots = *need(need(hooks.slots, "slots")(hooks.context, seat.squads), "slots");
        // The membership and movement interfaces describe the same packed rows.
        // Copy once per seat so neither interface aliases the other's records.
        auto table = std::bit_cast<squads::SquadTable>(slots);
        std::array<Formation, seat_squad_slots> totals{};
        bool watched = false;
        for (int32_t slot : squad_numbers) {
            if (squads::sim_squad_field(&seat, slot, table))
                watched = true;
        }
        const auto units = need(hooks.units, "units")(hooks.context, seat);
        if (watched) {
            visit_units(units, [&](const KingdomsUnit& unit) {
                if (!unit.seat)
                    return;
                const auto* owner =
                    need(need(hooks.player, "player")(hooks.context, unit.seat), "player");
                const int32_t slot = static_cast<int32_t>(unit.squad_index);
                if (!owner->squads)
                    return;
                // Membership follows the unit's owner even in another seat's range.
                const auto active =
                    owner->squads == seat.squads
                        ? squads::sim_squad_field(owner, slot, table)
                        : squads::sim_squad_field(
                              owner,
                              slot,
                              std::bit_cast<squads::SquadTable>(
                                  *need(hooks.slots(hooks.context, owner->squads), "slots")
                              )
                          );
                if (!active)
                    return;
                const auto* order = head_of(unit, hooks);
                const auto& motion = motion_of(unit, hooks);
                if (auto* path = waypoint(motion, hooks))
                    movement::path_toggle_nav_bit(*path, order && (order->marks & hold_mark));
                collect_unit(totals[slot], unit, type_of(unit, hooks), motion, order);
            });
        }
        for (int32_t slot : squad_numbers)
            publish_squad(seat, slot, slots.data(), table, totals[slot]);
        if (watched)
            visit_units(units, [&](const KingdomsUnit& unit) { catch_up(unit, hooks); });
        if ((game.send_enable & send_updates) && seat.occupied &&
            (seat.status == first_local || seat.status == last_local))
            notify_changes(seat, slots.data(), units, hooks);
    }
}

} // namespace oa::kingdoms::sim::orders
