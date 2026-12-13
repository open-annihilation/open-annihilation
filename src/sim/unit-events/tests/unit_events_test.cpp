// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The hit, the killed percentage and the target loss, on two record shapes
// whose strides and field offsets differ. The numbers are the caller's.

#include "oa/sim/unit_events.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace {

using oa::sim::unit_events::HitPolicy;
using oa::sim::unit_events::healed_health;
using oa::sim::unit_events::killed_percent;
using oa::sim::unit_events::make_hit;
using oa::sim::unit_events::notify_and_unlink;
using oa::sim::unit_events::run_killed;
using oa::sim::unit_events::submit_hit;
using oa::sim::unit_events::whole_percent;
using oa::sim::unit_events::wreck_left;

struct NarrowType {
    int32_t damage_scale_16_16{};
    uint32_t maximum_health{};
};

struct NarrowUnit {
    uint16_t identity{};
    uint8_t state_flags{};
    int16_t health{};
    NarrowType* type{};
};

struct NarrowEvent {
    uint8_t record_type{};
    uint16_t target{};
    uint16_t source{};
    int16_t amount{};
    uint8_t direction{};
    uint8_t kind{};
};

struct WideType {
    uint8_t before[8]{};
    int32_t damage_scale_16_16{};
    uint8_t between[4]{};
    uint32_t maximum_health{};
    uint8_t after[8]{};
};

struct WideUnit {
    uint8_t before_flags[12]{};
    uint32_t state_flags{};
    uint8_t before_identity[4]{};
    uint16_t identity{};
    int16_t health{};
    uint8_t before_type[4]{};
    WideType* type{};
    uint8_t tail[8]{};
};

struct WideEvent {
    uint8_t before[8]{};
    uint16_t source{};
    uint8_t between[6]{};
    uint8_t record_type{};
    uint16_t target{};
    int16_t amount{};
    uint8_t kind{};
    uint8_t direction{};
    uint8_t tail[4]{};
};

struct NarrowReading {
    int32_t health{};
    uint32_t maximum_health{};
    int32_t previous_percent{};
};

struct WideReading {
    uint8_t before[16]{};
    int32_t previous_percent{};
    uint8_t between[4]{};
    uint32_t maximum_health{};
    int16_t health{};
    uint8_t tail[8]{};
};

struct NarrowOrder {
    int* watched{};
    int dropped{};
};

struct WideOrder {
    uint8_t before[24]{};
    int dropped{};
    uint8_t between[4]{};
    int* watched{};
    uint8_t tail[8]{};
};

constexpr HitPolicy made_up{40, 21, 22, 0x02u, 30000, 3, 0, 0};

struct Host {
    bool live{true};
    bool present{false};
    uint8_t status{};
    int applies{};
    int shares{};
    uint8_t shared_type{};
    uint8_t shared_kind{};
    uintptr_t shared_route{};

    bool target_is_live(const WideUnit&) const { return live; }

    void apply_health_event(WideUnit&, const WideUnit*, const WideEvent& event) {
        ++applies;
        shared_kind = event.kind;
    }

    bool target_owner_present(const WideUnit&) const { return present; }

    uint8_t target_owner_status(const WideUnit&) const { return status; }

    uintptr_t source_owner_route(const WideUnit&) const { return 71; }

    uintptr_t fallback_route() const { return 99; }

    void share_health_event(uintptr_t route, const WideEvent& event) {
        ++shares;
        shared_type = event.record_type;
        shared_kind = event.kind;
        shared_route = route;
    }
};

void shapes_differ() {
    static_assert(sizeof(NarrowUnit) != sizeof(WideUnit));
    static_assert(sizeof(NarrowEvent) != sizeof(WideEvent));
    static_assert(sizeof(NarrowReading) != sizeof(WideReading));
    static_assert(sizeof(NarrowOrder) != sizeof(WideOrder));
    static_assert(offsetof(NarrowUnit, identity) != offsetof(WideUnit, identity));
    static_assert(offsetof(NarrowUnit, state_flags) != offsetof(WideUnit, state_flags));
    static_assert(offsetof(NarrowUnit, health) != offsetof(WideUnit, health));
    static_assert(offsetof(NarrowUnit, type) != offsetof(WideUnit, type));
    static_assert(
        offsetof(NarrowType, damage_scale_16_16) != offsetof(WideType, damage_scale_16_16)
    );
    static_assert(offsetof(NarrowType, maximum_health) != offsetof(WideType, maximum_health));
    static_assert(offsetof(NarrowEvent, record_type) != offsetof(WideEvent, record_type));
    static_assert(offsetof(NarrowEvent, source) != offsetof(WideEvent, source));
    static_assert(offsetof(NarrowEvent, amount) != offsetof(WideEvent, amount));
    static_assert(offsetof(NarrowEvent, kind) != offsetof(WideEvent, kind));
    static_assert(offsetof(NarrowReading, health) != offsetof(WideReading, health));
    static_assert(offsetof(NarrowReading, maximum_health) != offsetof(WideReading, maximum_health));
    static_assert(
        offsetof(NarrowReading, previous_percent) != offsetof(WideReading, previous_percent)
    );
    static_assert(offsetof(NarrowOrder, watched) != offsetof(WideOrder, watched));
    static_assert(offsetof(NarrowOrder, dropped) != offsetof(WideOrder, dropped));
}

void same_hit_on_both_shapes() {
    constexpr int32_t percent = 80;
    NarrowType narrow_type{0x8000, 1000};
    NarrowUnit narrow_source{7, 0, 100, &narrow_type};
    NarrowUnit narrow_target{9, 0x02, 500, &narrow_type};
    WideType wide_type{};
    wide_type.damage_scale_16_16 = 0x8000;
    wide_type.maximum_health = 1000;
    WideUnit wide_source{};
    wide_source.identity = 7;
    wide_source.health = 100;
    wide_source.type = &wide_type;
    WideUnit wide_target{};
    wide_target.identity = 9;
    wide_target.state_flags = 0x02;
    wide_target.health = 500;
    wide_target.type = &wide_type;

    const auto narrow = make_hit<NarrowUnit, NarrowEvent>(
        &narrow_source, narrow_target, 100, 1, 0x123, made_up, &percent, true
    );
    const auto wide = make_hit<WideUnit, WideEvent>(
        &wide_source, wide_target, 100, 1, 0x123, made_up, &percent, true
    );
    // 100 scaled by 0.5 is 50, then 80 percent is 40. The record type and the
    // direction's high byte come from the caller.
    OA_CHECK(narrow.record_type == 40 && wide.record_type == 40);
    OA_CHECK(narrow.target == 9 && wide.target == 9);
    OA_CHECK(narrow.source == 7 && wide.source == 7);
    OA_CHECK(narrow.amount == 40 && wide.amount == 40);
    OA_CHECK(narrow.direction == 1 && wide.direction == 1);
    OA_CHECK(narrow.kind == 1 && wide.kind == 1);

    const auto uncounted = make_hit<WideUnit, WideEvent>(
        &wide_source, wide_target, 100, 1, 0, made_up, nullptr, false
    );
    OA_CHECK(uncounted.source == 0 && uncounted.amount == 50);

    const auto healed = make_hit<NarrowUnit, NarrowEvent>(
        &narrow_source, narrow_target, 70000, made_up.healing_kind, 0, made_up, &percent, true
    );
    OA_CHECK(healed.amount == static_cast<int16_t>(70000U) && healed.kind == 21);
}

void submit_uses_the_callers_kinds() {
    WideType type{};
    type.damage_scale_16_16 = 0x10000;
    type.maximum_health = 1000;
    WideUnit source{};
    source.identity = 4;
    source.type = &type;
    WideUnit target{};
    target.identity = 8;
    target.state_flags = 0x02;
    target.health = 100;
    target.type = &type;
    Host host;
    host.present = true;
    host.status = made_up.mirrored_status;
    const bool shared = submit_hit<WideUnit, WideEvent>(
        &source, target, 25, 1, host, 0x200, made_up, nullptr, 0, true
    );
    OA_CHECK(shared);
    OA_CHECK(host.applies == 1 && host.shares == 1 && host.shared_type == 40);
    OA_CHECK(host.shared_route == 71 && host.shared_kind == 1 && target.health == 100);

    host = {};
    host.present = true;
    host.status = made_up.mirrored_status;
    target.health = 100;
    const bool healed = submit_hit<WideUnit, WideEvent>(
        nullptr, target, 30, made_up.healing_kind, host, 0, made_up, nullptr, 0, true
    );
    OA_CHECK(healed);
    OA_CHECK(host.applies == 0 && host.shares == 1 && host.shared_route == 99);
    OA_CHECK(target.health == healed_health(100, 30, 1000));

    host = {};
    host.present = true;
    host.status = made_up.mirrored_status;
    const bool kept = submit_hit<WideUnit, WideEvent>(
        &source, target, 10, made_up.kept_kind, host, 0, made_up, nullptr, 0, true
    );
    OA_CHECK(kept);
    OA_CHECK(host.applies == 1 && host.shares == 0);

    // The whole kind selects scaling and sharing. The stored low byte selects
    // the local heal, so a healing kind with high bits set still heals.
    host = {};
    host.present = true;
    host.status = made_up.mirrored_status;
    const int32_t before = target.health;
    const uint32_t wide_heal = made_up.healing_kind + 0x100u;
    const bool wide_kind = submit_hit<WideUnit, WideEvent>(
        &source, target, 5, wide_heal, host, 0, made_up, nullptr, 0, true
    );
    OA_CHECK(wide_kind);
    OA_CHECK(host.applies == 0 && target.health == before + 5);
    OA_CHECK(host.shares == 1 && host.shared_kind == static_cast<uint8_t>(made_up.healing_kind));

    HitPolicy gated = made_up;
    gated.required_flags = 0x4u;
    host = {};
    const bool missing =
        submit_hit<WideUnit, WideEvent>(&source, target, 5, 1, host, 0, gated, nullptr, 0, true);
    OA_CHECK(!missing);
    OA_CHECK(host.applies == 0 && host.shares == 0);
    const bool allowed =
        submit_hit<WideUnit, WideEvent>(&source, target, 5, 1, host, 0, gated, nullptr, 0x4u, true);
    OA_CHECK(allowed);
    gated.required_flags = 0;
    gated.refused_flags = 0x10u;
    host = {};
    const bool refused = submit_hit<WideUnit, WideEvent>(
        &source, target, 5, 1, host, 0, gated, nullptr, 0x10u, true
    );
    OA_CHECK(!refused);
    OA_CHECK(host.applies == 0);

    target.type = nullptr;
    const bool untyped =
        submit_hit<WideUnit, WideEvent>(&source, target, 5, 1, host, 0, made_up, nullptr, 0, true);
    OA_CHECK(!untyped);
}

void killed_on_both_shapes() {
    const NarrowReading narrow{-40, 100, 10};
    WideReading wide{};
    wide.health = -40;
    wide.maximum_health = 100;
    wide.previous_percent = 10;
    OA_CHECK(killed_percent(narrow, true) == killed_percent(wide, true));
    // (-40 * -100) / 100 is 40, plus 10, halved, is 25.
    OA_CHECK(killed_percent(wide, true) == 25);
    WideReading zero{};
    zero.health = -40;
    zero.maximum_health = 0;
    zero.previous_percent = 0;
    OA_CHECK(killed_percent(zero, true) == 1);
    OA_CHECK(wreck_left(6, 0) == 6);
    OA_CHECK(wreck_left(6, 0x80000000u) == 0);

    std::array<int32_t, 4> args{killed_percent(narrow, true), 0, 9, 0};
    run_killed(args.data(), args.size(), [](int32_t* values, std::size_t count) {
        OA_CHECK(count == 4);
        values[0] = 17;
        values[1] = 3;
        values[2] = values[2] + 1;
    });
    OA_CHECK(args[0] == 17 && args[1] == 3 && args[2] == 10 && args[3] == 0);
    OA_CHECK(wreck_left(args[1], 1u) == 0);
}

void unlink_follows_the_watched_member() {
    int first = 1;
    int second = 2;
    NarrowOrder narrow{&first, 0};
    notify_and_unlink(
        narrow,
        &NarrowOrder::watched,
        [](NarrowOrder&) {},
        [](NarrowOrder& order) { order.dropped = 1; }
    );
    OA_CHECK(narrow.dropped == 1 && narrow.watched == &first);

    WideOrder wide{};
    wide.watched = &first;
    notify_and_unlink(
        wide,
        &WideOrder::watched,
        [&](WideOrder& order) { order.watched = &second; },
        [](WideOrder& order) { order.dropped = 1; }
    );
    OA_CHECK(wide.dropped == 0 && wide.watched == &second);

    wide.dropped = 0;
    notify_and_unlink(
        wide, &WideOrder::watched, [](WideOrder&) {}, [](WideOrder& order) { order.dropped = 1; }
    );
    OA_CHECK(wide.dropped == 1);
    OA_CHECK(whole_percent == 100);
}

} // namespace

int main() {
    shapes_differ();
    same_hit_on_both_shapes();
    submit_uses_the_callers_kinds();
    killed_on_both_shapes();
    unlink_follows_the_watched_member();
    return oa::test::check_exit_status();
}
