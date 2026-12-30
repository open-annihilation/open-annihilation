// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Orders and flying goals sharing a watched unit's callback list.
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::orders;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/orders/tests/cases/unit_callback_test.txt"
};

enum MixedUnlinkBuffer : int8_t {
    mixed_unlink_actor,
    mixed_unlink_other,
    mixed_unlink_a,
    mixed_unlink_b,
    mixed_unlink_c,
    mixed_unlink_d,
    mixed_unlink_watcha,
    mixed_unlink_watchc,
    mixed_unlink_table
};

struct MixedUnlinkCase {
    const char* name{};
    oa::test::Ref link{};
    oa::test::Ref actor_head{};
    oa::test::Ref other_head{};
    uint32_t other_flags{};
    oa::test::Ref a_unit{};
    oa::test::Ref a_next{};
    oa::test::Ref a_object{};
    oa::test::Ref b_unit{};
    oa::test::Ref b_next{};
    oa::test::Ref b_object{};
    oa::test::Ref c_unit{};
    oa::test::Ref c_next{};
    oa::test::Ref c_object{};
    oa::test::Ref d_unit{};
    oa::test::Ref d_next{};
    oa::test::Ref d_object{};
    oa::test::Ref watcha_table{};
    oa::test::Ref watchc_table{};
    /// Index into mixed_unlink_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& mixed_unlink_cases = reference_file.cases<MixedUnlinkCase, 11>("mixed_unlink");
inline const auto& mixed_unlink_changes = reference_file.changes<41>("mixed_unlink");

enum MixedRebindBuffer : int8_t {
    mixed_rebind_actor,
    mixed_rebind_other,
    mixed_rebind_a,
    mixed_rebind_b,
    mixed_rebind_c,
    mixed_rebind_d,
    mixed_rebind_watcha,
    mixed_rebind_watchc,
    mixed_rebind_table
};

struct MixedRebindCase {
    const char* name{};
    oa::test::Ref link{};
    oa::test::Ref target{};
    oa::test::Ref actor_head{};
    uint32_t actor_flags{};
    oa::test::Ref other_head{};
    uint32_t other_flags{};
    oa::test::Ref a_unit{};
    oa::test::Ref a_next{};
    oa::test::Ref a_object{};
    oa::test::Ref b_unit{};
    oa::test::Ref b_next{};
    oa::test::Ref b_object{};
    oa::test::Ref c_unit{};
    oa::test::Ref c_next{};
    oa::test::Ref c_object{};
    oa::test::Ref d_unit{};
    oa::test::Ref d_next{};
    oa::test::Ref d_object{};
    oa::test::Ref watcha_table{};
    oa::test::Ref watchc_table{};
    /// Index into mixed_rebind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& mixed_rebind_cases = reference_file.cases<MixedRebindCase, 16>("mixed_rebind");
inline const auto& mixed_rebind_changes = reference_file.changes<85>("mixed_rebind");

enum MixedNotifyBuffer : int8_t {
    mixed_notify_actor,
    mixed_notify_other,
    mixed_notify_a,
    mixed_notify_b,
    mixed_notify_c,
    mixed_notify_d,
    mixed_notify_watcha,
    mixed_notify_watchc,
    mixed_notify_table
};

struct MixedNotifyCase {
    const char* name{};
    oa::test::Ref owner{};
    int32_t code{};
    oa::test::Ref actor_head{};
    oa::test::Ref other_head{};
    uint32_t other_flags{};
    oa::test::Ref a_unit{};
    oa::test::Ref a_next{};
    oa::test::Ref a_object{};
    oa::test::Ref b_unit{};
    oa::test::Ref b_next{};
    oa::test::Ref b_object{};
    oa::test::Ref c_unit{};
    oa::test::Ref c_next{};
    oa::test::Ref c_object{};
    oa::test::Ref d_unit{};
    oa::test::Ref d_next{};
    oa::test::Ref d_object{};
    oa::test::Ref watcha_table{};
    oa::test::Ref watchc_table{};
    /// Index into mixed_notify_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MixedNotifyCalled : uint8_t { mixed_notify_calls_event };

inline const auto& mixed_notify_cases = reference_file.cases<MixedNotifyCase, 9>("mixed_notify");
inline const auto& mixed_notify_calls =
    reference_file.calls<MixedNotifyCalled, 2, 14>("mixed_notify");

enum MixedDrainBuffer : int8_t {
    mixed_drain_actor,
    mixed_drain_other,
    mixed_drain_a,
    mixed_drain_b,
    mixed_drain_c,
    mixed_drain_d,
    mixed_drain_watcha,
    mixed_drain_watchc,
    mixed_drain_table
};

struct MixedDrainCase {
    const char* name{};
    oa::test::Ref owner{};
    oa::test::Ref actor_head{};
    oa::test::Ref other_head{};
    uint32_t other_flags{};
    oa::test::Ref a_unit{};
    oa::test::Ref a_next{};
    oa::test::Ref a_object{};
    oa::test::Ref b_unit{};
    oa::test::Ref b_next{};
    oa::test::Ref b_object{};
    oa::test::Ref c_unit{};
    oa::test::Ref c_next{};
    oa::test::Ref c_object{};
    oa::test::Ref d_unit{};
    oa::test::Ref d_next{};
    oa::test::Ref d_object{};
    oa::test::Ref watcha_table{};
    oa::test::Ref watchc_table{};
    /// Index into mixed_drain_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mixed_drain_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MixedDrainCalled : uint8_t { mixed_drain_calls_event };

inline const auto& mixed_drain_cases = reference_file.cases<MixedDrainCase, 9>("mixed_drain");
inline const auto& mixed_drain_changes = reference_file.changes<104>("mixed_drain");
inline const auto& mixed_drain_calls = reference_file.calls<MixedDrainCalled, 2, 14>("mixed_drain");

/// A and C are orders with receivers. B and D are the first and last flying goal.
constexpr std::array<oa_ref32, 8> tokens{0x1000, 0x1138, 1, 0x80000001, 2, 0x80000002, 3, 4};

/// Use the recorded buffers' references for the byte comparisons.
constexpr std::array<oa_ref32, 8> references{
    0x38001000, 0x38001200, 0x38001400, 0x38001500, 0x38001600, 0x38001700, 0x38001800, 0x38001900
};

oa_ref32 token(auto ref) {
    return ref.buffer < 0 ? 0 : tokens.at(static_cast<size_t>(ref.buffer));
}

oa_ref32 reference(oa_ref32 value) {
    for (size_t i = 0; i < tokens.size(); ++i)
        if (tokens[i] == value)
            return references[i];
    OA_CHECK(value == 0);
    return 0;
}

struct Image {
    KingdomsUnit units[2]{};
    UnitCallbackNode links[4]{};

    void apply(const auto& change) {
        auto* record = change.buffer < 2 ? reinterpret_cast<uint8_t*>(&units[change.buffer])
                                         : reinterpret_cast<uint8_t*>(&links[change.buffer - 2]);
        record[change.offset] = change.value;
    }
};

struct Scene {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    KingdomsUnit units[2]{};
    KingdomsOrder orders[3]{};
    uint8_t occupied[3]{0, 1, 1};
    OrderStore store{orders, occupied, 3};
    uint8_t bytes[2 * goal_slot_bytes]{};
    uint8_t used[2]{1, 1};
    GoalStore goals{bytes, used, 2};
    OrderQueueEnv queue{};
    oa_ref32 objects[2]{};
    int32_t events[2]{};
    uint32_t count{};

    static void notify(void* context, oa_ref32 object, int32_t code) {
        auto& scene = *static_cast<Scene*>(context);
        OA_CHECK(scene.count < 2);
        if (scene.count < 2) {
            scene.objects[scene.count] = object;
            scene.events[scene.count++] = code;
        }
    }

    void check_calls(const auto& row, const auto& calls) const {
        OA_CHECK(count == row.call_count);
        for (uint32_t i = 0; i < count && i < row.call_count; ++i) {
            const auto& call = calls[row.first_call + i];
            OA_CHECK(call.argument_count == 2);
            OA_CHECK(objects[i] == token(call.arguments[0]));
            OA_CHECK(events[i] == call.arguments[1].offset);
        }
    }

    uint8_t* link_bytes(size_t slot) {
        return bytes + slot * goal_slot_bytes + offsetof(OrderTarget, block_after_unit);
    }

    explicit Scene(const auto& row) {
        game->unit_array_begin = 0x1000;
        queue.game = game.get();
        queue.units = units;
        queue.unit_count = 2;
        queue.orders = &store;
        queue.goals = &goals;
        queue.hooks.context = this;
        units[0].callback_list = token(row.actor_head);
        if constexpr (requires { row.actor_flags; })
            units[0].flags = row.actor_flags;
        units[1].callback_list = token(row.other_head);
        units[1].flags = row.other_flags;
        orders[1].target = token(row.a_unit);
        orders[1].link_next = token(row.a_next);
        orders[1].self = token(row.a_object);
        orders[2].target = token(row.c_unit);
        orders[2].link_next = token(row.c_next);
        orders[2].self = token(row.c_object);
        const UnitCallbackNode b{0, token(row.b_unit), token(row.b_next), token(row.b_object)};
        const UnitCallbackNode d{0, token(row.d_unit), token(row.d_next), token(row.d_object)};
        std::memcpy(link_bytes(0), &b, sizeof b);
        std::memcpy(link_bytes(1), &d, sizeof d);
    }

    Image image() {
        Image out{};
        for (size_t i = 0; i < 2; ++i) {
            out.units[i] = units[i];
            out.units[i].callback_list = reference(units[i].callback_list);
            const auto& order = orders[i + 1];
            out.links[i * 2] = {order.callback_method, order.target, order.link_next, order.self};
            std::memcpy(&out.links[i * 2 + 1], link_bytes(i), sizeof(UnitCallbackNode));
        }
        for (auto& link : out.links) {
            link.unit = reference(link.unit);
            link.extra = reference(link.extra);
            link.tail = reference(link.tail);
        }
        return out;
    }

    void check(Image expected, const auto& row, const auto& changes) {
        for (uint32_t i = 0; i < row.change_count; ++i)
            expected.apply(changes[row.first_change + i]);
        const auto got = image();
        OA_CHECK(std::memcmp(&got, &expected, sizeof got) == 0);
    }
};

void check_detach() {
    for (const auto& row : mixed_unlink_cases) {
        Scene scene(row);
        const auto before = scene.image();
        unlink_flying_goal(scene.queue, 1);
        scene.check(before, row, mixed_unlink_changes);
    }
}

void check_rebind() {
    for (const auto& row : mixed_rebind_cases) {
        Scene scene(row);
        const auto before = scene.image();
        auto* target = row.target.buffer < 0 ? nullptr : &scene.units[row.target.buffer];
        if (row.link.buffer == mixed_rebind_a) {
            order_rebind_target(scene.orders[1], target, scene.queue);
        } else {
            UnitCallbackNode link{};
            std::memcpy(&link, scene.link_bytes(0), sizeof link);
            rebind_flying_goal_link(scene.queue, 1, link, target);
            std::memcpy(scene.link_bytes(0), &link, sizeof link);
        }
        scene.check(before, row, mixed_rebind_changes);
    }
}

void check_walks() {
    for (const auto& row : mixed_notify_cases) {
        Scene scene(row);
        const auto before = scene.image();
        notify_unit_callbacks(
            scene.units[0], scene.orders, row.code, &scene, Scene::notify, &scene.goals
        );
        scene.check_calls(row, mixed_notify_calls);
        const auto after = scene.image();
        OA_CHECK(std::memcmp(&before, &after, sizeof before) == 0);
    }
    for (const auto& row : mixed_drain_cases) {
        Scene scene(row);
        const auto before = scene.image();
        sim_clear_unit_callbacks(scene.queue, scene.units[0], Scene::notify);
        scene.check_calls(row, mixed_drain_calls);
        scene.check(before, row, mixed_drain_changes);
    }
}
} // namespace

int main() {
    check_detach();
    check_rebind();
    check_walks();
    return oa::test::check_exit_status();
}
