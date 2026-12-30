// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/movement/ground.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <memory>

namespace {

using oa::kingdoms::KingdomsCarryRecord;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::oa_ref32;
namespace map = oa::kingdoms::sim::map;
namespace movement = oa::kingdoms::sim::movement;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/movement/tests/cases/carry_links_test.txt"};

enum ReceiveCarryBuffer : int8_t { receive_carry_units, receive_carry_game, receive_carry_link, receive_carry_motion, receive_carry_seat, receive_carry_kind, receive_carry_bucket };

struct ReceiveCarryCase {
    oa::test::Ref message{};
    uint32_t play{};
    oa::test::Ref units_motion{};
    oa::test::Ref units_bucket{};
    oa::test::Ref units_old{};
    oa::test::Ref units_head{};
    oa::test::Ref units_next{};
    oa::test::Ref units_seat{};
    int8_t units_piece{};
    uint32_t units_flags{};
    oa::test::Ref units_carrier{};
    oa::test::Ref units_target_head{};
    oa::test::Ref units_definition{};
    uint32_t units_target_flags{};
    oa::test::Ref units_old_head{};
    uint32_t units_old_flags{};
    oa::test::Ref units_sibling_next{};
    uint16_t units_slot{};
    uint16_t units_target_slot{};
    int32_t units_position[3]{};
    int32_t units_other_position[3]{};
    uint32_t units_motion_ref{};
    uint32_t units_seat_ref{};
    uint32_t units_kind_ref{};
    oa::test::Ref game_pool{};
    uint32_t game_base{};
    oa::test::Ref game_end{};
    uint32_t game_first{};
    uint32_t game_second{};
    uint16_t link_child{};
    uint16_t link_parent{};
    int8_t link_piece{};
    uint8_t link_mode{};
    uint8_t link_type{};
    uint32_t motion_speed{};
    uint32_t motion_velocity[3]{};
    uint16_t motion_flags{};
    uint32_t seat_active{};
    uint8_t seat_role{};
    uint32_t kind_flags{};
    oa::test::Ref bucket_head{};
    oa::test::Ref world{};
    /// Index into receive_carry_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into receive_carry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReceiveCarryCalled : uint8_t { receive_carry_calls_sound, receive_carry_calls_effect, receive_carry_calls_orders, receive_carry_calls_refresh };

inline const auto& receive_carry_cases = reference_file.cases<ReceiveCarryCase, 22>("receive_carry");
inline const auto& receive_carry_changes = reference_file.changes<191>("receive_carry");
inline const auto& receive_carry_calls = reference_file.calls<ReceiveCarryCalled, 3, 30>("receive_carry");

enum SendCarryBuffer : int8_t { send_carry_units, send_carry_game, send_carry_motion, send_carry_seat, send_carry_kind, send_carry_bucket };

struct SendCarryCase {
    oa::test::Ref child{};
    oa::test::Ref parent{};
    int32_t piece{};
    int32_t mode{};
    uint32_t play{};
    oa::test::Ref units_motion{};
    oa::test::Ref units_bucket{};
    oa::test::Ref units_old{};
    oa::test::Ref units_head{};
    oa::test::Ref units_next{};
    oa::test::Ref units_seat{};
    int8_t units_piece{};
    uint32_t units_flags{};
    oa::test::Ref units_carrier{};
    oa::test::Ref units_target_head{};
    oa::test::Ref units_definition{};
    uint32_t units_target_flags{};
    oa::test::Ref units_old_head{};
    uint32_t units_old_flags{};
    oa::test::Ref units_sibling_next{};
    uint16_t units_slot{};
    uint16_t units_target_slot{};
    int32_t units_position[3]{};
    int32_t units_other_position[3]{};
    uint32_t units_motion_ref{};
    uint32_t units_seat_ref{};
    uint32_t units_kind_ref{};
    oa::test::Ref game_pool{};
    uint32_t game_base{};
    oa::test::Ref game_end{};
    uint32_t game_first{};
    uint32_t game_second{};
    uint32_t motion_speed{};
    uint32_t motion_velocity[3]{};
    uint16_t motion_flags{};
    uint32_t seat_active{};
    uint8_t seat_role{};
    uint32_t kind_flags{};
    oa::test::Ref bucket_head{};
    oa::test::Ref world{};
    /// Index into send_carry_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into send_carry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SendCarryCalled : uint8_t { send_carry_calls_route, send_carry_calls_broadcast, send_carry_calls_sound, send_carry_calls_effect, send_carry_calls_orders, send_carry_calls_refresh };

inline const auto& send_carry_cases = reference_file.cases<SendCarryCase, 19>("send_carry");
inline const auto& send_carry_changes = reference_file.changes<153>("send_carry");
inline const auto& send_carry_calls = reference_file.calls<SendCarryCalled, 3, 50>("send_carry");

enum FlightCarryBuffer : int8_t { flight_carry_units, flight_carry_game, flight_carry_motion, flight_carry_seat, flight_carry_kind, flight_carry_bucket };

struct FlightCarryCase {
    oa::test::Ref child{};
    int32_t second{};
    int32_t third{};
    int32_t suppress{};
    oa::test::Ref units_motion{};
    oa::test::Ref units_bucket{};
    oa::test::Ref units_old{};
    oa::test::Ref units_head{};
    oa::test::Ref units_next{};
    oa::test::Ref units_seat{};
    int8_t units_piece{};
    uint32_t units_flags{};
    oa::test::Ref units_carrier{};
    oa::test::Ref units_target_head{};
    oa::test::Ref units_definition{};
    uint32_t units_target_flags{};
    oa::test::Ref units_old_head{};
    uint32_t units_old_flags{};
    oa::test::Ref units_sibling_next{};
    uint16_t units_slot{};
    uint16_t units_target_slot{};
    int32_t units_position[3]{};
    int32_t units_other_position[3]{};
    uint32_t units_motion_ref{};
    uint32_t units_seat_ref{};
    uint32_t units_kind_ref{};
    oa::test::Ref game_pool{};
    uint32_t game_base{};
    oa::test::Ref game_end{};
    uint32_t game_first{};
    uint32_t game_second{};
    uint32_t motion_speed{};
    uint32_t motion_velocity[3]{};
    uint16_t motion_flags{};
    uint32_t seat_active{};
    uint8_t seat_role{};
    uint32_t kind_flags{};
    oa::test::Ref bucket_head{};
    oa::test::Ref world{};
    /// Index into flight_carry_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flight_carry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlightCarryCalled : uint8_t { flight_carry_calls_route, flight_carry_calls_broadcast, flight_carry_calls_sound, flight_carry_calls_effect, flight_carry_calls_orders, flight_carry_calls_refresh, flight_carry_calls_clear_weapon_busy, flight_carry_calls_toggle_activity };

inline const auto& flight_carry_cases = reference_file.cases<FlightCarryCase, 2>("flight_carry");
inline const auto& flight_carry_changes = reference_file.changes<28>("flight_carry");
inline const auto& flight_carry_calls = reference_file.calls<FlightCarryCalled, 3, 12>("flight_carry");

// clang-format on

using Bytes = std::array<uint8_t, 7>;

// Broadcast buffers in case order. Empty rows made no broadcast.
constexpr Bytes send_bytes[] = {
    {7, 1, 0, 2, 0, 255, 254},
    {7, 1, 0, 0, 0, 255, 253},
    {7, 1, 0, 2, 0, 5, 254},
    {7, 1, 0, 2, 0, 255, 254},
    {7, 1, 0, 2, 0, 255, 254},
    {7, 1, 0, 0, 0, 255, 253},
    {7, 1, 0, 2, 0, 255, 254},
    {7, 1, 0, 2, 0, 255, 254},
    {7, 1, 0, 0, 0, 255, 253},
    {},
    {7, 65, 1, 0, 2, 19, 253},
    {},
    {},
    {},
    {7, 1, 0, 2, 0, 255, 254},
    {},
    {},
    {7, 1, 0, 2, 0, 255, 254},
    {7, 1, 0, 2, 0, 255, 254},
};
constexpr Bytes flight_bytes[] = {
    {7, 1, 0, 0, 0, 255, 2},
    {7, 1, 0, 0, 0, 255, 2},
};

enum class Event { route, broadcast, sound, effect, orders, refresh, clear, activity };

struct Call {
    Event event{};
    std::array<oa::test::Ref, 3> args{};
    std::size_t count{};
    uint32_t result{};
};

struct Records {
    std::array<KingdomsUnit, 5> units{};
    movement::Motion motion{};
    map::GridCell cell{};
    KingdomsPlayer seat{};
    KingdomsUnitDef definition{};
    KingdomsGame game{};
};

/// The grid indexes its list by slot. The carrier and its siblings hold
/// unit references. Compare both lists in the same reference space.
oa_ref32 ref(oa_ref32 base, auto value) {
    return value.buffer < 0 ? 0 : base + static_cast<uint32_t>(value.offset);
}

void populate(Records& r, const auto& c) {
    r.game.unit_array_begin = c.game_base;
    r.game.unit_array_end = ref(c.game_base, c.game_end);
    r.game.fx_mindspin = c.game_first;
    r.game.fx_transswirl = c.game_second;
    auto& child = r.units[1];
    child.motion = c.units_motion_ref;
    child.slot_index = c.units_slot;
    child.pos_x = c.units_position[0];
    child.pos_y = c.units_position[1];
    child.pos_z = c.units_position[2];
    child.carrier = ref(c.game_base, c.units_old);
    child.chain = ref(c.game_base, c.units_head);
    child.chain_next = ref(c.game_base, c.units_next);
    child.seat = c.units_seat_ref;
    child.attach_piece = c.units_piece;
    child.flags = c.units_flags;
    auto& parent = r.units[2];
    parent.slot_index = c.units_target_slot;
    parent.pos_x = c.units_other_position[0];
    parent.pos_y = c.units_other_position[1];
    parent.pos_z = c.units_other_position[2];
    parent.carrier = ref(c.game_base, c.units_carrier);
    parent.chain = ref(c.game_base, c.units_target_head);
    parent.def = c.units_kind_ref;
    parent.flags = c.units_target_flags;
    r.units[3].chain = ref(c.game_base, c.units_old_head);
    r.units[3].flags = c.units_old_flags;
    r.units[4].chain_next = ref(c.game_base, c.units_sibling_next);
    r.cell.head = ref(c.game_base, c.bucket_head);
    r.motion.speed = static_cast<int32_t>(c.motion_speed);
    r.motion.along = static_cast<int32_t>(c.motion_velocity[0]);
    r.motion.cross = static_cast<int32_t>(c.motion_velocity[1]);
    r.motion.lateral = static_cast<int32_t>(c.motion_velocity[2]);
    r.motion.flags = c.motion_flags;
    r.seat.occupied = c.seat_active;
    r.seat.status = c.seat_role;
    r.definition.trait_flags = c.kind_flags;
}

struct Run {
    std::unique_ptr<Records> data = std::make_unique<Records>();
    std::unique_ptr<Records> expected = std::make_unique<Records>();
    std::array<Call, 8> calls{};
    std::size_t count{};
    Bytes bytes{};
    bool clear_during_send{};

    explicit Run(const auto& c) {
        populate(*data, c);
        *expected = *data;
        data->cell.head = static_cast<uint32_t>(c.bucket_head.offset / 312);
    }

    static Run& get(void* context) { return *static_cast<Run*>(context); }

    void note(Event event, std::initializer_list<oa::test::Ref> args, uint32_t result = 0) {
        OA_CHECK(count < calls.size());
        if (count >= calls.size())
            return;
        auto& call = calls[count++];
        call.event = event;
        call.result = result;
        for (auto arg : args)
            call.args[call.count++] = arg;
    }

    oa::test::Ref child(const KingdomsUnit& u) {
        OA_CHECK(&u == &data->units[1]);
        return {receive_carry_units, 312};
    }

    oa::test::Ref point(const map::CellPoint& p) {
        if (p.x == 11 && p.y == -33 && p.z == 99)
            return {receive_carry_units, 416};
        OA_CHECK(p.x == 55 && p.y == -88 && p.z == 777);
        return {receive_carry_units, 728};
    }

    movement::CarryLinks owners() {
        movement::CarryLinks hooks{};
        hooks.context = this;
        hooks.game = &data->game;
        hooks.units = data->units;
        hooks.motion = [](void* ctx, oa_ref32 id) {
            auto& run = get(ctx);
            OA_CHECK(id == run.expected->units[1].motion);
            return &run.data->motion;
        };
        hooks.seat = [](void* ctx, oa_ref32 id) -> const KingdomsPlayer* {
            auto& run = get(ctx);
            OA_CHECK(id == run.expected->units[1].seat);
            return &run.data->seat;
        };
        hooks.definition = [](void* ctx, oa_ref32 id) -> const KingdomsUnitDef* {
            auto& run = get(ctx);
            OA_CHECK(id == run.expected->units[2].def);
            return &run.data->definition;
        };
        hooks.grid_cell = [](void* ctx, const KingdomsUnit& u) {
            auto& run = get(ctx);
            OA_CHECK(&u == &run.data->units[1]);
            return &run.data->cell;
        };
        hooks.local_route = [](void* ctx) {
            get(ctx).note(Event::route, {}, 33);
            return 33u;
        };
        hooks.broadcast_record = [](void* ctx, uint32_t from, const KingdomsCarryRecord& record) {
            auto& run = get(ctx);
            run.note(Event::broadcast, {{-1, from}, {-2, 0}, {-1, sizeof record}});
            std::memcpy(run.bytes.data(), &record, sizeof record);
            OA_CHECK(
                std::memcmp(&run.data->units, &run.expected->units, sizeof run.data->units) == 0
            );
            if (run.clear_during_send)
                run.data->units[1].flags = 0;
            return 0u;
        };
        hooks.play_sound =
            [](void* ctx, const char* name, int32_t priority, const map::CellPoint& p) {
                auto& run = get(ctx);
                const auto& u = run.data->units[1];
                OA_CHECK(std::strcmp(name, u.carrier ? "load" : "unload") == 0);
                run.note(Event::sound, {{-3, 0}, {-1, priority}, run.point(p)});
            };
        hooks.spawn_effect = [](void* ctx, const map::CellPoint& p, oa_ref32 id) {
            auto& run = get(ctx);
            run.note(Event::effect, {run.point(p), {-1, id}});
        };
        hooks.queue_becarried = [](void* ctx, KingdomsUnit& u) {
            auto& run = get(ctx);
            OA_CHECK(u.carrier == run.data->game.unit_array_begin + 624);
            run.note(Event::orders, {run.child(u)});
        };
        hooks.refresh = [](void* ctx, KingdomsUnit& u) {
            auto& run = get(ctx);
            run.note(Event::refresh, {run.child(u)});
        };
        return hooks;
    }

    void check_calls(const auto& c, const auto& rows, const auto& events) const {
        OA_CHECK(count == c.call_count);
        for (std::size_t i = 0; i < count && i < c.call_count; ++i) {
            const auto& actual = calls[i];
            const auto& want = rows[c.first_call + i];
            OA_CHECK(actual.event == events[want.called]);
            OA_CHECK(actual.count == want.argument_count);
            OA_CHECK(want.result.buffer == -1 && actual.result == want.result.offset);
            for (std::size_t j = 0; j < actual.count; ++j) {
                OA_CHECK(actual.args[j].buffer == want.arguments[j].buffer);
                OA_CHECK(actual.args[j].offset == want.arguments[j].offset);
            }
        }
    }

    void check_records(const auto& c, const auto& changes) {
        const auto expand = [&](uint32_t index) { return index ? c.game_base + 312 * index : 0u; };
        data->cell.head = expand(data->cell.head);
        auto& u = data->units[1];
        if (!u.carrier)
            u.chain_next = expand(u.chain_next);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& row = changes[c.first_change + i];
            const auto update = [&](auto& record) {
                OA_CHECK(row.offset < sizeof record);
                if (row.offset < sizeof record)
                    reinterpret_cast<unsigned char*>(&record)[row.offset] = row.value;
            };
            if (row.buffer == c.game_pool.buffer)
                update(expected->units);
            else if (row.buffer == c.units_motion.buffer)
                update(expected->motion);
            else if (row.buffer == c.units_bucket.buffer)
                update(expected->cell);
            else
                OA_CHECK(false);
        }
        OA_CHECK(std::memcmp(&data->units, &expected->units, sizeof data->units) == 0);
        OA_CHECK(std::memcmp(&data->motion, &expected->motion, sizeof data->motion) == 0);
        OA_CHECK(std::memcmp(&data->cell, &expected->cell, sizeof data->cell) == 0);
        OA_CHECK(std::memcmp(&data->game, &expected->game, sizeof data->game) == 0);
        OA_CHECK(std::memcmp(&data->seat, &expected->seat, sizeof data->seat) == 0);
        OA_CHECK(
            std::memcmp(&data->definition, &expected->definition, sizeof data->definition) == 0
        );
    }
};

void receive_links() {
    constexpr Event events[]{Event::sound, Event::effect, Event::orders, Event::refresh};
    for (const auto& c : receive_carry_cases) {
        Run run(c);
        const KingdomsCarryRecord record{
            c.link_type,
            {static_cast<uint8_t>(c.link_child), static_cast<uint8_t>(c.link_child >> 8)},
            {static_cast<uint8_t>(c.link_parent), static_cast<uint8_t>(c.link_parent >> 8)},
            c.link_piece,
            c.link_mode
        };
        movement::net_handle_carry_link(run.owners(), record, c.play);
        run.check_calls(c, receive_carry_calls, events);
        run.check_records(c, receive_carry_changes);
    }
}

void send_links() {
    constexpr Event events[]{
        Event::route, Event::broadcast, Event::sound, Event::effect, Event::orders, Event::refresh
    };
    static_assert(std::size(send_bytes) == oa::test::row_count<decltype(send_carry_cases)>);
    std::size_t index = 0;
    for (const auto& c : send_carry_cases) {
        Run run(c);
        // This broadcast takes the child out of play before local handling.
        run.clear_during_send = index == 18;
        auto& pool = run.data->units;
        movement::net_send_carry_link(
            run.owners(),
            pool[static_cast<std::size_t>(c.child.offset / 312)],
            c.parent.buffer < 0 ? nullptr : &pool[static_cast<std::size_t>(c.parent.offset / 312)],
            c.piece,
            c.mode,
            static_cast<int32_t>(c.play)
        );
        OA_CHECK(run.bytes == send_bytes[index]);
        run.check_calls(c, send_carry_calls, events);
        run.check_records(c, send_carry_changes);
        ++index;
    }
}

void begin_flights() {
    constexpr Event events[]{
        Event::route,
        Event::broadcast,
        Event::sound,
        Event::effect,
        Event::orders,
        Event::refresh,
        Event::clear,
        Event::activity
    };
    static_assert(std::size(flight_bytes) == oa::test::row_count<decltype(flight_carry_cases)>);
    std::size_t index = 0;
    for (const auto& c : flight_carry_cases) {
        Run run(c);
        movement::GroundHooks ground{};
        ground.context = &run;
        ground.carry = run.owners();
        ground.clear_weapon_busy = [](void* ctx, KingdomsUnit* u, int32_t slots) {
            auto& log = Run::get(ctx);
            log.note(Event::clear, {log.child(*u), {-1, slots}});
        };
        ground.toggle_activity = [](void* ctx, KingdomsUnit* u, int32_t kind, int32_t value) {
            auto& log = Run::get(ctx);
            OA_CHECK(!u->carrier && log.data->motion.flags == 134);
            log.note(Event::activity, {log.child(*u), {-1, kind}, {-1, value}});
        };
        auto& r = *run.data;
        movement::sim_begin_flight(
            r.units[1], c.second, c.third, c.suppress, &r.motion, r.game, {}, {}, ground
        );
        OA_CHECK(run.bytes == flight_bytes[index]);
        run.check_calls(c, flight_carry_calls, events);
        run.check_records(c, flight_carry_changes);
        ++index;
    }
}

} // namespace

int main() {
    receive_links();
    send_links();
    begin_flights();
    return oa::test::check_exit_status();
}
