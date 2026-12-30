// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Flying orders, their stored bytes and the unit links and range reads they request.
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/orders/air_patrol.hpp"
#include "oa/kingdoms/sim/orders/landing_orders.hpp"
#include "oa/kingdoms/sim/orders/vtol_flight.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <type_traits>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::orders;
using map::CellPoint;

static_assert(std::is_same_v<OrderTarget, AirPatrolGoal>);
static_assert(std::is_same_v<OrderTarget, FlightGoal>);
static_assert(std::is_same_v<OrderTarget, AirGoal>);
static_assert(std::is_same_v<OrderTarget, map::AimPosition>);
static_assert(std::is_same_v<OrderTarget, movement::VtolGoal>);
static_assert(std::is_same_v<OrderTarget::Saved, movement::AirborneGoalRecord>);

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/orders/tests/cases/flying_goal_test.txt"
};

enum BearingBuffer : int8_t { bearing_goal };

struct BearingCase {
    oa::test::Ref goal_ref{};
    uint16_t value{};
    uint16_t goal_flags{};
    /// Index into bearing_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& bearing_cases = reference_file.cases<BearingCase, 1>("bearing");
inline const auto& bearing_changes = reference_file.changes<3>("bearing");

enum RadiusBuffer : int8_t { radius_goal };

struct RadiusCase {
    oa::test::Ref goal_ref{};
    int16_t value{};
    uint16_t goal_flags{};
    /// Index into radius_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& radius_cases = reference_file.cases<RadiusCase, 1>("radius");
inline const auto& radius_changes = reference_file.changes<3>("radius");

enum AltitudeBuffer : int8_t { altitude_goal, altitude_game };

struct AltitudeCase {
    oa::test::Ref goal_ref{};
    int16_t value{};
    uint16_t goal_flags{};
    int32_t goal_point[3]{};
    uint8_t game_sea{};
    oa::test::Ref match{};
    /// Index into altitude_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into altitude_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AltitudeCalled : uint8_t { altitude_calls_sample };

inline const auto& altitude_cases = reference_file.cases<AltitudeCase, 6>("altitude");
inline const auto& altitude_changes = reference_file.changes<27>("altitude");
inline const auto& altitude_calls = reference_file.calls<AltitudeCalled, 1, 7>("altitude");

enum FollowBuffer : int8_t {
    follow_goal,
    follow_order,
    follow_target,
    follow_unit,
    follow_definition,
    follow_weapon
};

struct FollowCase {
    oa::test::Ref goal_ref{};
    oa::test::Ref order_ref{};
    oa::test::Ref target_ref{};
    oa::test::Ref goal_order{};
    uint32_t goal_owner{};
    uint16_t goal_flags{};
    int16_t goal_radius{};
    int16_t goal_altitude{};
    int32_t goal_distance{};
    oa::test::Ref order_unit{};
    uint32_t order_bound{};
    oa::test::Ref order_link{};
    uint32_t order_token{};
    oa::test::Ref target_definition{};
    uint32_t target_flags{};
    int32_t unit_point[3]{};
    oa::test::Ref unit_weapon{};
    uint32_t unit_flags{};
    uint32_t definition_traits{};
    int32_t weapon_range{};
    oa::test::Ref result{};
    /// Index into follow_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into follow_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FollowCalled : uint8_t { follow_calls_init, follow_calls_bind, follow_calls_slot };

using FollowCall = oa::test::Call<FollowCalled, 3>;

inline const auto& follow_cases = reference_file.cases<FollowCase, 4>("follow");
inline const auto& follow_changes = reference_file.changes<78>("follow");
inline const auto& follow_calls = reference_file.calls<FollowCalled, 3, 11>("follow");

enum SeekBuffer : int8_t { seek_goal, seek_order, seek_start, seek_delta };

struct SeekCase {
    oa::test::Ref goal_ref{};
    oa::test::Ref order_ref{};
    oa::test::Ref start_ref{};
    oa::test::Ref delta_ref{};
    uint32_t goal_owner{};
    oa::test::Ref goal_order{};
    uint16_t goal_flags{};
    uint16_t goal_hold{};
    uint16_t goal_heading{};
    uint32_t order_bound{};
    int32_t start_point[3]{};
    int32_t delta_step[3]{};
    oa::test::Ref result{};
    /// Index into seek_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& seek_cases = reference_file.cases<SeekCase, 1>("seek");
inline const auto& seek_changes = reference_file.changes<17>("seek");

enum AdvanceBuffer : int8_t {
    advance_goal,
    advance_out,
    advance_unit,
    advance_motion,
    advance_definition
};

struct AdvanceCase {
    oa::test::Ref goal_ref{};
    oa::test::Ref out_ref{};
    uint16_t goal_flags{};
    int32_t goal_point[3]{};
    int32_t goal_step[3]{};
    uint16_t goal_heading{};
    oa::test::Ref goal_unit{};
    oa::test::Ref unit_motion{};
    oa::test::Ref unit_definition{};
    uint16_t motion_flags{};
    uint16_t definition_rate{};
    int32_t definition_road{};
    int32_t definition_water{};
    int32_t result{};
    /// Index into advance_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& advance_cases = reference_file.cases<AdvanceCase, 10>("advance");
inline const auto& advance_changes = reference_file.changes<143>("advance");

enum NearBuffer : int8_t { near_goal, near_unit };

struct NearCase {
    oa::test::Ref goal_ref{};
    oa::test::Ref unit_ref{};
    int32_t goal_point[3]{};
    int32_t unit_point[3]{};
    int32_t result{};
};

inline const auto& near_cases = reference_file.cases<NearCase, 7>("near");

enum FacingBuffer : int8_t { facing_goal, facing_out, facing_unit };

struct FacingCase {
    oa::test::Ref goal_ref{};
    oa::test::Ref out_ref{};
    uint16_t goal_flags{};
    int32_t goal_point[3]{};
    uint16_t goal_heading{};
    oa::test::Ref goal_unit{};
    int32_t unit_point[3]{};
    uint16_t unit_heading{};
    int32_t result{};
    /// Index into facing_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& facing_cases = reference_file.cases<FacingCase, 4>("facing");
inline const auto& facing_changes = reference_file.changes<6>("facing");

/// Checks the entire record, including bytes that should have stayed put.
template <class T, class Case, class Changes>
void check_image(
    const T& before, const T& after, const Case& c, const Changes& changes, int buffer
) {
    using Bytes = std::array<uint8_t, sizeof(T)>;
    auto expected = std::bit_cast<Bytes>(before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        if (change.buffer == buffer)
            expected.at(change.offset) = change.value;
    }
    OA_CHECK(std::bit_cast<Bytes>(after) == expected);
}

CellPoint point(const int32_t (&v)[3]) {
    return {v[0], v[1], v[2]};
}

void set_position(KingdomsUnit& unit, const int32_t (&v)[3]) {
    unit.pos_x = v[0];
    unit.pos_y = v[1];
    unit.pos_z = v[2];
}

void setters() {
    for (const auto& c : bearing_cases) {
        OrderTarget g{};
        g.flags = c.goal_flags;
        auto before = g;
        air_goal_set_bearing(g, c.value);
        check_image(before, g, c, bearing_changes, bearing_goal);
    }
    for (const auto& c : radius_cases) {
        OrderTarget g{};
        g.flags = c.goal_flags;
        auto before = g;
        air_goal_set_arrival_radius(g, c.value);
        check_image(before, g, c, radius_changes, radius_goal);
    }
    for (const auto& c : altitude_cases) {
        OrderTarget g{};
        g.flags = c.goal_flags;
        g.position_x = c.goal_point[0];
        g.position_y = c.goal_point[1];
        g.position_z = c.goal_point[2];
        auto before = g;
        KingdomsGame game{};
        game.sea_level = c.game_sea;
        game.map_tiles_x = 2;
        game.map_tiles_y = 2;
        std::array<map::MapPlot, 4> plots{};
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = altitude_calls[c.first_call + i];
            OA_CHECK(call.called == altitude_calls_sample && call.argument_count == 1);
            OA_CHECK(call.arguments[0].buffer == altitude_goal && call.arguments[0].offset == 38);
            for (auto& plot : plots)
                plot.height = static_cast<uint8_t>(call.result.offset);
        }
        air_goal_set_altitude(g, c.value, game, plots);
        check_image(before, g, c, altitude_changes, altitude_goal);
    }
}

struct Match {
    KingdomsUnit unit{};
    KingdomsUnit target{};
    KingdomsUnitDef def{};
    KingdomsWeapon weapon{};
    movement::Motion motion{};
    oa_ref32 flying{};
    oa_ref32 linked{};
    uint32_t next{};
    uint32_t end{};

    const FollowCall& take(FollowCalled which, int count) {
        OA_CHECK(next < end);
        if (next >= end)
            return follow_calls[0];
        const auto& call = follow_calls[next++];
        OA_CHECK(call.called == which && call.argument_count == count);
        return call;
    }

    static Match& get(void* ctx) { return *static_cast<Match*>(ctx); }

    FlyingGoalHooks tables() {
        FlyingGoalHooks hooks{};
        hooks.context = this;
        hooks.unit = [](void* ctx, oa_ref32 ref) -> KingdomsUnit& {
            auto& m = get(ctx);
            OA_CHECK(ref == m.flying || ref == m.linked);
            return ref == m.flying ? m.unit : m.target;
        };
        hooks.definition = [](void* ctx, oa_ref32 ref) -> const KingdomsUnitDef& {
            auto& m = get(ctx);
            OA_CHECK(ref == (m.linked == 0 ? m.unit.def : m.target.def));
            return m.def;
        };
        hooks.motion = [](void* ctx, oa_ref32 ref) -> const movement::Motion& {
            auto& m = get(ctx);
            OA_CHECK(ref == m.unit.motion);
            return m.motion;
        };
        hooks.selected_slot = [](void* ctx, const KingdomsUnit& unit) {
            auto& m = get(ctx);
            const auto& call = m.take(follow_calls_slot, 1);
            OA_CHECK(call.arguments[0].buffer == follow_unit && &unit == &m.unit);
            return static_cast<uint32_t>(call.result.offset);
        };
        hooks.weapon = [](void* ctx, oa_ref32 ref) -> const KingdomsWeapon& {
            OA_CHECK(ref == follow_weapon);
            return get(ctx).weapon;
        };
        return hooks;
    }

    movement::GoalHooks links() {
        movement::GoalHooks hooks{};
        hooks.context = this;
        hooks.link_make =
            [](void* ctx, movement::AirborneLink* link, KingdomsUnit* unit, uint32_t extra) {
                auto& m = get(ctx);
                const auto& call = m.take(follow_calls_init, 3);
                OA_CHECK(call.arguments[0].buffer == follow_goal && call.arguments[0].offset == 22);
                OA_CHECK(
                    unit == nullptr && call.arguments[1].offset == 0 &&
                    extra == call.arguments[2].offset
                );
                *link = {};
            };
        hooks.link_rebind = [](void* ctx, movement::AirborneLink* link, KingdomsUnit* unit) {
            auto& m = get(ctx);
            const auto& call = m.take(follow_calls_bind, 2);
            OA_CHECK(call.arguments[0].buffer == follow_goal && call.arguments[0].offset == 22);
            OA_CHECK(call.arguments[1].buffer == follow_target && unit == &m.target);
            OA_CHECK(link->unit == 0);
            link->unit = m.linked;
        };
        return hooks;
    }
};

void follow() {
    for (const auto& c : follow_cases) {
        Match m{};
        m.flying = c.order_bound;
        m.linked = c.order_token;
        m.next = c.first_call;
        m.end = m.next + c.call_count;
        m.target.def = c.target_definition.buffer;
        m.target.flags = c.target_flags;
        m.def.trait_flags = c.definition_traits;
        set_position(m.unit, c.unit_point);
        m.unit.flags = c.unit_flags;
        m.unit.weapons[1].weapon = c.unit_weapon.buffer;
        m.weapon.range = c.weapon_range;
        KingdomsOrder order{};
        order.self = c.goal_owner;
        order.bound = c.order_bound;
        OrderTarget g{};
        g.flags = c.goal_flags;
        g.arrival_radius = c.goal_radius;
        g.altitude = c.goal_altitude;
        g.stand_off = c.goal_distance;
        auto before = g;
        // Goal kinds use the queue's kind codes and the owner uses its slot.
        before.owner = {2, c.goal_owner};
        auto& result = air_goal_follow_unit(g, order, m.target, m.links(), m.tables());
        OA_CHECK(c.result.buffer == follow_goal && &result == &g);
        OA_CHECK(m.next == m.end);
        check_image(before, g, c, follow_changes, follow_goal);
    }
}

/// Bound point goals also install a fresh link before following the target.
void bound_point() {
    const auto& c = follow_cases[0];
    Match m{};
    m.linked = c.order_token;
    m.target.flags = c.target_flags;
    m.next = c.first_call;
    m.end = m.next + c.call_count;
    movement::GoalNavigator navigator{};
    navigator.unit = c.order_bound;
    OrderTarget goal{};
    auto& result = movement::path_init_vtol_goal_bound(
        goal, &navigator, &m.target, point(c.unit_point), m.links()
    );
    OA_CHECK(&result == &goal && m.next == m.end && goal.target == c.order_token);
}

/// A missing table or an invalid slot must stop before any out-of-bounds access.
void invalid_table() {
    for (bool bad_slot : {false, true}) {
        oa::test::expect_abort([&] {
            Match m{};
            const auto& c = follow_cases[3];
            m.flying = c.order_bound;
            m.linked = c.order_token;
            m.target.flags = c.target_flags;
            m.def.trait_flags = c.definition_traits;
            m.unit.flags = c.unit_flags;
            m.next = c.first_call;
            m.end = m.next + c.call_count;
            KingdomsOrder order{};
            order.bound = c.order_bound;
            OrderTarget goal{};
            auto hooks = m.tables();
            hooks.selected_slot = nullptr;
            if (bad_slot)
                hooks.selected_slot = [](void*, const KingdomsUnit&) { return 3u; };
            air_goal_follow_unit(goal, order, m.target, m.links(), hooks);
        });
    }
}

void seek() {
    for (const auto& c : seek_cases) {
        KingdomsOrder order{};
        order.self = c.goal_owner;
        order.bound = c.order_bound;
        SeekGoal g{};
        g.flags = c.goal_flags;
        g.heading = c.goal_heading;
        g.hold = c.goal_hold;
        auto before = g;
        before.owner = {3, c.goal_owner};
        auto& result = air_goal_seek(g, order, point(c.start_point), point(c.delta_step));
        OA_CHECK(c.result.buffer == seek_goal && &result == &g);
        check_image(before, g, c, seek_changes, seek_goal);
    }
    for (const auto& c : advance_cases) {
        Match m{};
        m.flying = c.goal_unit.buffer;
        m.unit.def = c.unit_definition.buffer;
        m.unit.motion = c.unit_motion.buffer;
        m.def.turn_rate = c.definition_rate;
        m.def.road_multiplier = c.definition_road;
        m.def.water_multiplier = c.definition_water;
        m.motion.flags = c.motion_flags;
        SeekGoal g{};
        g.unit = m.flying;
        g.flags = c.goal_flags;
        g.point = point(c.goal_point);
        g.step = point(c.goal_step);
        g.heading = c.goal_heading;
        auto before = g;
        CellPoint out{};
        OA_CHECK(air_goal_step(g, out, m.tables()) == c.result);
        check_image(before, g, c, advance_changes, advance_goal);
        check_image(CellPoint{}, out, c, advance_changes, advance_out);
    }
    for (const auto& c : near_cases) {
        SeekGoal g{};
        g.point = point(c.goal_point);
        KingdomsUnit unit{};
        set_position(unit, c.unit_point);
        OA_CHECK(air_goal_near(g, unit) == c.result);
    }
    for (const auto& c : facing_cases) {
        Match m{};
        m.flying = c.goal_unit.buffer;
        m.unit.heading = c.unit_heading;
        set_position(m.unit, c.unit_point);
        SeekGoal g{};
        g.unit = m.flying;
        g.flags = c.goal_flags;
        g.point = point(c.goal_point);
        g.heading = c.goal_heading;
        uint16_t heading{};
        OA_CHECK(air_goal_heading(g, heading, m.tables()) == c.result);
        check_image(uint16_t{}, heading, c, facing_changes, facing_out);
    }
}
} // namespace

int main() {
    setters();
    follow();
    bound_point();
    invalid_table();
    seek();
    return oa::test::check_exit_status();
}
