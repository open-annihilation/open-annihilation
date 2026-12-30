// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Flight controls, changes of layer, and the two ground collision responses.
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdio>
#include <cstring>
#include <memory>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::movement;
namespace map = oa::kingdoms::sim::map;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/movement/tests/cases/flight_test.txt"
};

enum BankingBuffer : int8_t {
    banking_motion,
    banking_unit,
    banking_defn,
    banking_linked,
    banking_seat,
    banking_game,
    banking_target,
    banking_navigator,
    banking_table
};

struct BankingCase {
    const char* name{};
    oa::test::Ref motion_ref{};
    oa::test::Ref unit_ref{};
    oa::test::Ref delta{};
    oa::test::Ref motion_nav{};
    int32_t motion_along{};
    int32_t motion_cross{};
    int32_t motion_lateral{};
    int32_t motion_dx{};
    int32_t motion_dy{};
    int32_t motion_dz{};
    int32_t motion_speed{};
    int16_t motion_turn{};
    uint16_t motion_flags{};
    uint16_t unit_slot{};
    oa::test::Ref unit_linked{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int16_t unit_cx{};
    int16_t unit_cz{};
    int16_t unit_fx{};
    int16_t unit_fz{};
    uint16_t unit_heading{};
    uint32_t unit_grid{};
    oa::test::Ref unit_kind{};
    oa::test::Ref unit_player{};
    int32_t unit_limit{};
    uint32_t unit_state{};
    int32_t defn_brake{};
    int32_t defn_accel{};
    int32_t defn_water{};
    int32_t defn_road{};
    int32_t defn_bank{};
    int32_t defn_pitch{};
    uint16_t defn_rate{};
    uint16_t linked_surface{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    int32_t game_gravity{};
    uint32_t game_outside{};
    uint32_t game_tick{};
    int32_t target_tx{};
    int32_t target_ty{};
    int32_t target_tz{};
    int32_t target_vx{};
    int32_t target_vz{};
    uint16_t target_face{};
    oa::test::Ref navigator_methods{};
    oa::test::Ref match_slot{};
    /// Index into banking_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& banking_cases = reference_file.cases<BankingCase, 3>("banking");
inline const auto& banking_changes = reference_file.changes<36>("banking");

enum FlightBuffer : int8_t {
    flight_motion,
    flight_unit,
    flight_defn,
    flight_linked,
    flight_seat,
    flight_game,
    flight_target,
    flight_navigator,
    flight_table
};

struct FlightCase {
    const char* name{};
    oa::test::Ref motion_ref{};
    oa::test::Ref unit_ref{};
    oa::test::Ref motion_nav{};
    int32_t motion_along{};
    int32_t motion_cross{};
    int32_t motion_lateral{};
    int32_t motion_dx{};
    int32_t motion_dy{};
    int32_t motion_dz{};
    int32_t motion_speed{};
    int16_t motion_turn{};
    uint16_t motion_flags{};
    uint16_t unit_slot{};
    oa::test::Ref unit_linked{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int16_t unit_cx{};
    int16_t unit_cz{};
    int16_t unit_fx{};
    int16_t unit_fz{};
    uint16_t unit_heading{};
    uint32_t unit_grid{};
    oa::test::Ref unit_kind{};
    oa::test::Ref unit_player{};
    int32_t unit_limit{};
    uint32_t unit_state{};
    int32_t defn_brake{};
    int32_t defn_accel{};
    int32_t defn_water{};
    int32_t defn_road{};
    int32_t defn_bank{};
    int32_t defn_pitch{};
    uint16_t defn_rate{};
    uint16_t linked_surface{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    int32_t game_gravity{};
    uint32_t game_outside{};
    uint32_t game_tick{};
    int32_t target_tx{};
    int32_t target_ty{};
    int32_t target_tz{};
    int32_t target_vx{};
    int32_t target_vz{};
    uint16_t target_face{};
    oa::test::Ref navigator_methods{};
    oa::test::Ref match_slot{};
    /// Index into flight_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flight_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlightCalled : uint8_t { flight_calls_aim, flight_calls_start };

inline const auto& flight_cases = reference_file.cases<FlightCase, 25>("flight");
inline const auto& flight_changes = reference_file.changes<696>("flight");
inline const auto& flight_calls = reference_file.calls<FlightCalled, 9, 26>("flight");

enum GroundBuffer : int8_t {
    ground_motion,
    ground_unit,
    ground_defn,
    ground_linked,
    ground_seat,
    ground_game,
    ground_target,
    ground_navigator,
    ground_table
};

struct GroundCase {
    const char* name{};
    oa::test::Ref motion_ref{};
    oa::test::Ref unit_ref{};
    oa::test::Ref motion_nav{};
    int32_t motion_along{};
    int32_t motion_cross{};
    int32_t motion_lateral{};
    int32_t motion_dx{};
    int32_t motion_dy{};
    int32_t motion_dz{};
    int32_t motion_speed{};
    int16_t motion_turn{};
    uint16_t motion_flags{};
    uint16_t unit_slot{};
    oa::test::Ref unit_linked{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int16_t unit_cx{};
    int16_t unit_cz{};
    int16_t unit_fx{};
    int16_t unit_fz{};
    uint16_t unit_heading{};
    uint32_t unit_grid{};
    oa::test::Ref unit_kind{};
    oa::test::Ref unit_player{};
    int32_t unit_limit{};
    uint32_t unit_state{};
    int32_t defn_brake{};
    int32_t defn_accel{};
    int32_t defn_water{};
    int32_t defn_road{};
    int32_t defn_bank{};
    int32_t defn_pitch{};
    uint16_t defn_rate{};
    uint8_t defn_mobile{};
    uint32_t defn_yard{};
    int16_t defn_width{};
    int16_t defn_height{};
    uint16_t linked_surface{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    int32_t game_gravity{};
    uint32_t game_outside{};
    uint32_t game_tick{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t target_tx{};
    int32_t target_ty{};
    int32_t target_tz{};
    int32_t target_vx{};
    int32_t target_vz{};
    uint16_t target_face{};
    oa::test::Ref navigator_methods{};
    oa::test::Ref match_slot{};
    /// Index into ground_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ground_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GroundCalled : uint8_t { ground_calls_check, ground_calls_clear, ground_calls_link };

inline const auto& ground_cases = reference_file.cases<GroundCase, 27>("ground");
inline const auto& ground_changes = reference_file.changes<397>("ground");
inline const auto& ground_calls = reference_file.calls<GroundCalled, 5, 32>("ground");

enum StopBuffer : int8_t {
    stop_motion,
    stop_unit,
    stop_defn,
    stop_linked,
    stop_seat,
    stop_game,
    stop_target,
    stop_navigator,
    stop_table
};

struct StopCase {
    const char* name{};
    oa::test::Ref motion_ref{};
    oa::test::Ref unit_ref{};
    int32_t mode{};
    oa::test::Ref motion_nav{};
    int32_t motion_along{};
    int32_t motion_cross{};
    int32_t motion_lateral{};
    int32_t motion_dx{};
    int32_t motion_dy{};
    int32_t motion_dz{};
    int32_t motion_speed{};
    int16_t motion_turn{};
    uint16_t motion_flags{};
    uint16_t unit_slot{};
    oa::test::Ref unit_linked{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int16_t unit_cx{};
    int16_t unit_cz{};
    int16_t unit_fx{};
    int16_t unit_fz{};
    uint16_t unit_heading{};
    uint32_t unit_grid{};
    oa::test::Ref unit_kind{};
    oa::test::Ref unit_player{};
    int32_t unit_limit{};
    uint32_t unit_state{};
    int32_t defn_brake{};
    int32_t defn_accel{};
    int32_t defn_water{};
    int32_t defn_road{};
    int32_t defn_bank{};
    int32_t defn_pitch{};
    uint16_t defn_rate{};
    uint16_t linked_surface{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    int32_t game_gravity{};
    uint32_t game_outside{};
    uint32_t game_tick{};
    int32_t target_tx{};
    int32_t target_ty{};
    int32_t target_tz{};
    int32_t target_vx{};
    int32_t target_vz{};
    uint16_t target_face{};
    oa::test::Ref navigator_methods{};
    oa::test::Ref match_slot{};
    /// Index into stop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StopCalled : uint8_t { stop_calls_send };

inline const auto& stop_cases = reference_file.cases<StopCase, 4>("stop");
inline const auto& stop_changes = reference_file.changes<51>("stop");
inline const auto& stop_calls = reference_file.calls<StopCalled, 3, 3>("stop");

struct Fixture {
    Motion motion{};
    Motion linked{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    KingdomsPlayer seat{};
    KingdomsGame game{};
    uint32_t calls{};

    explicit Fixture(const auto& row) {
        motion.navigator = 1;
        motion.along = row.motion_along;
        motion.cross = row.motion_cross;
        motion.lateral = row.motion_lateral;
        motion.damped_x = row.motion_dx;
        motion.damped_y = row.motion_dy;
        motion.damped_z = row.motion_dz;
        motion.speed = row.motion_speed;
        motion.turn = row.motion_turn;
        motion.flags = row.motion_flags;
        linked.flags = row.linked_surface;
        unit.motion = 1;
        unit.def = 1;
        unit.seat = 1;
        unit.slot_index = row.unit_slot;
        unit.pos_x = row.unit_x;
        unit.pos_y = row.unit_y;
        unit.pos_z = row.unit_z;
        unit.cell[0] = row.unit_cx;
        unit.cell[1] = row.unit_cz;
        unit.footprint_x = row.unit_fx;
        unit.footprint_z = row.unit_fz;
        unit.heading = row.unit_heading;
        unit.held_altitude = static_cast<int32_t>(row.unit_grid);
        unit.speed_limit = row.unit_limit;
        unit.flags = row.unit_state;
        def.brake_rate = row.defn_brake;
        def.acceleration = row.defn_accel;
        def.road_multiplier = row.defn_road;
        def.water_multiplier = row.defn_water;
        def.bank_scale = row.defn_bank;
        def.pitch_scale = row.defn_pitch;
        def.turn_rate = row.defn_rate;
        seat.occupied = row.seat_occupied;
        seat.status = row.seat_status;
        game.gravity = row.game_gravity;
        game.altitude_limit = static_cast<int32_t>(row.game_outside);
        game.sim_tick = row.game_tick;
    }

    UnitLinks links() const { return {&def, &seat, nullptr, &linked, nullptr}; }
};

/// Applies the recorded changes to the input, then compares every byte of both records.
template <class Case, class Change, class Run>
void compare(const Case& row, const Change* changes, Run run) {
    auto f = std::make_unique<Fixture>(row);
    auto expected_motion = f->motion;
    auto expected_unit = f->unit;
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        if (change.buffer == row.motion_ref.buffer && change.offset < sizeof expected_motion)
            reinterpret_cast<unsigned char*>(&expected_motion)[change.offset] = change.value;
        else if (change.buffer == row.unit_ref.buffer && change.offset < sizeof expected_unit)
            reinterpret_cast<unsigned char*>(&expected_unit)[change.offset] = change.value;
        else
            OA_CHECK(false);
    }
    run(*f);
    const bool motion_ok = std::memcmp(&f->motion, &expected_motion, sizeof expected_motion) == 0;
    const bool unit_ok = std::memcmp(&f->unit, &expected_unit, sizeof expected_unit) == 0;
    if (!motion_ok || !unit_ok)
        std::fprintf(
            stderr,
            "%s: velocity %d %d %d speed %d bank %u pitch %u\n",
            row.name,
            f->motion.along,
            f->motion.cross,
            f->motion.lateral,
            f->motion.speed,
            unsigned(f->unit.bank),
            unsigned(f->unit.pitch)
        );
    OA_CHECK(motion_ok);
    OA_CHECK(unit_ok);
}

void stop(const StopCase& row, Fixture& f) {
    struct StopLog {
        Fixture& state;
        const StopCase& input;
    };

    StopLog log{f, row};
    ClassMotionHooks hooks{};
    hooks.context = &log;
    hooks.send_activity = [](void* context, KingdomsUnit& unit, int32_t kind, int32_t active) {
        auto& [state, input] = *static_cast<StopLog*>(context);
        const auto& expected = stop_calls[input.first_call + state.calls++];
        OA_CHECK(&state.unit == &unit && expected.arguments[0].buffer == stop_unit);
        OA_CHECK(kind == expected.arguments[1].offset && active == expected.arguments[2].offset);
        // A landing unit has stopped and levelled out by now, but is still in its old layer.
        const bool lands = input.mode == 1;
        OA_CHECK(state.motion.speed == (lands ? 0 : input.motion_speed));
        OA_CHECK(state.motion.flags == input.motion_flags);
        OA_CHECK((unit.bank != 0) == lands && (unit.pitch != 0) == lands);
    };
    sim_set_motion_mode(f.motion, f.unit, f.game, f.links(), row.mode, hooks);
    OA_CHECK(f.calls == row.call_count);
}

void fly(const FlightCase& row, Fixture& f) {
    ClassMotionHooks hooks{};
    hooks.context = &f;
    FlightCase target_row = row;
    LiveNavigator live{&target_row};
    hooks.navigator_aim = [](void* context,
                             void* object,
                             map::CellPoint* goal,
                             map::CellPoint* desired,
                             uint16_t* heading) {
        auto& state = *static_cast<Fixture*>(context);
        ++state.calls;
        const auto& target = *static_cast<const FlightCase*>(object);
        const auto& call = flight_calls[target.first_call];
        OA_CHECK(
            call.called == flight_calls_aim && call.arguments[0].buffer == target.motion_nav.buffer
        );
        OA_CHECK(goal != nullptr && desired != nullptr && heading != nullptr);
        *goal = {target.target_tx, target.target_ty, target.target_tz};
        *desired = {target.target_vx, 0, target.target_vz};
        *heading = target.target_face;
    };

    struct TurnLog {
        Fixture& state;
        const FlightCase& input;
    };

    TurnLog log{f, row};
    oa::kingdoms::sim::script::calls::ScriptCallHooks scripts{};
    scripts.context = &log;
    scripts.start_named_script = [](void* context,
                                    oa_ref32 script,
                                    const char* name,
                                    oa_ref32 callback,
                                    int32_t now,
                                    int32_t count,
                                    int32_t degrees,
                                    int32_t second,
                                    int32_t third,
                                    int32_t fourth) {
        auto& seen = *static_cast<TurnLog*>(context);
        OA_CHECK(seen.state.calls == 1 && seen.input.call_count == 2);
        const auto& call = flight_calls[seen.input.first_call + seen.state.calls++];
        const auto& args = call.arguments;
        OA_CHECK(call.called == flight_calls_start && std::strcmp(name, "TurnDirection") == 0);
        OA_CHECK(script == args[0].offset && callback == args[2].offset && now == args[3].offset);
        OA_CHECK(count == args[4].offset && static_cast<uint32_t>(degrees) == args[5].offset);
        OA_CHECK(second == args[6].offset && third == args[7].offset && fourth == args[8].offset);
        return static_cast<int32_t>(call.result.offset);
    };
    sim_step_flyer_velocity(f.motion, f.unit, f.game, f.links(), live, hooks, scripts);
    OA_CHECK(f.calls == row.call_count);
}

struct PlotLog {
    Fixture& f;
    uint32_t grid{};
    uint32_t stamps{};
    uint32_t notes{};
    uint32_t yards{};
};

void ground_step(const GroundCase& row, Fixture& f) {
    map::MapWorld world{};
    world.game = &f.game;
    f.game.map_tiles_x = row.game_width;
    f.game.map_tiles_y = row.game_height;
    f.def.bmcode = row.defn_mobile;
    map::MapPlot plots[42]{};
    world.plots = plots;
    f.def.yard = row.defn_yard;
    f.def.footprint_x = row.defn_width;
    f.def.footprint_z = row.defn_height;
    KingdomsUnit occupants[2]{};
    if (row.defn_width != 0) {
        occupants[1].flags = 0x1000000;
        occupants[1].slot_index = 1;
        occupants[1].motion = 1;
        world.units = occupants;
        world.units_end = occupants + 1;
        plots[3 * 7 + 4].ground_unit = 1;
        plots[3 * 7 + 4].feature = 0xffff;
    }
    PlotLog log{f, row.game_outside};
    map::FootprintHooks hooks{};
    hooks.context = &log;
    hooks.grid_link = [](void* context, KingdomsUnit& unit) {
        auto& seen = *static_cast<PlotLog*>(context);
        OA_CHECK(&unit == &seen.f.unit && seen.f.calls++ == 0);
        return &seen.grid;
    };
    hooks.stamp_class_grids = [](void* context, KingdomsUnit& unit) {
        auto& seen = *static_cast<PlotLog*>(context);
        OA_CHECK(&unit == &seen.f.unit && seen.f.calls == 1);
        ++seen.stamps;
    };
    hooks.note_motion_tick = [](void* context, oa_ref32 ref, uint32_t tick) {
        auto& seen = *static_cast<PlotLog*>(context);
        OA_CHECK(ref == seen.f.unit.motion && tick == seen.f.game.sim_tick && seen.stamps == 1);
        ++seen.notes;
    };
    hooks.retarget_grid_link = [](void* context, KingdomsUnit& unit, uint32_t link) {
        auto& seen = *static_cast<PlotLog*>(context);
        OA_CHECK(&unit == &seen.f.unit && seen.f.calls++ == 1 && seen.notes == 1);
        OA_CHECK(link == (seen.f.game.map_tiles_x == 0 ? seen.grid : 0u));
    };
    // A map with no cells admits only air moves. The small map also checks the
    // column and row used for the footprint test and the new occupancy.
    hooks.yard_bytes = [](void* context, const KingdomsUnit& unit) -> const uint8_t* {
        auto& seen = *static_cast<PlotLog*>(context);
        OA_CHECK(&unit == &seen.f.unit);
        ++seen.yards;
        static constexpr uint8_t yard[]{1};
        return yard;
    };
    sim_step_carried_or_ground(f.motion, f.unit, f.game, f.links(), {}, world, hooks);
    uint32_t observed = 0;
    for (uint32_t i = 0; i < row.call_count; ++i) {
        const auto& call = ground_calls[row.first_call + i];
        if (call.called == ground_calls_check) {
            OA_CHECK(i == 0 && call.arguments[0].buffer == row.unit_kind.buffer);
            OA_CHECK(static_cast<uint16_t>(call.arguments[1].offset) == row.unit_slot);
            OA_CHECK(
                call.arguments[3].offset == (row.motion_flags & 3) && call.arguments[4].offset == 0
            );
            int32_t height{};
            OA_CHECK(
                map::map_test_move_cells(
                    f.def,
                    nullptr,
                    row.unit_slot,
                    static_cast<uint32_t>(call.arguments[2].offset),
                    static_cast<int32_t>(call.arguments[3].offset),
                    0,
                    height,
                    world,
                    hooks
                ) == call.result.offset
            );
        } else {
            OA_CHECK(call.arguments[0].buffer == ground_unit);
            OA_CHECK(call.called == (observed == 0 ? ground_calls_clear : ground_calls_link));
            ++observed;
        }
    }
    OA_CHECK(f.calls == observed);
    OA_CHECK(log.yards == (row.defn_yard != 0 ? 1u : 0u));
    if (row.game_width == 7 && row.game_height == 6 && row.defn_width == 0)
        OA_CHECK(plots[3 * 7 + 4].ground_unit == 7);
}

} // namespace

int main() {
    for (const auto& row : banking_cases)
        compare(row, banking_changes, [&](Fixture& f) {
            const int32_t delta[]{row.target_tx, row.target_ty, row.target_tz};
            sim_damp_and_bank(f.motion, f.unit, f.game, f.links(), delta);
        });
    for (const auto& row : stop_cases)
        compare(row, stop_changes, [&](Fixture& f) { stop(row, f); });
    for (const auto& row : flight_cases)
        compare(row, flight_changes, [&](Fixture& f) { fly(row, f); });
    for (const auto& row : ground_cases)
        compare(row, ground_changes, [&](Fixture& f) { ground_step(row, f); });
    return oa::test::check_exit_status();
}
