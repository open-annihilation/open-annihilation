// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Formation centres, footprint sums, tolerance levels and the live-unit scan.
#include "oa/kingdoms/sim/orders/formation_span.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::orders;

// clang-format off

inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/orders/tests/cases/formation_span_test.txt"};

enum CenterBuffer : int8_t { center_unit, center_type, center_seat, center_slots, center_order, center_dest };

struct CenterCase {
    const char* name{};
    oa::test::Ref out{};
    oa::test::Ref subject{};
    int32_t blend{};
    int32_t listed{};
    uint32_t unit_motion{};
    oa::test::Ref unit_order{};
    int32_t unit_pos[3]{};
    int16_t unit_width{};
    int16_t unit_length{};
    int32_t unit_slot{};
    int16_t type_depth{};
    uint32_t type_traits{};
    int32_t slots_occupied{};
    int32_t slots_ground[4]{};
    int32_t slots_ground_center[3]{};
    int32_t slots_ground_lead[3]{};
    int32_t slots_water[4]{};
    int32_t slots_water_center[3]{};
    int32_t slots_water_lead[3]{};
    int32_t slots_air[4]{};
    int32_t slots_air_center[3]{};
    int32_t slots_air_lead[3]{};
    uint32_t order_marks{};
    oa::test::Ref result{};
    /// Index into center_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& center_cases = reference_file.cases<CenterCase, 28>("center");
inline const auto& center_changes = reference_file.changes<336>("center");

enum AreaBuffer : int8_t { area_unit, area_type, area_seat, area_slots, area_order };

struct AreaCase {
    const char* name{};
    oa::test::Ref subject{};
    int32_t blend{};
    int32_t listed{};
    uint32_t unit_motion{};
    oa::test::Ref unit_order{};
    int32_t unit_pos[3]{};
    int16_t unit_width{};
    int16_t unit_length{};
    int32_t unit_slot{};
    int16_t type_depth{};
    uint32_t type_traits{};
    int32_t slots_occupied{};
    int32_t slots_ground[4]{};
    int32_t slots_ground_center[3]{};
    int32_t slots_ground_lead[3]{};
    int32_t slots_water[4]{};
    int32_t slots_water_center[3]{};
    int32_t slots_water_lead[3]{};
    int32_t slots_air[4]{};
    int32_t slots_air_center[3]{};
    int32_t slots_air_lead[3]{};
    uint32_t order_marks{};
    int32_t result{};
};

inline const auto& area_cases = reference_file.cases<AreaCase, 28>("area");

enum OutsideBuffer : int8_t { outside_unit, outside_type, outside_seat, outside_slots, outside_order };

struct OutsideCase {
    const char* name{};
    oa::test::Ref subject{};
    int32_t listed{};
    int32_t step{};
    uint32_t unit_motion{};
    oa::test::Ref unit_order{};
    int32_t unit_pos[3]{};
    int16_t unit_width{};
    int16_t unit_length{};
    int32_t unit_slot{};
    int16_t type_depth{};
    uint32_t type_traits{};
    int32_t slots_occupied{};
    int32_t slots_ground[4]{};
    int32_t slots_ground_center[3]{};
    int32_t slots_ground_lead[3]{};
    int32_t slots_water[4]{};
    int32_t slots_water_center[3]{};
    int32_t slots_water_lead[3]{};
    int32_t slots_air[4]{};
    int32_t slots_air_center[3]{};
    int32_t slots_air_lead[3]{};
    uint32_t order_marks{};
    int32_t result{};
};

inline const auto& outside_cases = reference_file.cases<OutsideCase, 156>("outside");

enum ScanBuffer : int8_t { scan_game, scan_table, scan_units, scan_defs, scan_motions, scan_orders, scan_paths, scan_other };

struct ScanCase {
    const char* name{};
    uint8_t game_send{};
    int32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    oa::test::Ref game_last{};
    int32_t game_first_seat{};
    uint8_t game_first_seat_status{};
    int32_t game_extra_seat{};
    uint8_t game_extra_seat_status{};
    int32_t table_watch_unused{};
    int32_t table_busy_unused{};
    int32_t table_count_unused{};
    int32_t table_speed_unused{};
    int32_t table_dirty_unused{};
    int32_t table_watch_first{};
    int32_t table_busy_first{};
    int32_t table_count_first{};
    int32_t table_speed_first{};
    int32_t table_dirty_first{};
    int32_t table_watch_last{};
    int32_t table_busy_last{};
    int32_t table_count_last{};
    int32_t table_speed_last{};
    int32_t table_dirty_last{};
    oa::test::Ref units_motion0{};
    oa::test::Ref units_order0{};
    oa::test::Ref units_seat0{};
    int32_t units_pos0[3]{};
    int16_t units_size0[2]{};
    int32_t units_slot0{};
    /// Bit pattern.
    uint32_t units_build0{};
    uint32_t units_flags0{};
    oa::test::Ref units_motion1{};
    oa::test::Ref units_order1{};
    oa::test::Ref units_seat1{};
    int32_t units_pos1[3]{};
    int16_t units_size1[2]{};
    int32_t units_slot1{};
    /// Bit pattern.
    uint32_t units_build1{};
    uint32_t units_flags1{};
    oa::test::Ref units_motion2{};
    oa::test::Ref units_order2{};
    oa::test::Ref units_seat2{};
    int32_t units_pos2[3]{};
    int16_t units_size2[2]{};
    int32_t units_slot2{};
    /// Bit pattern.
    uint32_t units_build2{};
    uint32_t units_flags2{};
    oa::test::Ref units_motion3{};
    oa::test::Ref units_order3{};
    oa::test::Ref units_seat3{};
    int32_t units_pos3[3]{};
    int16_t units_size3[2]{};
    int32_t units_slot3{};
    /// Bit pattern.
    uint32_t units_build3{};
    uint32_t units_flags3{};
    oa::test::Ref units_motion4{};
    oa::test::Ref units_order4{};
    oa::test::Ref units_seat4{};
    int32_t units_pos4[3]{};
    int16_t units_size4[2]{};
    int32_t units_slot4{};
    /// Bit pattern.
    uint32_t units_build4{};
    uint32_t units_flags4{};
    oa::test::Ref units_motion5{};
    oa::test::Ref units_order5{};
    oa::test::Ref units_seat5{};
    int32_t units_pos5[3]{};
    int16_t units_size5[2]{};
    int32_t units_slot5{};
    /// Bit pattern.
    uint32_t units_build5{};
    uint32_t units_flags5{};
    uint32_t defs_traits0{};
    int16_t defs_depth0{};
    int32_t defs_speed0{};
    int32_t defs_road0{};
    int32_t defs_water0{};
    uint32_t defs_traits1{};
    int16_t defs_depth1{};
    int32_t defs_speed1{};
    int32_t defs_road1{};
    int32_t defs_water1{};
    uint32_t defs_traits2{};
    int16_t defs_depth2{};
    int32_t defs_speed2{};
    int32_t defs_road2{};
    int32_t defs_water2{};
    uint32_t defs_traits3{};
    int16_t defs_depth3{};
    int32_t defs_speed3{};
    int32_t defs_road3{};
    int32_t defs_water3{};
    uint32_t defs_traits4{};
    int16_t defs_depth4{};
    int32_t defs_speed4{};
    int32_t defs_road4{};
    int32_t defs_water4{};
    uint32_t defs_traits5{};
    int16_t defs_depth5{};
    int32_t defs_speed5{};
    int32_t defs_road5{};
    int32_t defs_water5{};
    uint16_t motions_surface0{};
    uint16_t motions_surface1{};
    uint16_t motions_surface2{};
    uint16_t motions_surface3{};
    uint16_t motions_surface4{};
    uint16_t motions_surface5{};
    uint32_t orders_marks0{};
    uint32_t orders_marks1{};
    uint32_t orders_marks2{};
    uint32_t orders_marks3{};
    uint32_t orders_marks4{};
    uint32_t orders_marks5{};
    uint8_t paths_flags0{};
    uint8_t paths_flags1{};
    uint8_t paths_flags2{};
    uint8_t paths_flags3{};
    uint8_t paths_flags4{};
    uint8_t paths_flags5{};
    int32_t other_dirty{};
    oa::test::Ref match{};
    /// Index into scan_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& scan_cases = reference_file.cases<ScanCase, 41>("scan");
inline const auto& scan_changes = reference_file.changes<626>("scan");


// clang-format on

/// Checks a complete packed output, including every byte that should have stayed put.
template <class T, class Case, class Change>
void check_bytes(const Case& c, int buffer, const Change* changes, T expected, const T& actual) {
    auto* bytes = reinterpret_cast<unsigned char*>(&expected);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < sizeof(T));
            if (change.offset < sizeof(T))
                bytes[change.offset] = change.value;
        }
    }
    if (std::memcmp(&expected, &actual, sizeof(T)) != 0) {
        std::fprintf(stderr, "%s: unexpected bytes in buffer %d\n", c.name, buffer);
        OA_CHECK(false);
    }
}

map::CellPoint point(const int32_t (&words)[3]) {
    return {words[0], words[1], words[2]};
}

struct Query {
    KingdomsPlayer seat{};
    KingdomsUnit unit{};
    KingdomsUnitDef type{};
    KingdomsOrder order{};
    FormationSlots slots{};

    template <class Case>
    explicit Query(const Case& c) {
        seat.squads = 1;
        unit.seat = 1;
        unit.def = 1;
        unit.motion = c.unit_motion;
        unit.node_list = c.unit_order.buffer >= 0;
        unit.squad_index = static_cast<uint32_t>(c.unit_slot);
        unit.footprint_x = c.unit_width;
        unit.footprint_z = c.unit_length;
        unit.pos_x = c.unit_pos[0];
        unit.pos_y = c.unit_pos[1];
        unit.pos_z = c.unit_pos[2];
        type.min_water_depth = c.type_depth;
        type.trait_flags = c.type_traits;
        order.marks = c.order_marks;
        auto& row = slots[1];
        row.occupied = c.slots_occupied;
        row.ground_roster = c.slots_ground[0];
        row.ground_listed = c.slots_ground[1];
        row.ground_roster_footprint = c.slots_ground[2];
        row.ground_listed_footprint = c.slots_ground[3];
        row.ground_roster_average = point(c.slots_ground_center);
        row.ground_listed_average = point(c.slots_ground_lead);
        row.floater_roster = c.slots_water[0];
        row.floater_listed = c.slots_water[1];
        row.floater_roster_footprint = c.slots_water[2];
        row.floater_listed_footprint = c.slots_water[3];
        row.floater_roster_average = point(c.slots_water_center);
        row.floater_listed_average = point(c.slots_water_lead);
        row.air_roster = c.slots_air[0];
        row.air_listed = c.slots_air[1];
        row.air_roster_footprint = c.slots_air[2];
        row.air_listed_footprint = c.slots_air[3];
        row.air_roster_average = point(c.slots_air_center);
        row.air_listed_average = point(c.slots_air_lead);
    }

    FormationView view() const {
        return {&seat, slots.data(), &type, unit.node_list ? &order : nullptr};
    }
};

void check_queries() {
    for (const auto& c : center_cases) {
        const Query q(c);
        const map::CellPoint initial{-1515870811, -1515870811, -1515870811};
        auto out = initial;
        OA_CHECK(c.result.buffer == center_dest && c.result.offset == 0);
        OA_CHECK(sim_order_span_point(out, q.unit, c.blend, c.listed, q.view()) == &out);
        check_bytes(c, center_dest, center_changes, initial, out);
    }
    for (const auto& c : area_cases) {
        const Query q(c);
        OA_CHECK(sim_order_span(q.unit, c.blend, c.listed, q.view()) == c.result);
    }
    for (const auto& c : outside_cases) {
        const Query q(c);
        OA_CHECK(sim_order_within_span(q.unit, c.listed, c.step, q.view()) == c.result);
    }
}

struct Scan {
    KingdomsGame game{};
    FormationSlots slots{};
    FormationSlots other{};
    std::array<KingdomsUnit, 6> units{};
    std::array<KingdomsUnitDef, 6> defs{};
    std::array<KingdomsOrder, 6> orders{};
    std::array<movement::Motion, 6> motions{};
    std::array<movement::Navigator, 6> paths{};

    void member(
        oa_ref32 index,
        oa::test::Ref motion,
        oa::test::Ref order,
        oa::test::Ref owner,
        const int32_t (&pos)[3],
        const int16_t (&size)[2],
        int32_t squad,
        uint32_t build,
        uint32_t flags,
        uint32_t traits,
        int16_t depth,
        int32_t speed,
        int32_t road,
        int32_t water,
        uint16_t surface,
        uint32_t marks,
        uint8_t path_flags
    ) {
        auto& unit = units[index];
        unit.motion = motion.buffer == scan_motions ? index + 1 : 0;
        unit.node_list = order.buffer == scan_orders ? index + 1 : 0;
        unit.seat =
            owner.buffer == scan_game
                ? static_cast<oa_ref32>(
                      (static_cast<std::size_t>(owner.offset) - offsetof(KingdomsGame, players)) /
                          sizeof(KingdomsPlayer) +
                      1
                  )
                : 0;
        unit.def = index + 1;
        unit.pos_x = pos[0];
        unit.pos_y = pos[1];
        unit.pos_z = pos[2];
        unit.footprint_x = size[0];
        unit.footprint_z = size[1];
        unit.squad_index = static_cast<uint32_t>(squad);
        unit.build_remaining = std::bit_cast<float>(build);
        unit.flags = flags;
        auto& type = defs[index];
        type.trait_flags = traits;
        type.min_water_depth = depth;
        type.max_velocity = speed;
        type.road_multiplier = road;
        type.water_multiplier = water;
        motions[index].navigator = index + 1;
        motions[index].flags = surface;
        orders[index].marks = marks;
        paths[index].kind = 3;
        paths[index].flags = path_flags;
    }

    explicit Scan(const ScanCase& c) {
        game.send_enable = c.game_send;
        if (c.other_dirty) {
            game.players[1].squads = 2;
            other[99].dirty = c.other_dirty;
        }
        auto& seat = game.players[9];
        seat.occupied = c.game_occupied;
        seat.status = c.game_status;
        seat.index = c.game_index;
        for (auto i : {0, 10}) {
            auto& edge = game.players[i];
            edge.occupied = i == 0 ? c.game_first_seat : c.game_extra_seat;
            edge.status = i == 0 ? c.game_first_seat_status : c.game_extra_seat_status;
            if (edge.occupied) {
                edge.squads = 1;
                edge.units_begin = 1;
                edge.units_end = 1;
            }
        }
        seat.squads = 1;
        seat.units_begin = 1;
        seat.units_end = 1 + static_cast<oa_ref32>(c.game_last.offset / 312);
        slots[0].watched = c.table_watch_unused;
        slots[0].occupied = c.table_busy_unused;
        slots[0].ground_roster = c.table_count_unused;
        slots[0].ground_top_speed = c.table_speed_unused;
        slots[0].dirty = c.table_dirty_unused;
        slots[1].watched = c.table_watch_first;
        slots[1].occupied = c.table_busy_first;
        slots[1].ground_roster = c.table_count_first;
        slots[1].ground_top_speed = c.table_speed_first;
        slots[1].dirty = c.table_dirty_first;
        slots[99].watched = c.table_watch_last;
        slots[99].occupied = c.table_busy_last;
        slots[99].ground_roster = c.table_count_last;
        slots[99].ground_top_speed = c.table_speed_last;
        slots[99].dirty = c.table_dirty_last;
        member(
            0,
            c.units_motion0,
            c.units_order0,
            c.units_seat0,
            c.units_pos0,
            c.units_size0,
            c.units_slot0,
            c.units_build0,
            c.units_flags0,
            c.defs_traits0,
            c.defs_depth0,
            c.defs_speed0,
            c.defs_road0,
            c.defs_water0,
            c.motions_surface0,
            c.orders_marks0,
            c.paths_flags0
        );
        member(
            1,
            c.units_motion1,
            c.units_order1,
            c.units_seat1,
            c.units_pos1,
            c.units_size1,
            c.units_slot1,
            c.units_build1,
            c.units_flags1,
            c.defs_traits1,
            c.defs_depth1,
            c.defs_speed1,
            c.defs_road1,
            c.defs_water1,
            c.motions_surface1,
            c.orders_marks1,
            c.paths_flags1
        );
        member(
            2,
            c.units_motion2,
            c.units_order2,
            c.units_seat2,
            c.units_pos2,
            c.units_size2,
            c.units_slot2,
            c.units_build2,
            c.units_flags2,
            c.defs_traits2,
            c.defs_depth2,
            c.defs_speed2,
            c.defs_road2,
            c.defs_water2,
            c.motions_surface2,
            c.orders_marks2,
            c.paths_flags2
        );
        member(
            3,
            c.units_motion3,
            c.units_order3,
            c.units_seat3,
            c.units_pos3,
            c.units_size3,
            c.units_slot3,
            c.units_build3,
            c.units_flags3,
            c.defs_traits3,
            c.defs_depth3,
            c.defs_speed3,
            c.defs_road3,
            c.defs_water3,
            c.motions_surface3,
            c.orders_marks3,
            c.paths_flags3
        );
        member(
            4,
            c.units_motion4,
            c.units_order4,
            c.units_seat4,
            c.units_pos4,
            c.units_size4,
            c.units_slot4,
            c.units_build4,
            c.units_flags4,
            c.defs_traits4,
            c.defs_depth4,
            c.defs_speed4,
            c.defs_road4,
            c.defs_water4,
            c.motions_surface4,
            c.orders_marks4,
            c.paths_flags4
        );
        member(
            5,
            c.units_motion5,
            c.units_order5,
            c.units_seat5,
            c.units_pos5,
            c.units_size5,
            c.units_slot5,
            c.units_build5,
            c.units_flags5,
            c.defs_traits5,
            c.defs_depth5,
            c.defs_speed5,
            c.defs_road5,
            c.defs_water5,
            c.motions_surface5,
            c.orders_marks5,
            c.paths_flags5
        );
    }

    FormationHooks hooks() {
        FormationHooks h{};
        h.context = this;
        h.units = [](void* ctx, const KingdomsPlayer& seat) {
            auto& pool = static_cast<Scan*>(ctx)->units;
            return map::UnitWindow{&pool.at(seat.units_begin - 1), &pool.at(seat.units_end - 1)};
        };
        h.player = [](void* ctx, oa_ref32 ref) -> const KingdomsPlayer* {
            return &static_cast<Scan*>(ctx)->game.players[ref - 1];
        };
        h.slots = [](void* ctx, oa_ref32 ref) {
            if (ref == 2)
                return &static_cast<Scan*>(ctx)->other;
            OA_CHECK(ref == 1);
            return &static_cast<Scan*>(ctx)->slots;
        };
        h.definition = [](void* ctx, oa_ref32 ref) -> const KingdomsUnitDef* {
            return &static_cast<Scan*>(ctx)->defs.at(ref - 1);
        };
        h.order = [](void* ctx, oa_ref32 ref) -> const KingdomsOrder* {
            return &static_cast<Scan*>(ctx)->orders.at(ref - 1);
        };
        h.motion = [](void* ctx, oa_ref32 ref) -> const movement::Motion* {
            return &static_cast<Scan*>(ctx)->motions.at(ref - 1);
        };
        h.navigator = [](void* ctx, oa_ref32 ref) {
            return &static_cast<Scan*>(ctx)->paths.at(ref - 1);
        };
        return h;
    }
};

void check_scan() {
    for (const auto& c : scan_cases) {
        Scan s(c);
        const auto before = s;
        sim_scan_live_units(s.game, s.hooks());
        check_bytes(c, scan_table, scan_changes, before.slots, s.slots);
        check_bytes(c, scan_other, scan_changes, before.other, s.other);
        check_bytes(c, scan_paths, scan_changes, before.paths, s.paths);
        check_bytes(c, scan_units, scan_changes, before.units, s.units);
        check_bytes(c, scan_orders, scan_changes, before.orders, s.orders);
        check_bytes(c, scan_motions, scan_changes, before.motions, s.motions);
        check_bytes(c, scan_defs, scan_changes, before.defs, s.defs);
        check_bytes(c, scan_game, scan_changes, before.game, s.game);
    }
}

} // namespace

int main() {
    check_queries();
    check_scan();
    return oa::test::check_exit_status();
}
