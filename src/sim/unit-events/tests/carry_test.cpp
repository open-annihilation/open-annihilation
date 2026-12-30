// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Child counts, sent records, list edits and effects on a compact unit pool.
#include "oa/sim/unit_events/carry.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstdint>
#include <initializer_list>
#include <span>

namespace {
using namespace oa::sim::unit_events;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/sim/unit-events/tests/cases/carry_test.txt"
};

enum ChildrenBuffer : int8_t { children_units };

struct ChildrenCase {
    oa::test::Ref object{};
    oa::test::Ref units_head{};
    oa::test::Ref units_owner{};
    oa::test::Ref units_next{};
    oa::test::Ref units_last_owner{};
    int32_t result{};
};

inline const auto& children_cases = reference_file.cases<ChildrenCase, 5>("children");

enum SendLinkBuffer : int8_t { send_link_units };

struct SendLinkCase {
    oa::test::Ref child{};
    oa::test::Ref parent{};
    int8_t piece{};
    uint8_t mode{};
    uint32_t play{};
    uint16_t units_slot{};
    oa::test::Ref units_head{};
    uint32_t units_flags{};
    uint16_t units_other{};
    oa::test::Ref units_carrier{};
    uint32_t units_other_flags{};
    /// Index into send_link_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SendLinkCalled : uint8_t {
    send_link_calls_route,
    send_link_calls_broadcast,
    send_link_calls_apply
};

inline const auto& send_link_cases = reference_file.cases<SendLinkCase, 8>("send_link");
inline const auto& send_link_calls = reference_file.calls<SendLinkCalled, 3, 6>("send_link");

enum HandleLinkBuffer : int8_t {
    handle_link_units,
    handle_link_game,
    handle_link_link,
    handle_link_motion,
    handle_link_seat,
    handle_link_kind,
    handle_link_bucket
};

struct HandleLinkCase {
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
    oa::test::Ref game_pool{};
    uint32_t game_base{};
    oa::test::Ref game_end{};
    uint32_t game_first{};
    uint32_t game_second{};
    uint16_t link_child{};
    uint16_t link_parent{};
    int8_t link_piece{};
    uint8_t link_mode{};
    uint32_t motion_speed{};
    uint32_t motion_velocity[3]{};
    uint16_t motion_flags{};
    uint32_t seat_active{};
    uint8_t seat_role{};
    uint32_t kind_flags{};
    oa::test::Ref world{};
    /// Index into handle_link_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into handle_link_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HandleLinkCalled : uint8_t {
    handle_link_calls_remove,
    handle_link_calls_insert,
    handle_link_calls_sound,
    handle_link_calls_effect,
    handle_link_calls_orders,
    handle_link_calls_refresh
};

inline const auto& handle_link_cases = reference_file.cases<HandleLinkCase, 16>("handle_link");
inline const auto& handle_link_changes = reference_file.changes<147>("handle_link");
inline const auto& handle_link_calls = reference_file.calls<HandleLinkCalled, 3, 35>("handle_link");

constexpr CarryRules rules{7, 0x01000000, 0x02000000, 0x8000, true};
constexpr uint32_t stride = 312;

struct Unit {
    uint32_t flags{};
    int8_t attach_piece{};
    uint16_t sibling{};
    uint16_t owner{};
    uint16_t head{};
};

struct Motion {
    uint16_t flags{};
    uint32_t along{}, cross{}, lateral{}, speed{};
};

/// Uses one-based references so the first record can be a carrier.
uint16_t reference_of(oa::test::Ref ref) {
    return ref.buffer == children_units ? static_cast<uint16_t>(ref.offset / stride + 1) : 0;
}

void check_counts() {
    for (const auto& c : children_cases) {
        Unit units[3]{};
        units[0].head = reference_of(c.units_head);
        units[1].owner = reference_of(c.units_owner);
        units[1].sibling = reference_of(c.units_next);
        units[2].owner = reference_of(c.units_last_owner);
        auto count = [&](std::optional<uint32_t> limit) {
            return attached_child_count(
                reference_of(c.object),
                units[0].head,
                [&](uint16_t ref) { return ref ? &units[ref - 1] : nullptr; },
                [](const Unit& u) { return u.owner; },
                [](const Unit& u) { return u.sibling; },
                limit
            );
        };
        OA_CHECK(count(std::nullopt) == c.result);
        OA_CHECK(count(3) == c.result);
        OA_CHECK(count(0) == 0);
        if (c.result == 2) {
            units[2].sibling = 2;
            OA_CHECK(count(5) == 5);
        }
    }
}

uint16_t slot_of(auto ref) {
    return static_cast<uint16_t>(ref.offset / stride);
}

struct Links {
    static uint16_t first(const Unit& u) { return u.head; }

    static uint16_t parent(const Unit& u) { return u.owner; }

    static uint16_t next(const Unit& u) { return u.sibling; }
};

struct Sender : Links {
    const SendLinkCase& c;
    Unit child{}, parent_unit{};
    unsigned calls{};

    Unit* find(uint16_t slot) {
        if (slot == c.units_slot)
            return &child;
        return slot == c.units_other ? &parent_unit : nullptr;
    }

    void check_record(CarryLink link) const {
        const std::array<uint8_t, 7> bytes{
            link.record_type,
            uint8_t(link.child),
            uint8_t(link.child >> 8),
            uint8_t(link.parent),
            uint8_t(link.parent >> 8),
            uint8_t(link.piece),
            link.mode
        };
        constexpr std::array<uint8_t, 7> attach{7, 65, 1, 0, 2, 19, 253};
        constexpr std::array<uint8_t, 7> drop{7, 65, 1, 0, 0, 255, 253};
        OA_CHECK(bytes == (c.parent.buffer < 0 ? drop : attach));
    }

    void share(CarryLink link) {
        check_record(link);
        OA_CHECK(calls == 0 && c.call_count == 3);
        if (c.call_count != 3)
            return;
        const auto& route = send_link_calls[c.first_call];
        const auto& broadcast = send_link_calls[c.first_call + 1];
        OA_CHECK(route.called == send_link_calls_route && route.argument_count == 0);
        OA_CHECK(broadcast.called == send_link_calls_broadcast && broadcast.argument_count == 3);
        OA_CHECK(broadcast.arguments[0].offset == route.result.offset);
        OA_CHECK(broadcast.arguments[1].buffer == -2 && broadcast.arguments[2].offset == 7);
        calls += 2;
    }

    void apply(CarryLink link, uint32_t play) {
        check_record(link);
        OA_CHECK(calls == 2 && c.call_count == 3);
        if (c.call_count != 3)
            return;
        const auto& call = send_link_calls[c.first_call + 2];
        OA_CHECK(call.called == send_link_calls_apply && call.argument_count == 2);
        OA_CHECK(call.arguments[0].buffer == -2 && call.arguments[1].offset == play);
        ++calls;
    }
};

void check_send() {
    for (const auto& c : send_link_cases) {
        Sender sender{{}, c};
        sender.child.flags = c.units_flags;
        sender.child.head = slot_of(c.units_head);
        sender.parent_unit.flags = c.units_other_flags;
        sender.parent_unit.owner = slot_of(c.units_carrier);
        const uint16_t parent =
            c.parent.buffer < 0
                ? 0
                : (c.parent.offset == c.child.offset ? c.units_slot : c.units_other);
        set_carry_link(sender, rules, c.units_slot, parent, c.piece, c.mode, c.play);
        OA_CHECK(sender.calls == c.call_count);
    }
}

/// Converts the compact pool's slots to the identities in a recorded call.
oa::test::Ref identity(uint16_t slot) {
    return {handle_link_units, slot * stride};
}

oa::test::Ref position(uint16_t slot) {
    return {handle_link_units, slot * stride + 104};
}

struct Receiver : Links {
    static constexpr bool stop_on_detach = true;
    static constexpr bool link_sounds = true;
    const HandleLinkCase& c;
    Unit units[5]{};
    Motion movement{};
    unsigned calls{};
    bool started{};

    void call(HandleLinkCalled name, std::initializer_list<oa::test::Ref> args) {
        OA_CHECK(calls < c.call_count);
        if (calls >= c.call_count)
            return;
        const auto& expected = handle_link_calls[c.first_call + calls++];
        OA_CHECK(expected.called == name && expected.argument_count == args.size());
        unsigned i = 0;
        for (auto arg : args) {
            OA_CHECK(expected.arguments[i].buffer == arg.buffer);
            OA_CHECK(expected.arguments[i].offset == arg.offset);
            ++i;
        }
    }

    unsigned size() const { return slot_of(c.game_end) + 1; }

    Unit* find(uint16_t slot) { return slot && slot < size() ? &units[slot] : nullptr; }

    Unit& unit(uint16_t slot) { return units[slot]; }

    static uint16_t first_ref(const Unit& u) { return u.head; }

    static uint16_t next_ref(const Unit& u) { return u.sibling; }

    static uint16_t reference(uint16_t slot) { return slot; }

    static void set_first(Unit& u, uint16_t slot) { u.head = slot; }

    static void set_next(Unit& u, uint16_t slot) { u.sibling = slot; }

    static void set_parent(Unit& u, uint16_t slot) { u.owner = slot; }

    void begin() { started = true; }

    void fault(const char*) { OA_CHECK(false); }

    void remove(uint16_t slot) { call(handle_link_calls_remove, {c.units_bucket, identity(slot)}); }

    void insert(uint16_t slot) {
        OA_CHECK(!unit(slot).owner && !unit(slot).sibling);
        call(handle_link_calls_insert, {c.units_bucket, identity(slot)});
    }

    Motion* motion(uint16_t slot) {
        OA_CHECK(slot == c.link_child);
        return &movement;
    }

    bool local(uint16_t slot) {
        OA_CHECK(slot == c.link_child);
        return c.seat_active && (c.seat_role == 1 || c.seat_role == 2);
    }

    bool air_base(uint16_t slot) {
        OA_CHECK(slot == c.link_parent);
        return (c.kind_flags & 512) != 0;
    }

    void carried(uint16_t slot) { call(handle_link_calls_orders, {identity(slot)}); }

    void child_effects(uint16_t slot) {
        call(handle_link_calls_sound, {{-3, 0}, {-1, 4}, position(slot)});
        call(handle_link_calls_effect, {position(slot), {-1, c.game_first}});
    }

    void load(uint16_t slot, uint16_t carrier) {
        child_effects(slot);
        call(handle_link_calls_effect, {position(carrier), {-1, c.game_second}});
    }

    void unload(uint16_t slot) { child_effects(slot); }

    void finish(uint16_t slot, uint16_t old, uint16_t carrier) {
        OA_CHECK(old == slot_of(c.units_old));
        OA_CHECK(unit(slot).owner == carrier);
        call(handle_link_calls_refresh, {identity(slot)});
    }
};

/// Checks named fields against all of their recorded byte changes, including
/// untouched bytes. Only the test data uses the recorded positions.
void check_changes(const Receiver& r) {
    const auto& c = r.c;
    const auto changes = std::span(handle_link_changes).subspan(c.first_change, c.change_count);
    unsigned matched = 0;
    auto field = [&](int buffer, uint32_t start, auto before, auto after) {
        uint32_t expected = static_cast<uint32_t>(before);
        for (const auto& change : changes) {
            if (change.buffer != buffer || change.offset < start ||
                change.offset >= start + sizeof(after))
                continue;
            const auto shift = 8 * (change.offset - start);
            expected = (expected & ~(255u << shift)) | (uint32_t(change.value) << shift);
            ++matched;
        }
        OA_CHECK(static_cast<decltype(after)>(expected) == after);
    };
    auto link = [&](unsigned start, oa::test::Ref before, uint16_t after) {
        const auto value = [&](uint16_t slot) { return slot ? c.game_base + slot * stride : 0u; };
        field(handle_link_units, start, value(slot_of(before)), value(after));
    };
    const auto& child = r.units[1];
    link(480, c.units_old, child.owner);
    link(484, c.units_head, child.head);
    link(488, c.units_next, child.sibling);
    field(handle_link_units, 586, c.units_piece, child.attach_piece);
    field(handle_link_units, 616, c.units_flags, child.flags);
    link(792, c.units_carrier, r.units[2].owner);
    link(796, c.units_target_head, r.units[2].head);
    link(1108, c.units_old_head, r.units[3].head);
    link(1424, c.units_sibling_next, r.units[4].sibling);
    field(handle_link_motion, 8, c.motion_velocity[0], r.movement.along);
    field(handle_link_motion, 12, c.motion_velocity[1], r.movement.cross);
    field(handle_link_motion, 16, c.motion_velocity[2], r.movement.lateral);
    field(handle_link_motion, 32, c.motion_speed, r.movement.speed);
    field(handle_link_motion, 54, c.motion_flags, r.movement.flags);
    OA_CHECK(matched == changes.size());
    OA_CHECK(r.units[2].flags == c.units_target_flags && r.units[3].flags == c.units_old_flags);
}

// A bounded store can lose the old carrier or hold a cycle instead of the child.
// Count reads separately from the link result to check the walk stops in time.
struct BoundedReceiver : Receiver {
    unsigned extent{};
    unsigned reads{};
    bool failed{};

    unsigned size() const { return extent; }

    Unit& unit(uint16_t slot) {
        OA_CHECK(slot < extent);
        return Receiver::unit(slot);
    }

    uint16_t next(const Unit& u) {
        if (++reads > extent)
            return 0;
        return u.sibling;
    }

    void fault(const char*) { failed = true; }
};

void check_limits(const Receiver& initial, CarryLink link) {
    const auto old = initial.units[link.child].owner;
    BoundedReceiver truncated{initial, old};
    apply_carry_link(truncated, link, rules, initial.c.play);
    OA_CHECK(!truncated.failed && !truncated.reads);
    OA_CHECK(truncated.units[link.child].owner == link.parent);
    OA_CHECK(truncated.calls == initial.c.call_count);

    BoundedReceiver cycle{initial, initial.size()};
    const auto head = cycle.units[old].head;
    cycle.units[head].sibling = head;
    apply_carry_link(cycle, link, rules, initial.c.play);
    OA_CHECK(cycle.failed && cycle.reads == initial.size());
    OA_CHECK(cycle.units[link.child].owner == old && cycle.calls == 0);
}

void check_receive() {
    for (const auto& c : handle_link_cases) {
        Receiver r{{}, c};
        r.units[1] = {
            c.units_flags,
            c.units_piece,
            slot_of(c.units_next),
            slot_of(c.units_old),
            slot_of(c.units_head)
        };
        r.units[2] = {
            c.units_target_flags, 0, 0, slot_of(c.units_carrier), slot_of(c.units_target_head)
        };
        r.units[3].flags = c.units_old_flags;
        r.units[3].head = slot_of(c.units_old_head);
        r.units[4].sibling = slot_of(c.units_sibling_next);
        r.movement = {
            c.motion_flags,
            c.motion_velocity[0],
            c.motion_velocity[1],
            c.motion_velocity[2],
            c.motion_speed
        };
        const CarryLink link{7, c.link_child, c.link_parent, c.link_piece, c.link_mode};
        if (r.units[3].head == 4 && r.units[4].sibling == link.child)
            check_limits(r, link);
        apply_carry_link(r, link, rules, c.play);
        OA_CHECK(r.calls == c.call_count);
        OA_CHECK(r.started == (c.call_count != 0));
        check_changes(r);
    }
}
} // namespace

int main() {
    check_counts();
    check_send();
    check_receive();
    return oa::test::check_exit_status();
}
