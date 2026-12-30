// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Model emitter creation, draw order, steam blending and lightning displacement.

#include "oa/kingdoms/present/effects.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <span>
#include <type_traits>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::effects;
namespace picture = oa::kingdoms::present::core;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/effects/tests/cases/model_emitters_test.txt"
};

enum FlameLaunchBuffer : int8_t {
    flame_launch_behavior,
    flame_launch_shot,
    flame_launch_actor,
    flame_launch_slot,
    flame_launch_emitter,
    flame_launch_node
};

struct FlameLaunchCase {
    const char* name{};
    oa::test::Ref arg_behavior{};
    oa::test::Ref arg_shot{};
    oa::test::Ref arg_actor{};
    oa::test::Ref arg_slot{};
    uint32_t behavior_time{};
    uint32_t behavior_kind{};
    uint32_t shot_ready{};
    oa::test::Ref free_head{};
    /// Index into flame_launch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flame_launch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlameLaunchCalled : uint8_t { flame_launch_calls_timed, flame_launch_calls_allocate };

inline const auto& flame_launch_cases = reference_file.cases<FlameLaunchCase, 6>("flame_launch");
inline const auto& flame_launch_changes = reference_file.changes<78>("flame_launch");
inline const auto& flame_launch_calls =
    reference_file.calls<FlameLaunchCalled, 4, 12>("flame_launch");

enum FlameReapBuffer : int8_t { flame_reap_emitter, flame_reap_nodes };

struct FlameReapCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref emitter_head{};
    uint32_t emitter_count{};
    oa::test::Ref nodes_next0{};
    oa::test::Ref nodes_previous0{};
    int32_t nodes_x0{};
    int32_t nodes_dx0{};
    int32_t nodes_life0{};
    oa::test::Ref nodes_next1{};
    oa::test::Ref nodes_previous1{};
    int32_t nodes_x1{};
    int32_t nodes_dx1{};
    int32_t nodes_life1{};
    oa::test::Ref nodes_next2{};
    oa::test::Ref nodes_previous2{};
    int32_t nodes_x2{};
    int32_t nodes_dx2{};
    int32_t nodes_life2{};
    oa::test::Ref free_head{};
    uint8_t result{};
    /// Index into flame_reap_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& flame_reap_cases = reference_file.cases<FlameReapCase, 6>("flame_reap");
inline const auto& flame_reap_changes = reference_file.changes<40>("flame_reap");

enum FlameReleaseBuffer : int8_t { flame_release_emitter, flame_release_nodes };

struct FlameReleaseCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t flags{};
    oa::test::Ref emitter_head{};
    uint32_t emitter_count{};
    oa::test::Ref nodes_next0{};
    oa::test::Ref nodes_previous0{};
    int32_t nodes_x0{};
    int32_t nodes_dx0{};
    int32_t nodes_life0{};
    oa::test::Ref nodes_next1{};
    oa::test::Ref nodes_previous1{};
    int32_t nodes_x1{};
    int32_t nodes_dx1{};
    int32_t nodes_life1{};
    oa::test::Ref nodes_next2{};
    oa::test::Ref nodes_previous2{};
    int32_t nodes_x2{};
    int32_t nodes_dx2{};
    int32_t nodes_life2{};
    oa::test::Ref free_head{};
    oa::test::Ref result{};
    /// Index into flame_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flame_release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlameReleaseCalled : uint8_t { flame_release_calls_drop };

inline const auto& flame_release_cases = reference_file.cases<FlameReleaseCase, 6>("flame_release");
inline const auto& flame_release_changes = reference_file.changes<68>("flame_release");
inline const auto& flame_release_calls =
    reference_file.calls<FlameReleaseCalled, 1, 3>("flame_release");

/// Rebuild the recorded ring, then compare the list size, particle motion and lifetime.
/// Links are local slots, so compare their traversal separately from the sample bytes.
template <class Case, class Changes>
void check_flame_walk(const Case& row, const Changes& changes) {
    using Node = ParticleNode<FlameParticle>;
    std::array<Node, 3> nodes{};
    auto set = [&](size_t i, auto next, auto previous, int32_t x, int32_t dx, int32_t life) {
        nodes[i].next = static_cast<oa_ref32>(next.offset / sizeof(Node) + 1);
        nodes[i].previous = static_cast<oa_ref32>(previous.offset / sizeof(Node) + 1);
        nodes[i].particle.position.x = x;
        nodes[i].particle.velocity.x = dx;
        nodes[i].particle.life = life;
    };
    set(0, row.nodes_next0, row.nodes_previous0, row.nodes_x0, row.nodes_dx0, row.nodes_life0);
    set(1, row.nodes_next1, row.nodes_previous1, row.nodes_x1, row.nodes_dx1, row.nodes_life1);
    set(2, row.nodes_next2, row.nodes_previous2, row.nodes_x2, row.nodes_dx2, row.nodes_life2);
    ParticleChain list{};
    list.count = row.emitter_count;
    ParticleStore<FlameParticle> store{nodes, 0, 3};
    auto expected = nodes;
    auto expected_list = list;
    for (const auto& change : std::span{changes}.subspan(row.first_change, row.change_count)) {
        if (change.buffer == 0)
            reinterpret_cast<unsigned char*>(&expected_list)[change.offset] = change.value;
        else
            reinterpret_cast<unsigned char*>(expected.data())[change.offset] = change.value;
    }
    if constexpr (std::is_same_v<Case, FlameReleaseCase>) {
        const auto released =
            render_release_flames(list, store, static_cast<uint8_t>(row.flags), 0);
        const auto drops = std::span(flame_release_calls).subspan(row.first_call, row.call_count);
        OA_CHECK(drops.size() == (released ? 1u : 0u));
        for (const auto& drop : drops) {
            OA_CHECK(drop.called == flame_release_calls_drop);
            OA_CHECK(drop.arguments[0].buffer == row.self.buffer);
            OA_CHECK(drop.arguments[0].offset == row.self.offset);
        }
        // The original frees the head. Its address and our one-based slot
        // have different low bytes before release.
        OA_CHECK(list.sentinel == 0);
        OA_CHECK(store.free_head == 1);
    } else {
        OA_CHECK(render_reap_life_particles(list, store) == bool(row.result));
        auto link = nodes[0].next;
        for (size_t i = 1; i <= row.emitter_count; ++i) {
            if (expected[i].particle.life > 0) {
                OA_CHECK(link == i + 1);
                link = nodes[i].next;
            }
        }
        OA_CHECK(link == list.sentinel);
    }
    OA_CHECK(list.count == expected_list.count);
    for (size_t i = 0; i < nodes.size(); ++i)
        OA_CHECK(
            std::memcmp(&nodes[i].particle, &expected[i].particle, sizeof(FlameParticle)) == 0
        );
    auto free_node = store.free_head;
    if constexpr (std::is_same_v<Case, FlameReleaseCase>)
        free_node = nodes[0].next;
    for (size_t i = row.emitter_count; i > 0; --i) {
        if (!list.sentinel || expected[i].particle.life <= 0) {
            OA_CHECK(free_node == i + 1);
            free_node = nodes[i].next;
        }
    }
    OA_CHECK(free_node == 0);
}

/// Compare the launch suffix with the recorded timed call and allocation.
void check_flame_launch() {
    for (const auto& row : flame_launch_cases) {
        const auto calls = std::span{flame_launch_calls}.subspan(row.first_call, row.call_count);
        OA_CHECK(calls.size() == 2);
        OA_CHECK(calls.front().called == flame_launch_calls_timed);
        OA_CHECK(calls.back().called == flame_launch_calls_allocate);
        OA_CHECK(calls.back().arguments[0].offset == sizeof(FlameEmitter));
        KingdomsShot expected{};
        FlameEmitter emitter{};
        // The allocation in the recording starts zeroed, including the low byte of the head.
        emitter.list.sentinel = 0;
        ParticleLinks sentinel{};
        for (const auto& change :
             std::span{flame_launch_changes}.subspan(row.first_change, row.change_count)) {
            const auto write = [&](auto& object) {
                OA_CHECK(change.offset < sizeof(object));
                if (change.offset < sizeof(object))
                    reinterpret_cast<unsigned char*>(&object)[change.offset] = change.value;
            };
            if (change.buffer == flame_launch_shot)
                write(expected);
            else if (change.buffer == flame_launch_emitter)
                write(emitter);
            else if (change.buffer == flame_launch_node)
                write(sentinel);
            else
                OA_CHECK(false);
        }
        KingdomsShot shot{};
        shot.ready_tick = row.shot_ready;
        KingdomsFlameWeapon behavior{};
        behavior.emit_time = static_cast<int32_t>(row.behavior_time);
        behavior.kind = static_cast<int32_t>(row.behavior_kind);
        EmitterSlot<FlameEmitter> slot{};
        if (calls.back().result.buffer == flame_launch_emitter) {
            slot.reference = 1;
            slot.operations = 2;
            slot.head = 3;
        }
        render_attach_flame(shot, behavior, slot);
        OA_CHECK(shot.next_tick == expected.next_tick);
        OA_CHECK(bool(shot.object_a) == bool(expected.object_a));
        if (!expected.object_a)
            continue;
        OA_CHECK(shot.object_a == slot.reference);
        OA_CHECK(slot.emitter.kind == emitter.kind);
        OA_CHECK(slot.emitter.list.count == emitter.list.count);
        OA_CHECK(slot.emitter.list.cap == emitter.list.cap);
        OA_CHECK(slot.emitter.list.calls == slot.operations);
        OA_CHECK(slot.emitter.list.sentinel == slot.head);
        OA_CHECK(
            sentinel.next == emitter.list.sentinel && sentinel.previous == emitter.list.sentinel
        );
        OA_CHECK(slot.sentinel.next == slot.head && slot.sentinel.previous == slot.head);
    }
}

enum BatchBuffer : int8_t {
    batch_list,
    batch_nodes,
    batch_lock,
    batch_device,
    batch_game,
    batch_methods,
    batch_vertices
};

struct BatchCase {
    oa::test::Ref emitter{};
    oa::test::Ref list_head{};
    oa::test::Ref list_begin{};
    oa::test::Ref nodes_links[2]{};
    oa::test::Ref nodes_red[2]{};
    oa::test::Ref nodes_blue[2]{};
    int32_t nodes_red_pos[3]{};
    int32_t nodes_red_point[4]{};
    int32_t nodes_blue_pos[3]{};
    int32_t nodes_blue_point[4]{};
    oa::test::Ref device_ops{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    oa::test::Ref world{};
    /// Index into batch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into batch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BatchCalled : uint8_t {
    batch_calls_holder,
    batch_calls_enter,
    batch_calls_leave,
    batch_calls_mode,
    batch_calls_submit
};

using BatchCall = oa::test::Call<BatchCalled, 4>;

inline const auto& batch_cases = reference_file.cases<BatchCase, 4>("batch");
inline const auto& batch_changes = reference_file.changes<102>("batch");
inline const auto& batch_calls = reference_file.calls<BatchCalled, 4, 20>("batch");

enum BoltBuffer : int8_t { bolt_points, bolt_stream };

struct BoltCase {
    oa::test::Ref line{};
    int32_t low{};
    int32_t high{};
    int32_t amplitude{};
    int32_t points_xy[18]{};
    uint32_t stream_seed{};
    /// Index into bolt_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bolt_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BoltCalled : uint8_t { bolt_calls_state };

inline const auto& bolt_cases = reference_file.cases<BoltCase, 11>("bolt");
inline const auto& bolt_changes = reference_file.changes<147>("bolt");
inline const auto& bolt_calls = reference_file.calls<BoltCalled, 1, 31>("bolt");

enum BubblesBuffer : int8_t { bubbles_a, bubbles_b };

struct BubblesCase {
    oa::test::Ref start{};
    oa::test::Ref end{};
    int32_t life{};
    int32_t layer{};
    int32_t a_xyz[3]{};
    int32_t b_xyz[3]{};
};

inline const auto& bubbles_cases = reference_file.cases<BubblesCase, 1>("bubbles");

enum CircleBuffer : int8_t {
    circle_list,
    circle_nodes,
    circle_lock,
    circle_device,
    circle_game,
    circle_seq,
    circle_frames
};

struct CircleCase {
    oa::test::Ref emitter{};
    oa::test::Ref list_head{};
    oa::test::Ref list_begin{};
    oa::test::Ref nodes_links[2]{};
    oa::test::Ref nodes_red[2]{};
    oa::test::Ref nodes_blue[2]{};
    int32_t nodes_red_pos[3]{};
    oa::test::Ref nodes_red_seq{};
    int32_t nodes_red_remaining{};
    int32_t nodes_red_total{};
    int32_t nodes_blue_pos[3]{};
    oa::test::Ref nodes_blue_seq{};
    int32_t nodes_blue_remaining{};
    int32_t nodes_blue_total{};
    oa::test::Ref device_ops{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint16_t seq_count{};
    oa::test::Ref seq_frame0{};
    oa::test::Ref seq_frame1{};
    oa::test::Ref seq_frame2{};
    oa::test::Ref seq_frame3{};
    oa::test::Ref world{};
    /// Index into circle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CircleCalled : uint8_t {
    circle_calls_holder,
    circle_calls_enter,
    circle_calls_leave,
    circle_calls_draw
};

inline const auto& circle_cases = reference_file.cases<CircleCase, 4>("circle");
inline const auto& circle_calls = reference_file.calls<CircleCalled, 6, 19>("circle");

enum DarkBuffer : int8_t { dark_a, dark_model, dark_emitter, dark_head, dark_game };

struct DarkCase {
    oa::test::Ref point{};
    oa::test::Ref owner{};
    int32_t a_xyz[3]{};
    oa::test::Ref model_smoke{};
    oa::test::Ref world{};
    oa::test::Ref shared_smoke{};
    oa::test::Ref free_node{};
    /// Index into dark_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dark_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DarkCalled : uint8_t { dark_calls_allocate, dark_calls_spawn };

inline const auto& dark_cases = reference_file.cases<DarkCase, 4>("dark");
inline const auto& dark_changes = reference_file.changes<22>("dark");
inline const auto& dark_calls = reference_file.calls<DarkCalled, 6, 6>("dark");

enum FireBuffer : int8_t {
    fire_list,
    fire_nodes,
    fire_lock,
    fire_device,
    fire_game,
    fire_seq,
    fire_frames
};

struct FireCase {
    oa::test::Ref emitter{};
    oa::test::Ref list_head{};
    oa::test::Ref list_begin{};
    oa::test::Ref nodes_links[2]{};
    oa::test::Ref nodes_red[2]{};
    oa::test::Ref nodes_blue[2]{};
    int32_t nodes_red_pos[3]{};
    int32_t nodes_red_kind{};
    int32_t nodes_red_remaining{};
    int32_t nodes_red_total{};
    int32_t nodes_blue_pos[3]{};
    int32_t nodes_blue_kind{};
    int32_t nodes_blue_remaining{};
    int32_t nodes_blue_total{};
    oa::test::Ref device_ops{};
    int32_t game_view[2]{};
    oa::test::Ref game_flame{};
    oa::test::Ref game_blue{};
    oa::test::Ref game_diesel{};
    int32_t game_clip[4]{};
    uint16_t seq_count{};
    oa::test::Ref seq_frame0{};
    oa::test::Ref seq_frame1{};
    oa::test::Ref seq_frame2{};
    oa::test::Ref seq_frame3{};
    oa::test::Ref world{};
    /// Index into fire_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FireCalled : uint8_t {
    fire_calls_holder,
    fire_calls_enter,
    fire_calls_leave,
    fire_calls_draw
};

inline const auto& fire_cases = reference_file.cases<FireCase, 4>("fire");
inline const auto& fire_calls = reference_file.calls<FireCalled, 6, 19>("fire");

enum HailBuffer : int8_t {
    hail_list,
    hail_nodes,
    hail_lock,
    hail_device,
    hail_game,
    hail_seq,
    hail_frames
};

struct HailCase {
    oa::test::Ref emitter{};
    oa::test::Ref list_head{};
    oa::test::Ref list_begin{};
    oa::test::Ref nodes_links[2]{};
    oa::test::Ref nodes_red[2]{};
    oa::test::Ref nodes_blue[2]{};
    int32_t nodes_red_pos[3]{};
    uint16_t nodes_red_frame{};
    oa::test::Ref nodes_red_seq{};
    int32_t nodes_blue_pos[3]{};
    uint16_t nodes_blue_frame{};
    oa::test::Ref nodes_blue_seq{};
    oa::test::Ref device_ops{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint16_t seq_count{};
    oa::test::Ref seq_frame0{};
    oa::test::Ref seq_frame1{};
    oa::test::Ref seq_frame2{};
    oa::test::Ref seq_frame3{};
    oa::test::Ref world{};
    /// Index into hail_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HailCalled : uint8_t {
    hail_calls_holder,
    hail_calls_enter,
    hail_calls_leave,
    hail_calls_draw
};

inline const auto& hail_cases = reference_file.cases<HailCase, 4>("hail");
inline const auto& hail_calls = reference_file.calls<HailCalled, 6, 19>("hail");

enum LargeBuffer : int8_t { large_a, large_model, large_emitter, large_head, large_game };

struct LargeCase {
    oa::test::Ref point{};
    oa::test::Ref owner{};
    int32_t a_xyz[3]{};
    oa::test::Ref model_smoke{};
    oa::test::Ref world{};
    oa::test::Ref shared_smoke{};
    oa::test::Ref free_node{};
    /// Index into large_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into large_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LargeCalled : uint8_t { large_calls_allocate, large_calls_spawn };

inline const auto& large_cases = reference_file.cases<LargeCase, 4>("large");
inline const auto& large_changes = reference_file.changes<22>("large");
inline const auto& large_calls = reference_file.calls<LargeCalled, 6, 6>("large");

enum SpriteBuffer : int8_t {
    sprite_list,
    sprite_nodes,
    sprite_lock,
    sprite_device,
    sprite_game,
    sprite_seq,
    sprite_frames
};

struct SpriteCase {
    oa::test::Ref emitter{};
    oa::test::Ref list_head{};
    oa::test::Ref list_begin{};
    oa::test::Ref nodes_links[2]{};
    oa::test::Ref nodes_red[2]{};
    oa::test::Ref nodes_blue[2]{};
    int32_t nodes_red_pos[3]{};
    uint16_t nodes_red_frame{};
    oa::test::Ref nodes_red_seq{};
    int32_t nodes_blue_pos[3]{};
    uint16_t nodes_blue_frame{};
    oa::test::Ref nodes_blue_seq{};
    oa::test::Ref device_ops{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint16_t seq_count{};
    oa::test::Ref seq_frame0{};
    oa::test::Ref seq_frame1{};
    oa::test::Ref seq_frame2{};
    oa::test::Ref seq_frame3{};
    oa::test::Ref world{};
    /// Index into sprite_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SpriteCalled : uint8_t {
    sprite_calls_holder,
    sprite_calls_enter,
    sprite_calls_leave,
    sprite_calls_draw
};

inline const auto& sprite_cases = reference_file.cases<SpriteCase, 4>("sprite");
inline const auto& sprite_calls = reference_file.calls<SpriteCalled, 6, 19>("sprite");

enum VapourBuffer : int8_t { vapour_a, vapour_model, vapour_emitter, vapour_head, vapour_game };

struct VapourCase {
    oa::test::Ref point{};
    oa::test::Ref owner{};
    int32_t a_xyz[3]{};
    oa::test::Ref model_smoke{};
    oa::test::Ref world{};
    oa::test::Ref shared_smoke{};
    oa::test::Ref free_node{};
    /// Index into vapour_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into vapour_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum VapourCalled : uint8_t { vapour_calls_allocate, vapour_calls_spawn };

inline const auto& vapour_cases = reference_file.cases<VapourCase, 4>("vapour");
inline const auto& vapour_changes = reference_file.changes<22>("vapour");
inline const auto& vapour_calls = reference_file.calls<VapourCalled, 6, 6>("vapour");

enum WakeBuffer : int8_t { wake_a, wake_b, wake_model, wake_emitter, wake_head, wake_batch };

struct WakeCase {
    oa::test::Ref start{};
    oa::test::Ref end{};
    int32_t life{};
    oa::test::Ref owner{};
    int32_t a_xyz[3]{};
    int32_t b_xyz[3]{};
    oa::test::Ref model_wake{};
    /// Index into wake_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wake_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WakeCalled : uint8_t {
    wake_calls_allocate,
    wake_calls_node,
    wake_calls_release,
    wake_calls_spawn
};

inline const auto& wake_cases = reference_file.cases<WakeCase, 3>("wake");
inline const auto& wake_changes = reference_file.changes<35>("wake");
inline const auto& wake_calls = reference_file.calls<WakeCalled, 5, 8>("wake");

/// Applies the changed bytes to a copy of the initial record, including all untouched fields.
template <class Record, class Case, class Changes>
Record after(Record initial, const Case& c, const Changes& changes, int buffer, size_t base = 0) {
    auto bytes = std::as_writable_bytes(std::span(&initial, 1));
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        if (change.buffer != buffer)
            continue;
        const size_t i = change.offset - base;
        OA_CHECK(i < bytes.size());
        if (i < bytes.size())
            bytes[i] = static_cast<std::byte>(change.value);
    }
    return initial;
}

template <class Record>
void fill_record(Record& value) {
    auto bytes = std::as_writable_bytes(std::span(&value, 1));
    std::fill(bytes.begin(), bytes.end(), std::byte{0xa5});
}

template <class Record>
void check_record(const Record& actual, const Record& expected) {
    OA_CHECK(std::memcmp(&actual, &expected, sizeof actual) == 0);
}

KingdomsPoint point(const int32_t* values) {
    return {values[0], values[1], values[2]};
}

void check_lightning() {
    for (const auto& c : bolt_cases) {
        std::array<picture::PicturePoint, 9> points{};
        for (size_t i = 0; i < points.size(); ++i)
            points[i] = {c.points_xy[2 * i], c.points_xy[2 * i + 1]};
        auto seed = c.stream_seed;
        const auto expected = after(points, c, bolt_changes, bolt_points);
        const auto final_seed = after(seed, c, bolt_changes, bolt_stream, 20);
        render_subdivide_lightning(points, c.low, c.high, c.amplitude, seed);
        check_record(points, expected);
        OA_CHECK(seed == final_seed);
        for (const auto& call : std::span(bolt_calls).subspan(c.first_call, c.call_count))
            OA_CHECK(call.result.buffer == bolt_stream);
    }
}

void check_bubbles() {
    for (const auto& c : bubbles_cases) {
        auto a = point(c.a_xyz);
        auto b = point(c.b_xyz);
        render_submerged_bubbles(a, b, c.life, c.layer);
        check_record(a, point(c.a_xyz));
        check_record(b, point(c.b_xyz));
    }
}

struct Spawn {
    uint32_t calls{};
    oa_ref32 emitter{};
    uint32_t count{};
    const KingdomsPoint* start{};
    const KingdomsPoint* end{};
    int32_t ticks{};
    bool dark{};
    bool steam{};
};

void check_wakes() {
    for (const auto& c : wake_cases) {
        const auto calls = std::span(wake_calls).subspan(c.first_call, c.call_count);
        const auto& spawn = calls.back();
        KingdomsModelObject model{};
        // References into the case buffers. The operations token belongs to the owner.
        constexpr oa_ref32 emitter = 0x38001400;
        model.wake_emitter = c.model_wake.buffer == wake_emitter ? emitter : 0;
        WakeStorage storage{};
        storage.owner = 0x38001200;
        storage.buffer = 0x38001600;
        auto& slot = storage.slot;
        slot.reference = calls.front().result.buffer == wake_emitter ? emitter : 0;
        slot.head = 0x38001500;
        fill_record(slot.emitter);
        const auto expected = after(slot.emitter, c, wake_changes, wake_emitter);
        slot.operations =
            after(WakeEmitter{}, wake_cases[0], wake_changes, wake_emitter).list.calls;
        const auto links = after(slot.sentinel, c, wake_changes, wake_head);
        const auto owner = after(model, c, wake_changes, wake_model);
        if (calls.front().called == wake_calls_allocate) {
            OA_CHECK(calls.front().arguments[0].offset == sizeof(WakeEmitter));
            if (slot.reference) {
                OA_CHECK(calls[1].called == wake_calls_node);
                OA_CHECK(calls[1].arguments[1].offset == sizeof(sim::map::SprayNode));
                OA_CHECK(calls[2].arguments[0].offset == sizeof(storage.vertices));
                OA_CHECK(
                    calls[3].called == wake_calls_release && calls[3].arguments[0].offset == 0
                );
            }
        }
        const auto a = point(c.a_xyz);
        const auto b = point(c.b_xyz);
        Spawn got{};
        ParticleSpawnHooks hooks{&got};
        hooks.wake = [](void* p,
                        oa_ref32 ref,
                        uint32_t count,
                        const KingdomsPoint& from,
                        const KingdomsPoint& to,
                        int32_t life) {
            auto& result = *static_cast<Spawn*>(p);
            result = {result.calls + 1, ref, count, &from, &to, life};
        };
        render_make_fx_list(a, b, c.life, model, storage, hooks);
        check_record(model, owner);
        check_record(slot.emitter, expected);
        check_record(slot.sentinel, links);
        OA_CHECK(got.calls == 1);
        OA_CHECK(spawn.called == wake_calls_spawn);
        OA_CHECK(got.emitter == (spawn.arguments[0].buffer == wake_emitter ? emitter : 0));
        OA_CHECK(got.count == spawn.arguments[1].offset);
        OA_CHECK(got.start == &a && spawn.arguments[2].buffer == c.start.buffer);
        OA_CHECK(got.end == &b && spawn.arguments[3].buffer == c.end.buffer);
        OA_CHECK(got.ticks == spawn.arguments[4].offset);
    }
}

// clang-format off
enum BurnBuffer : int8_t { burn_pos, burn_model, burn_chain, burn_nodes };

struct BurnCase {
    const char* name{};
    oa::test::Ref point{};
    int32_t variant{};
    oa::test::Ref owner{};
    oa::test::Ref model_fire{};
    oa::test::Ref chain_head{};
    uint32_t chain_live{};
    uint32_t chain_cap{};
    oa::test::Ref nodes_next0{};
    oa::test::Ref nodes_prev0{};
    oa::test::Ref nodes_next1{};
    oa::test::Ref nodes_prev1{};
    oa::test::Ref nodes_next2{};
    oa::test::Ref nodes_prev2{};
    oa::test::Ref nodes_next3{};
    oa::test::Ref nodes_prev3{};
    oa::test::Ref free_head{};
    /// Index into burn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into burn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BurnCalled : uint8_t { burn_calls_allocate, burn_calls_spawn };

inline const auto& burn_cases = reference_file.cases<BurnCase, 4>("burn");
inline const auto& burn_changes = reference_file.changes<36>("burn");
inline const auto& burn_calls = reference_file.calls<BurnCalled, 4, 7>("burn");


enum QuenchBuffer : int8_t { quench_chain, quench_nodes };

struct QuenchCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t flags{};
    oa::test::Ref chain_head{};
    uint32_t chain_live{};
    uint32_t chain_cap{};
    oa::test::Ref nodes_next0{};
    oa::test::Ref nodes_prev0{};
    oa::test::Ref nodes_next1{};
    oa::test::Ref nodes_prev1{};
    oa::test::Ref nodes_next2{};
    oa::test::Ref nodes_prev2{};
    oa::test::Ref nodes_next3{};
    oa::test::Ref nodes_prev3{};
    oa::test::Ref free_head{};
    oa::test::Ref result{};
    /// Index into quench_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into quench_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum QuenchCalled : uint8_t { quench_calls_drop };

inline const auto& quench_cases = reference_file.cases<QuenchCase, 5>("quench");
inline const auto& quench_changes = reference_file.changes<44>("quench");
inline const auto& quench_calls = reference_file.calls<QuenchCalled, 1, 2>("quench");


enum ScorchBuffer : int8_t { scorch_chain, scorch_nodes };

struct ScorchCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref chain_head{};
    uint32_t chain_live{};
    uint32_t chain_cap{};
    oa::test::Ref nodes_next0{};
    oa::test::Ref nodes_prev0{};
    oa::test::Ref nodes_next1{};
    oa::test::Ref nodes_prev1{};
    oa::test::Ref nodes_next2{};
    oa::test::Ref nodes_prev2{};
    oa::test::Ref nodes_next3{};
    oa::test::Ref nodes_prev3{};
    oa::test::Ref free_head{};
    uint8_t result{};
    /// Index into scorch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scorch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScorchCalled : uint8_t { scorch_calls_step };

inline const auto& scorch_cases = reference_file.cases<ScorchCase, 7>("scorch");
inline const auto& scorch_changes = reference_file.changes<18>("scorch");
inline const auto& scorch_calls = reference_file.calls<ScorchCalled, 1, 10>("scorch");


// clang-format on

/// Compare each link in the recorded address space after the list walk.
struct Fires {
    using Node = ParticleNode<DamageFlame>;
    std::array<Node, 4> nodes{};
    ParticleChain chain{};
    ParticleStore<DamageFlame> store{nodes};
    static constexpr oa_ref32 base = 0x38001100;

    static oa_ref32 address(oa_ref32 link) {
        return link ? static_cast<oa_ref32>(base + (link - 1) * sizeof(Node)) : 0;
    }

    template <class Case, class Changes>
    void run(const Case& c, const Changes& changes) {
        const auto index = [](auto ref) -> oa_ref32 {
            return ref.buffer < 0 ? 0 : static_cast<oa_ref32>(1 + ref.offset / sizeof(Node));
        };
        store.free_head = index(c.free_head);
        chain.sentinel = index(c.chain_head);
        chain.count = c.chain_live;
        chain.cap = c.chain_cap;
        const auto refs = std::array{
            c.nodes_next0,
            c.nodes_prev0,
            c.nodes_next1,
            c.nodes_prev1,
            c.nodes_next2,
            c.nodes_prev2,
            c.nodes_next3,
            c.nodes_prev3
        };
        for (size_t i = 0; i < nodes.size(); ++i) {
            nodes[i].next = index(refs[2 * i]);
            nodes[i].previous = index(refs[2 * i + 1]);
        }
        const auto recorded = [&] {
            auto copy = nodes;
            for (auto& node : copy) {
                node.next = address(node.next);
                node.previous = address(node.previous);
                node.particle = {};
            }
            return copy;
        };
        auto initial = chain;
        initial.sentinel = address(chain.sentinel);
        const auto final_list = after(initial, c, changes, 0);
        const auto links = after(recorded(), c, changes, 1);
        if constexpr (std::is_same_v<Case, ScorchCase>) {
            std::array<oa::formats::gaf::Sequence, 1> sequences{};
            sequences[0].frames.resize(1);
            sequences[0].frames[0].duration = 3;
            for (const auto& call : std::span(scorch_calls).subspan(c.first_call, c.call_count)) {
                OA_CHECK(call.arguments[0].buffer == scorch_nodes);
                const auto slot = static_cast<size_t>(call.arguments[0].offset) / sizeof(Node);
                auto& flame = nodes.at(slot).particle;
                render_init_spray_particle(flame, {}, 1, sequences);
                flame.life = call.result.offset ? 2 : 1;
            }
            OA_CHECK(render_step_damage_flames(chain, store, sequences) == (c.result != 0));
            for (const auto& call : std::span(scorch_calls).subspan(c.first_call, c.call_count)) {
                const auto slot = static_cast<size_t>(call.arguments[0].offset) / sizeof(Node);
                OA_CHECK(nodes.at(slot).particle.life == call.result.offset);
            }
        } else {
            const bool release = render_release_damage_flames(
                chain, store, static_cast<uint8_t>(c.flags), final_list.calls
            );
            OA_CHECK(release == (c.call_count != 0));
            if (c.call_count)
                OA_CHECK(quench_calls[c.first_call].arguments[0].buffer == c.result.buffer);
            OA_CHECK(store.free_head == index(c.chain_head));
        }
        chain.sentinel = address(chain.sentinel);
        check_record(chain, final_list);
        check_record(recorded(), links);
    }
};

void check_damage_flames() {
    for (const auto& c : burn_cases) {
        constexpr oa_ref32 emitter = 0x38001300;
        constexpr oa_ref32 nodes = 0x38001400;
        const auto calls = std::span(burn_calls).subspan(c.first_call, c.call_count);
        const auto& spawn = calls.back();
        KingdomsModelObject model{};
        model.damage_flame_emitter = c.model_fire.buffer == burn_chain ? emitter : 0;
        EmitterSlot<ParticleChain> slot{};
        slot.reference = emitter;
        slot.head = nodes + static_cast<uint32_t>(c.free_head.offset);
        slot.operations = after(ParticleChain{}, burn_cases[0], burn_changes, burn_chain).calls;
        slot.emitter = {0, 0, nodes, c.chain_live, c.chain_cap};
        slot.sentinel.next = nodes + static_cast<uint32_t>(c.nodes_next3.offset);
        const auto owner = after(model, c, burn_changes, burn_model);
        const auto expected = after(slot.emitter, c, burn_changes, burn_chain);
        const auto links = after(
            slot.sentinel, c, burn_changes, burn_nodes, static_cast<size_t>(c.free_head.offset)
        );
        if (calls.size() > 1)
            OA_CHECK(calls.front().arguments[0].offset == sizeof(ParticleChain));
        KingdomsPoint origin{};
        Spawn got{};
        ParticleSpawnHooks hooks{&got};
        hooks.damage =
            [](void* p, oa_ref32 ref, uint32_t count, const KingdomsPoint& from, int32_t variant) {
                auto& result = *static_cast<Spawn*>(p);
                result = {result.calls + 1, ref, count, &from, nullptr, variant};
            };
        render_emit_damage_flame(origin, c.variant, model, slot, hooks);
        check_record(model, owner);
        check_record(slot.emitter, expected);
        check_record(slot.sentinel, links);
        OA_CHECK(
            got.calls == 1 && got.emitter == emitter && spawn.arguments[0].buffer == burn_chain
        );
        OA_CHECK(got.count == spawn.arguments[1].offset);
        OA_CHECK(got.start == &origin && spawn.arguments[2].buffer == c.point.buffer);
        OA_CHECK(got.ticks == spawn.arguments[3].offset);
    }
    for (const auto& c : scorch_cases)
        Fires{}.run(c, scorch_changes);
    for (const auto& c : quench_cases)
        Fires{}.run(c, quench_changes);
}

template <class Cases, class Calls, class Changes, class Emit>
void check_smoke(const Cases& cases, const Calls& all_calls, const Changes& changes, Emit emit) {
    // All three puff sets use the same five buffers.
    constexpr oa_ref32 emitter = 0x38001300;
    for (const auto& c : cases) {
        const auto calls = std::span(all_calls).subspan(c.first_call, c.call_count);
        const auto& spawn = calls.back();
        KingdomsModelObject model{};
        model.smoke_emitter = c.model_smoke.buffer == large_emitter ? emitter : 0;
        SmokeStorage storage{};
        auto& slot = storage.slot;
        slot.reference = calls.front().result.buffer == large_emitter ? emitter : 0;
        slot.head = 0x38001400;
        slot.operations = after(ParticleChain{}, cases[0], changes, large_emitter).calls;
        storage.shared = static_cast<oa_ref32>(c.shared_smoke.offset);
        fill_record(slot.emitter);
        const auto expected = after(slot.emitter, c, changes, large_emitter);
        const auto links = after(slot.sentinel, c, changes, large_head);
        const auto owner = after(model, c, changes, large_model);
        if (calls.size() > 1)
            OA_CHECK(calls.front().arguments[0].offset == sizeof(ParticleChain));
        const auto a = point(c.a_xyz);
        Spawn got{};
        ParticleSpawnHooks hooks{&got};
        hooks.smoke = [](void* p,
                         oa_ref32 ref,
                         uint32_t count,
                         const KingdomsPoint& from,
                         int32_t hold,
                         bool dark,
                         bool steam) {
            auto& result = *static_cast<Spawn*>(p);
            result = {result.calls + 1, ref, count, &from, nullptr, hold, dark, steam};
        };
        emit(a, c.owner.buffer == large_model ? &model : nullptr, storage, hooks);
        check_record(model, owner);
        check_record(slot.emitter, expected);
        check_record(slot.sentinel, links);
        const auto object = spawn.arguments[0];
        OA_CHECK(got.calls == 1);
        OA_CHECK(got.emitter == (object.buffer == large_emitter ? emitter : object.offset));
        OA_CHECK(got.count == spawn.arguments[1].offset);
        OA_CHECK(got.start == &a && spawn.arguments[2].buffer == c.point.buffer);
        OA_CHECK(got.ticks == spawn.arguments[3].offset);
        OA_CHECK(static_cast<int64_t>(got.dark) == spawn.arguments[4].offset);
        OA_CHECK(static_cast<int64_t>(got.steam) == spawn.arguments[5].offset);
    }
}

struct DrawEvent {
    int kind{};
    std::vector<int64_t> arguments{};
};

namespace gaf = oa::formats::gaf;
namespace view = oa::kingdoms::present::view;

struct Draw {
    std::vector<DrawEvent> events{};
    const ParticleVertex* vertices{};
    /// Where the hooks were told each point of a batch is, and how many
    /// events there were when they were told the first.
    std::vector<CellPoint> places{};
    size_t placed_after{};
    int depth{};
    gaf::Sequence sequence{};
    std::array<int64_t, 4> offsets{};

    ParticleDrawHooks hooks() {
        ParticleDrawHooks h{this};
        h.holder = [](void* p) -> oa_ref32 {
            auto& d = *static_cast<Draw*>(p);
            d.events.push_back({sprite_calls_holder, {}});
            return sprite_lock;
        };
        h.enter = [](void* p, oa_ref32 lock) -> oa_ref32 {
            auto& d = *static_cast<Draw*>(p);
            ++d.depth;
            d.events.push_back({sprite_calls_enter, {lock}});
            return sprite_device;
        };
        h.leave = [](void* p, oa_ref32 lock) {
            auto& d = *static_cast<Draw*>(p);
            --d.depth;
            d.events.push_back({sprite_calls_leave, {lock}});
        };
        h.mode = [](void* p, oa_ref32 device, uint32_t state, uint32_t value) {
            auto& d = *static_cast<Draw*>(p);
            OA_CHECK(d.depth == 1);
            d.events.push_back({batch_calls_mode, {device, state, value}});
        };
        h.submit = [](void* p,
                      oa_ref32 device,
                      uint32_t primitive,
                      std::span<const ParticleVertex> vertices) {
            auto& d = *static_cast<Draw*>(p);
            OA_CHECK(d.depth == 1);
            OA_CHECK(d.vertices == vertices.data());
            d.events.push_back(
                {batch_calls_submit,
                 {device, primitive, batch_vertices, static_cast<int64_t>(vertices.size())}}
            );
        };
        return h;
    }

    view::SpriteHooks sprites() {
        return {
            this,
            [](void* p, oa_ref32 slot) -> const gaf::Sequence& {
                auto& d = *static_cast<Draw*>(p);
                OA_CHECK(d.depth == 1);
                OA_CHECK(slot == sprite_seq);
                return d.sequence;
            },
            [](void* p,
               const gaf::Frame* frame,
               int32_t x,
               int32_t y,
               uint8_t blend,
               int32_t mode,
               uint32_t alpha) {
                auto& d = *static_cast<Draw*>(p);
                OA_CHECK(d.depth == 1);
                OA_CHECK(frame != nullptr);
                if (!frame)
                    return;
                const size_t index = static_cast<size_t>(frame - d.sequence.frames.data());
                d.events.push_back(
                    {sprite_calls_draw,
                     {d.offsets.at(index),
                      static_cast<uint32_t>(x),
                      static_cast<uint32_t>(y),
                      blend,
                      mode,
                      alpha}}
                );
            }
        };
    }

    template <class Call>
    void check(std::span<const Call> expected) const {
        OA_CHECK(depth == 0);
        OA_CHECK(events.size() == expected.size());
        for (size_t i = 0; i < std::min(expected.size(), events.size()); ++i) {
            const auto& got = events[i];
            const auto& want = expected[i];
            const int kind = want.called;
            OA_CHECK(got.kind == kind);
            OA_CHECK(got.arguments.size() == want.argument_count);
            if (got.arguments.size() == want.argument_count) {
                for (size_t j = 0; j < got.arguments.size(); ++j) {
                    const auto arg = want.arguments[j];
                    const auto value = arg.buffer < 0 || (kind == sprite_calls_draw &&
                                                          !std::is_same_v<Call, BatchCall>)
                                           ? arg.offset
                                           : arg.buffer;
                    OA_CHECK(got.arguments[j] == value);
                }
            }
        }
    }
};

template <class Node>
oa_ref32 node_link(int64_t offset, oa_ref32 first) {
    if constexpr (std::is_same_v<Node, ParticleNode<HailParticle>>)
        return first + static_cast<oa_ref32>(offset);
    else
        return first + static_cast<oa_ref32>(offset) / static_cast<uint32_t>(sizeof(Node));
}

template <class Node, class Case>
auto make_nodes(const Case& c, oa_ref32 first) {
    std::array<Node, 3> nodes{};
    const auto links = [first](const auto& pair) {
        return Node{node_link<Node>(pair[0].offset, first), node_link<Node>(pair[1].offset, first)};
    };
    nodes[0] = links(c.nodes_links);
    nodes[1] = links(c.nodes_red);
    nodes[2] = links(c.nodes_blue);
    return nodes;
}

oa::Rect32 camera(KingdomsGame& game, const auto& c) {
    game.view_x = c.game_view[0];
    game.view_y = c.game_view[1];
    return {c.game_clip[0], c.game_clip[1], c.game_clip[2], c.game_clip[3]};
}

template <class Particle, class Cases, class Calls, class Render>
void check_sprites(const Cases& cases, const Calls& calls, Render render) {
    for (const auto& c : cases) {
        using Node = ParticleNode<Particle>;
        constexpr oa_ref32 first = std::is_same_v<Particle, HailParticle> ? 0x1000 : 1;
        auto nodes = make_nodes<Node>(c, first);
        auto& red = nodes[1].particle;
        auto& blue = nodes[2].particle;
        KingdomsGame game{};
        if constexpr (std::is_same_v<Particle, FlameParticle>) {
            game.fx_flame = static_cast<oa_ref32>(c.game_flame.buffer);
            game.fx_blue_fire = static_cast<oa_ref32>(c.game_blue.buffer);
            game.fx_diesel_flame = static_cast<oa_ref32>(c.game_diesel.buffer);
            red = {
                point(c.nodes_red_pos),
                {},
                c.nodes_red_remaining,
                c.nodes_red_total,
                c.nodes_red_kind
            };
            blue = {
                point(c.nodes_blue_pos),
                {},
                c.nodes_blue_remaining,
                c.nodes_blue_total,
                c.nodes_blue_kind
            };
        } else if constexpr (std::is_same_v<Particle, CircleParticle>) {
            red.position = point(c.nodes_red_pos);
            red.sequence = static_cast<oa_ref32>(c.nodes_red_seq.buffer);
            red.life = c.nodes_red_remaining;
            red.total = c.nodes_red_total;
            blue.position = point(c.nodes_blue_pos);
            blue.sequence = static_cast<oa_ref32>(c.nodes_blue_seq.buffer);
            blue.life = c.nodes_blue_remaining;
            blue.total = c.nodes_blue_total;
        } else {
            const auto cursor = [](auto& particle) -> auto& {
                if constexpr (std::is_same_v<Particle, DamageFlame>)
                    return particle.cursor;
                else
                    return particle.animation;
            };
            red.position = point(c.nodes_red_pos);
            cursor(red).frame = c.nodes_red_frame;
            cursor(red).sequence = static_cast<oa_ref32>(c.nodes_red_seq.buffer);
            blue.position = point(c.nodes_blue_pos);
            cursor(blue).frame = c.nodes_blue_frame;
            cursor(blue).sequence = static_cast<oa_ref32>(c.nodes_blue_seq.buffer);
        }
        ParticleChain emitter{};
        emitter.sentinel = node_link<Node>(c.list_head.offset, first);
        Draw draw{};
        draw.sequence.frames.resize(c.seq_count);
        draw.offsets = {
            c.seq_frame0.offset, c.seq_frame1.offset, c.seq_frame2.offset, c.seq_frame3.offset
        };
        const ParticleView projection{game, camera(game, c), draw.sprites()};
        if constexpr (std::is_same_v<Particle, HailParticle>)
            render(emitter, ParticleRange<HailParticle>{first, nodes}, projection, draw.hooks());
        else
            render(emitter, nodes, projection, draw.hooks());
        draw.check(std::span(calls).subspan(c.first_call, c.call_count));
    }
}

void check_batch() {
    for (const auto& c : batch_cases) {
        auto nodes = make_nodes<sim::map::SprayNode>(c, 0);
        nodes[1].drop.x = c.nodes_red_pos[0];
        nodes[1].drop.y = c.nodes_red_pos[1];
        nodes[1].drop.z = c.nodes_red_pos[2];
        nodes[2].drop.x = c.nodes_blue_pos[0];
        nodes[2].drop.y = c.nodes_blue_pos[1];
        nodes[2].drop.z = c.nodes_blue_pos[2];
        std::memcpy(
            static_cast<void*>(&nodes[1].drop), c.nodes_red_point, sizeof(c.nodes_red_point)
        );
        std::memcpy(
            static_cast<void*>(&nodes[2].drop), c.nodes_blue_point, sizeof(c.nodes_blue_point)
        );
        const auto projected = after(nodes, c, batch_changes, batch_nodes);
        WakeStorage storage{};
        storage.slot.emitter.list.sentinel = node_link<sim::map::SprayNode>(c.list_head.offset, 0);
        storage.slot.sentinel = {nodes[0].next, nodes[0].prev};
        storage.slot.emitter.begin = static_cast<oa_ref32>(c.list_begin.buffer);
        fill_record(storage.vertices);
        const auto expected = after(storage.vertices, c, batch_changes, batch_vertices);
        Draw draw{};
        draw.vertices = storage.vertices.data();
        KingdomsGame game{};
        const ParticleView projection{game, camera(game, c), {}};
        auto hooks = draw.hooks();
        hooks.places = {&draw, [](void* p, const CellPoint& place) {
                            auto& d = *static_cast<Draw*>(p);
                            if (d.places.empty())
                                d.placed_after = d.events.size();
                            d.places.push_back(place);
                        }};
        render_submit_point_batch(storage, nodes, projection, hooks);
        const auto calls = std::span(batch_calls).subspan(c.first_call, c.call_count);
        draw.check(calls);
        check_record(storage.vertices, expected);
        check_record(nodes, projected);
        // A place for each point the program submitted, told before the
        // batch is drawn: the place of the drop the program projected to that
        // vertex, in the order of the list.
        int64_t submitted = 0;
        for (const auto& call : calls)
            if (call.called == batch_calls_submit)
                submitted = call.arguments[3].offset;
        OA_CHECK(static_cast<int64_t>(draw.places.size()) == submitted);
        if (submitted)
            OA_CHECK(draw.placed_after == 2 && draw.events.at(2).kind == batch_calls_mode);
        size_t told = 0;
        const auto end = storage.slot.emitter.list.sentinel;
        for (auto i = storage.slot.sentinel.next; i != end; i = nodes[i].next) {
            const auto& drop = nodes[i].drop;
            if (told == draw.places.size())
                break;
            const auto& vertex = storage.vertices[told];
            if (vertex.x != static_cast<float>(drop.screen_x) ||
                vertex.y != static_cast<float>(drop.screen_y))
                continue;
            const auto& place = draw.places[told++];
            OA_CHECK(place.x == drop.x && place.y == drop.y && place.z == drop.z);
        }
        OA_CHECK(told == draw.places.size());
    }
}

// clang-format off
enum PieceFxBuffer : int8_t { piece_fx_script, piece_fx_model, piece_fx_unit, piece_fx_points, piece_fx_game };

struct PieceFxCase {
    const char* name{};
    oa::test::Ref machine{};
    uint32_t index{};
    int32_t code{};
    oa::test::Ref script_object{};
    oa::test::Ref model_actor{};
    int32_t model_origin[3]{};
    oa::test::Ref model_ends{};
    int32_t unit_position[3]{};
    int32_t points_positions[6]{};
    uint8_t game_viewer{};
    uint32_t game_purple{};
    uint32_t game_pillar{};
    uint8_t game_sea{};
    oa::test::Ref world{};
    /// Index into piece_fx_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PieceFxCalled : uint8_t { piece_fx_calls_visible, piece_fx_calls_rotate, piece_fx_calls_flame, piece_fx_calls_wake, piece_fx_calls_smoke, piece_fx_calls_dark, piece_fx_calls_bubbles, piece_fx_calls_damage, piece_fx_calls_picture, piece_fx_calls_steam };
using PieceFxCall = oa::test::Call<PieceFxCalled, 5>;

inline const auto& piece_fx_cases = reference_file.cases<PieceFxCase, 22>("piece_fx");
inline const auto& piece_fx_calls = reference_file.calls<PieceFxCalled, 5, 56>("piece_fx");

// clang-format on

// Point arguments in submission order.
constexpr KingdomsPoint piece_points[] = {
    {-723, -434, -217},
    {-842, 243, 646},
    {-2147483609, -434, 2147483315},
    {2147483568, 243, -2147483118},
    {-723, -434, 2147483315},
    {-842, 243, -2147483118},
    {-2147483609, -434, -217},
    {2147483568, 243, 646},
    {-842, 243, -2147483118},
    {-723, -434, 2147483315},
    {2147483568, 243, -2147483118},
    {-2147483609, -434, 2147483315},
    {-749, -113, 2147483614},
    {-2147483635, -113, 82},
    {-749, -113, 2147483614},
    {-749, 14286848, 2147483614},
    {-2147483635, -113, 2147483614},
    {-749, -113, 82},
    {-2147483635, -113, 2147483614},
    {-749, -113, 2147483614},
    {-2147483635, -113, 82},
    {-749, -113, 2147483614},
};

struct PieceTrace {
    const PieceFxCase& input;
    const KingdomsGame& game;
    const KingdomsUnit& unit;
    KingdomsModelObject& model;
    KingdomsModelPiece piece{};
    KingdomsPoint ends[2]{};
    uint32_t calls{};
    std::size_t next_point{};

    const PieceFxCall& call(PieceFxCalled kind) {
        OA_CHECK(calls < input.call_count);
        const auto& actual =
            piece_fx_calls[input.first_call + (calls < input.call_count ? calls : 0)];
        ++calls;
        OA_CHECK(actual.called == kind);
        return actual;
    }

    void check(const KingdomsPoint& point) {
        OA_CHECK(next_point < std::size(piece_points));
        if (next_point < std::size(piece_points))
            OA_CHECK(std::memcmp(&point, &piece_points[next_point], sizeof point) == 0);
        ++next_point;
    }

    void puff(PieceFxCalled kind, const KingdomsPoint& point, KingdomsModelObject& owner) {
        OA_CHECK(call(kind).arguments[1].buffer == piece_fx_model && &owner == &model);
        check(point);
    }
};

PieceTrace& piece_trace(void* context) {
    return *static_cast<PieceTrace*>(context);
}

void check_piece_effects() {
    auto world = std::make_unique<KingdomsGame>();
    KingdomsUnit unit{};
    KingdomsModelObject model{};
    std::size_t cursor = 0;
    for (const auto& input : piece_fx_cases) {
        world->periodic_seat = input.game_viewer;
        world->sea_level = input.game_sea;
        world->fx_purpledeath_b = input.game_purple;
        world->fx_pillar = input.game_pillar;
        unit.pos_x = input.unit_position[0];
        unit.pos_y = input.unit_position[1];
        unit.pos_z = input.unit_position[2];
        PieceTrace trace{input, *world, unit, model};
        trace.next_point = cursor;
        std::memcpy(static_cast<void*>(trace.ends), input.points_positions, sizeof trace.ends);
        PieceEffectHooks hooks{};
        hooks.context = &trace;
        hooks.visible = [](void* c, const KingdomsPlayer& seat, const KingdomsUnit& actor) {
            auto& test = piece_trace(c);
            const auto& call = test.call(piece_fx_calls_visible);
            const auto* base = reinterpret_cast<const uint8_t*>(&test.game);
            OA_CHECK(reinterpret_cast<const uint8_t*>(&seat) == base + call.arguments[0].offset);
            OA_CHECK(call.arguments[1].buffer == piece_fx_unit && &actor == &test.unit);
            return static_cast<int32_t>(call.result.offset);
        };
        hooks.transform =
            [](void* c, const KingdomsUnit& actor, uint32_t index) -> const KingdomsModelPiece& {
            auto& test = piece_trace(c);
            const auto& call = test.call(piece_fx_calls_rotate);
            OA_CHECK(call.arguments[0].buffer == piece_fx_unit && &actor == &test.unit);
            OA_CHECK(test.input.index == index);
            const auto& origin = test.input.model_origin;
            test.piece.centre = {origin[0], origin[1], origin[2]};
            test.piece.vertices = piece_fx_points;
            return test.piece;
        };
        hooks.vertices = [](void* c, oa_ref32 ref) -> const KingdomsPoint* {
            OA_CHECK(ref == piece_fx_points);
            return piece_trace(c).ends;
        };
        hooks.flame = [](void* c,
                         const KingdomsPoint& a,
                         const KingdomsPoint& b,
                         int32_t count,
                         int32_t travel,
                         int32_t layer) {
            auto& test = piece_trace(c);
            const auto& call = test.call(piece_fx_calls_flame);
            test.check(a);
            test.check(b);
            OA_CHECK(
                call.arguments[2].offset == count && call.arguments[3].offset == travel &&
                call.arguments[4].offset == layer
            );
        };
        hooks.wake = [](void* c,
                        const KingdomsPoint& a,
                        const KingdomsPoint& b,
                        int32_t life,
                        KingdomsModelObject& owner) {
            auto& test = piece_trace(c);
            const auto& call = test.call(piece_fx_calls_wake);
            test.check(a);
            test.check(b);
            OA_CHECK(
                call.arguments[2].offset == life && call.arguments[3].buffer == piece_fx_model &&
                &owner == &test.model
            );
        };
        hooks.bubbles = [](void* c,
                           const KingdomsPoint& a,
                           const KingdomsPoint& b,
                           int32_t life,
                           int32_t layer) {
            auto& test = piece_trace(c);
            const auto& call = test.call(piece_fx_calls_bubbles);
            test.check(a);
            test.check(b);
            OA_CHECK(call.arguments[2].offset == life && call.arguments[3].offset == layer);
        };
        hooks.smoke = [](void* c, const KingdomsPoint& p, KingdomsModelObject& owner) {
            piece_trace(c).puff(piece_fx_calls_smoke, p, owner);
        };
        hooks.dark = [](void* c, const KingdomsPoint& p, KingdomsModelObject& owner) {
            piece_trace(c).puff(piece_fx_calls_dark, p, owner);
        };
        hooks.steam = [](void* c, const KingdomsPoint& p, KingdomsModelObject& owner) {
            piece_trace(c).puff(piece_fx_calls_steam, p, owner);
        };
        hooks.damage =
            [](void* c, const KingdomsPoint& p, int32_t kind, KingdomsModelObject& owner) {
                auto& test = piece_trace(c);
                const auto& call = test.call(piece_fx_calls_damage);
                test.check(p);
                OA_CHECK(
                    call.arguments[1].offset == kind &&
                    call.arguments[2].buffer == piece_fx_model && &owner == &test.model
                );
            };
        hooks.picture = [](void* c, const KingdomsPoint& p, oa_ref32 ref) {
            auto& test = piece_trace(c);
            const auto& call = test.call(piece_fx_calls_picture);
            test.check(p);
            OA_CHECK(call.arguments[1].offset == ref);
        };
        render_emit_piece_fx(*world, unit, model, input.index, input.code, hooks);
        OA_CHECK(trace.calls == input.call_count);
        cursor = trace.next_point;
    }
    OA_CHECK(cursor == std::size(piece_points));
}

} // namespace

int main() {
    check_flame_launch();
    for (const auto& row : flame_reap_cases)
        check_flame_walk(row, flame_reap_changes);
    for (const auto& row : flame_release_cases)
        check_flame_walk(row, flame_release_changes);
    check_piece_effects();
    check_lightning();
    check_bubbles();
    check_damage_flames();
    check_wakes();
    check_smoke(large_cases, large_calls, large_changes, render_construct_particle_emitter);
    check_smoke(dark_cases, dark_calls, dark_changes, render_emit_dark_smoke);
    check_smoke(vapour_cases, vapour_calls, vapour_changes, render_emit_steam);
    check_sprites<DamageFlame>(sprite_cases, sprite_calls, render_draw_sprite_list);
    check_sprites<FlameParticle>(fire_cases, fire_calls, render_draw_flame_frames);
    check_sprites<HailParticle>(hail_cases, hail_calls, render_draw_list_frames);
    check_sprites<CircleParticle>(circle_cases, circle_calls, render_draw_sequence_frames);
    check_batch();
    return oa::test::check_exit_status();
}
