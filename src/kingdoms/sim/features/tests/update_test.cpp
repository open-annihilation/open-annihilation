// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Tick order, movement, decay, picture cursors and smoke locations.
#include "oa/kingdoms/sim/features/update.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <span>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::features;
using namespace oa::kingdoms::sim::script::calls;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/features/tests/cases/update_test.txt"
};

enum FeatureTickBuffer : int8_t {
    feature_tick_game,
    feature_tick_defs,
    feature_tick_plots,
    feature_tick_anim,
    feature_tick_seq,
    feature_tick_frame,
    feature_tick_model,
    feature_tick_pieces,
    feature_tick_effect,
    feature_tick_table,
    feature_tick_stream,
    feature_tick_stock
};

struct FeatureTickCase {
    const char* name{};
    oa::test::Ref game_pool{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_free{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint32_t game_count{};
    int32_t game_gravity{};
    oa::test::Ref game_defs{};
    uint8_t game_water{};
    oa::test::Ref game_plots{};
    uint32_t game_tick{};
    uint32_t defs_size{};
    uint16_t defs_main[2]{};
    uint8_t defs_repeat{};
    oa::test::Ref defs_main_seq{};
    uint16_t defs_shadow[2]{};
    oa::test::Ref defs_shadow_seq{};
    oa::test::Ref defs_front{};
    oa::test::Ref defs_back{};
    uint32_t defs_effect{};
    uint16_t defs_dead{};
    uint16_t defs_burnt{};
    uint32_t defs_flags{};
    uint32_t defs_second{};
    uint8_t plots_high{};
    uint8_t plots_low{};
    uint16_t plots_anchor{};
    uint16_t plots_mark{};
    uint8_t plots_height{};
    int16_t anim_next{};
    int16_t anim_prev{};
    oa::test::Ref anim_model{};
    int32_t anim_pos[3]{};
    int32_t anim_velocity[3]{};
    uint8_t anim_state{};
    uint8_t anim_phase{};
    /// Bit pattern.
    uint32_t anim_scale{};
    /// Bit pattern.
    uint32_t anim_step{};
    oa::test::Ref anim_effect{};
    uint32_t anim_life{};
    uint32_t anim_sink{};
    uint8_t anim_timer{};
    uint16_t anim_front[2]{};
    oa::test::Ref anim_front_seq{};
    uint16_t anim_back[2]{};
    oa::test::Ref anim_back_seq{};
    uint8_t anim_allow{};
    int16_t anim_last{};
    int16_t anim_prior{};
    uint16_t anim_other{};
    uint16_t seq_count{};
    oa::test::Ref seq_image{};
    uint16_t seq_duration{};
    oa::test::Ref seq_next{};
    uint16_t seq_later{};
    uint16_t frame_size[2]{};
    int16_t frame_offset[2]{};
    int32_t model_count{};
    uint32_t model_valid{};
    uint32_t model_refresh{};
    oa::test::Ref model_effect{};
    oa::test::Ref model_pieces{};
    uint16_t model_first{};
    uint16_t model_second{};
    int32_t pieces_height{};
    oa::test::Ref effect_table{};
    uint32_t effect_live{};
    uint32_t effect_capacity{};
    uint32_t stream_seed{};
    oa::test::Ref match{};
    /// Index into feature_tick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into feature_tick_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FeatureTickCalled : uint8_t {
    feature_tick_calls_stamp,
    feature_tick_calls_release,
    feature_tick_calls_ignite,
    feature_tick_calls_advance,
    feature_tick_calls_thread,
    feature_tick_calls_reserve,
    feature_tick_calls_smoke
};

inline const auto& feature_tick_cases = reference_file.cases<FeatureTickCase, 36>("feature_tick");
inline const auto& feature_tick_changes = reference_file.changes<300>("feature_tick");
inline const auto& feature_tick_calls =
    reference_file.calls<FeatureTickCalled, 2, 13>("feature_tick");

enum FeatureFlameBuffer : int8_t {
    feature_flame_game,
    feature_flame_defs,
    feature_flame_plots,
    feature_flame_anim,
    feature_flame_seq,
    feature_flame_frame,
    feature_flame_model,
    feature_flame_pieces,
    feature_flame_effect,
    feature_flame_table,
    feature_flame_stream,
    feature_flame_stock
};

struct FeatureFlameCase {
    const char* name{};
    oa::test::Ref game_pool{};
    int32_t game_active{};
    int32_t game_settled{};
    int32_t game_free{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint32_t game_count{};
    int32_t game_gravity{};
    oa::test::Ref game_defs{};
    uint8_t game_water{};
    oa::test::Ref game_plots{};
    uint32_t game_tick{};
    uint32_t defs_size{};
    uint16_t defs_main[2]{};
    uint8_t defs_repeat{};
    oa::test::Ref defs_main_seq{};
    uint16_t defs_shadow[2]{};
    oa::test::Ref defs_shadow_seq{};
    oa::test::Ref defs_front{};
    oa::test::Ref defs_back{};
    uint32_t defs_effect{};
    uint16_t defs_dead{};
    uint16_t defs_burnt{};
    uint32_t defs_flags{};
    uint32_t defs_second{};
    uint8_t plots_high{};
    uint8_t plots_low{};
    uint16_t plots_anchor{};
    uint16_t plots_mark{};
    uint8_t plots_height{};
    uint16_t plots_east{};
    uint16_t plots_east_mark{};
    int16_t anim_next{};
    int16_t anim_prev{};
    uint8_t anim_state{};
    uint8_t anim_phase{};
    /// Bit pattern.
    uint32_t anim_scale{};
    /// Bit pattern.
    uint32_t anim_step{};
    oa::test::Ref anim_effect{};
    uint32_t anim_life{};
    uint32_t anim_sink{};
    uint8_t anim_timer{};
    uint16_t anim_front[2]{};
    oa::test::Ref anim_front_seq{};
    uint16_t anim_back[2]{};
    oa::test::Ref anim_back_seq{};
    uint8_t anim_allow{};
    int16_t anim_last{};
    int16_t anim_prior{};
    uint16_t anim_other{};
    uint16_t anim_frame4[2]{};
    oa::test::Ref anim_sequence4{};
    uint16_t anim_frame16[2]{};
    oa::test::Ref anim_sequence16{};
    int16_t anim_column{};
    int16_t anim_row{};
    uint16_t seq_count{};
    oa::test::Ref seq_image{};
    uint16_t seq_duration{};
    oa::test::Ref seq_next{};
    uint16_t seq_later{};
    uint16_t frame_size[2]{};
    int16_t frame_offset[2]{};
    int32_t model_count{};
    uint32_t model_valid{};
    uint32_t model_refresh{};
    oa::test::Ref model_effect{};
    oa::test::Ref model_pieces{};
    uint16_t model_first{};
    uint16_t model_second{};
    int32_t pieces_height{};
    oa::test::Ref effect_table{};
    uint32_t effect_live{};
    uint32_t effect_capacity{};
    uint32_t stream_seed{};
    oa::test::Ref match{};
    oa::test::Ref unused{};
    /// Index into feature_flame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into feature_flame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FeatureFlameCalled : uint8_t {
    feature_flame_calls_stamp,
    feature_flame_calls_release,
    feature_flame_calls_ignite,
    feature_flame_calls_advance,
    feature_flame_calls_thread,
    feature_flame_calls_reserve,
    feature_flame_calls_smoke
};

inline const auto& feature_flame_cases =
    reference_file.cases<FeatureFlameCase, 20>("feature_flame");
inline const auto& feature_flame_changes = reference_file.changes<142>("feature_flame");
inline const auto& feature_flame_calls =
    reference_file.calls<FeatureFlameCalled, 6, 25>("feature_flame");

/// The model stores its inline pieces after the header.
struct Model {
    PieceMachine machine{};
    std::array<ScriptPiece, 2> parts{};
};

static_assert(offsetof(Model, parts) == sizeof(PieceMachine));

/// The non-null picture, model and effect references have distinct offsets.
template <class Ref>
oa_ref32 handle(Ref ref) {
    return static_cast<oa_ref32>(ref.offset);
}

template <class Ref>
KingdomsFeatureCursor cursor(const uint16_t (&timer)[2], Ref ref) {
    KingdomsFeatureCursor result{};
    result.frame = timer[0];
    result.remaining = timer[1];
    result.sequence = handle(ref);
    return result;
}

struct State {
    KingdomsGame game{};
    std::array<KingdomsFeature, 2> defs{};
    std::array<map::MapPlot, 4> plots{};
    std::array<FeatureAnimation, 2> anims{};
    Model model{};
    ScriptPiece root{};
    uint32_t seed{};

    template <class Case>
    void fill(const Case& c) {
        game.feature_index = c.game_active;
        game.feature_slot = c.game_settled;
        game.feature_extra = static_cast<uint32_t>(c.game_free);
        game.map_tiles_x = static_cast<int32_t>(c.game_width);
        game.map_tiles_y = static_cast<int32_t>(c.game_height);
        game.feature_def_count = static_cast<int32_t>(c.game_count);
        game.gravity = c.game_gravity;
        game.sea_level = c.game_water;
        game.sim_tick = c.game_tick;
        auto& def = defs[0];
        def.footprint_x = static_cast<uint16_t>(c.defs_size);
        def.footprint_z = static_cast<uint16_t>(c.defs_size >> 16);
        def.animation_cursor = cursor(c.defs_main, c.defs_main_seq);
        def.animation_cursor.repeat = c.defs_repeat;
        def.shadow_cursor = cursor(c.defs_shadow, c.defs_shadow_seq);
        def.seq_name_front_flame = handle(c.defs_front);
        def.seq_name_back_flame = handle(c.defs_back);
        def.burn_weapon = c.defs_effect;
        def.dead_feature = c.defs_dead;
        def.burnt_feature = c.defs_burnt;
        def.flags = c.defs_flags;
        defs[1].flags = c.defs_second;
        plots[0].high_height = c.plots_high;
        plots[0].low_height = c.plots_low;
        plots[0].feature = c.plots_anchor;
        plots[0].marks = c.plots_mark;
        plots[3].height = c.plots_height;
        auto& anim = anims[0];
        anim.next = c.anim_next;
        anim.prev = c.anim_prev;
        if constexpr (requires { c.anim_model; }) {
            anim.model = handle(c.anim_model);
            anim.pos_x = c.anim_pos[0];
            anim.pos_y = c.anim_pos[1];
            anim.pos_z = c.anim_pos[2];
            anim.velocity_x = c.anim_velocity[0];
            anim.velocity_y = c.anim_velocity[1];
            anim.velocity_z = c.anim_velocity[2];
        } else {
            anim.cell_x = c.anim_column;
            anim.cell_z = c.anim_row;
            plots[1].feature = c.plots_east;
            plots[1].marks = c.plots_east_mark;
            auto storage = std::as_writable_bytes(std::span{&anim, 1});
            const auto main_cursor = cursor(c.anim_frame4, c.anim_sequence4);
            const auto shadow_cursor = cursor(c.anim_frame16, c.anim_sequence16);
            std::memcpy(
                storage.data() + offsetof(FeatureAnimation, model), &main_cursor, sizeof main_cursor
            );
            std::memcpy(
                storage.data() + offsetof(FeatureAnimation, pos_z),
                &shadow_cursor,
                sizeof shadow_cursor
            );
        }
        anim.state = c.anim_state;
        anim.phase = c.anim_phase;
        anim.scale = std::bit_cast<float>(c.anim_scale);
        anim.scale_step = std::bit_cast<float>(c.anim_step);
        anim.effect = handle(c.anim_effect);
        anim.decompose_time = c.anim_life;
        anim.sink_ticks = c.anim_sink;
        anim.burn_timer = c.anim_timer;
        anim.front_flame = cursor(c.anim_front, c.anim_front_seq);
        anim.back_flame = cursor(c.anim_back, c.anim_back_seq);
        anim.allow = c.anim_allow;
        anims[1].next = c.anim_last;
        anims[1].prev = c.anim_prior;
        anims[1].definition = c.anim_other;
        model.machine.piece_count = c.model_count;
        model.machine.draw_count = c.model_valid;
        model.machine.transform_dirty = c.model_refresh;
        model.parts[0].transform_stamp = c.model_first;
        model.parts[1].transform_stamp = c.model_second;
        root.offset.y = c.pieces_height;
        seed = c.stream_seed;
    }

    template <class Change>
    void apply(Change row) {
        auto patch = [&](auto& record, uint32_t base = 0) {
            auto bytes = std::as_writable_bytes(std::span{&record, 1});
            auto i = row.offset - base;
            OA_CHECK(i < bytes.size());
            if (i < bytes.size())
                bytes[i] = static_cast<std::byte>(row.value);
        };
        switch (row.buffer) {
        case feature_tick_game:
            patch(game);
            break;
        case feature_tick_defs:
            patch(defs);
            break;
        case feature_tick_plots:
            patch(plots);
            break;
        case feature_tick_anim:
            patch(anims);
            break;
        case feature_tick_model:
            patch(model, 2);
            break;
        case feature_tick_pieces:
            patch(root);
            break;
        case feature_tick_stream:
            patch(seed, 20);
            break;
        default:
            OA_CHECK(false);
            break;
        }
    }
};

/// Match and effect services for one tick.
template <class Call>
struct Fixture {
    State state{};
    oa::formats::gaf::Sequence sequence{};
    uint32_t simulation_seed{};
    FeatureObjects objects{state.game, state.plots, state.defs, state.anims};
    FeatureEvents events{objects, simulation_seed};
    FeatureUpdate update{events, state.defs};
    oa_ref32 model_effect{};
    std::span<const Call> calls;
    uint32_t expected_seed{};
    oa_ref32 allocated{};
    map::CellPoint smoke_point{};

    void observe(uint8_t kind, std::initializer_list<int64_t> args) {
        // The random stream is explicit. Check it at the first operation
        // following the two random draws.
        if (!calls.empty() &&
            static_cast<uint8_t>(calls.front().called) == feature_tick_calls_thread) {
            OA_CHECK(
                calls.size() >= 2 &&
                static_cast<uint8_t>(calls[1].called) == feature_tick_calls_thread
            );
            if (calls.size() < 2)
                return;
            calls = calls.subspan(2);
            OA_CHECK(state.seed == expected_seed);
        }
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return;
        const auto& call = calls.front();
        OA_CHECK(call.called == kind);
        OA_CHECK(args.size() == call.argument_count);
        std::size_t i = 0;
        if (args.size() == call.argument_count)
            for (auto value : args) {
                OA_CHECK(call.arguments[i].offset == value);
                ++i;
            }
        calls = calls.subspan(1);
    }

    template <class Case>
    Fixture(const Case& c, std::span<const Call> expected)
        : model_effect(handle(c.model_effect)),
          calls(expected.subspan(c.first_call, c.call_count)) {
        state.fill(c);
        sequence.frames.resize(c.seq_count);
        for (auto& frame : sequence.frames) {
            frame.width = c.frame_size[0];
            frame.height = c.frame_size[1];
            frame.origin_x = c.frame_offset[0];
            frame.origin_y = c.frame_offset[1];
        }
        sequence.frames[0].duration = c.seq_duration;
        sequence.frames[1].duration = c.seq_later;
        objects.hooks.context = this;
        objects.hooks.stamp = [](void* p, uint32_t cell, uint32_t size) {
            static_cast<Fixture*>(p)->observe(feature_tick_calls_stamp, {cell, size});
        };
        objects.hooks.release_model = [](void* p, oa_ref32 model) {
            static_cast<Fixture*>(p)->observe(feature_tick_calls_release, {model});
        };
        events.context = this;
        events.ignite = [](void* p, oa_ref32 effect, const map::CellPoint& point) {
            static_cast<Fixture*>(p)->observe(feature_tick_calls_ignite, {effect, 0});
            OA_CHECK(point.x == 1048576 && point.y == -65536 && point.z == 1048576);
        };
        update.context = this;
        update.scan.context = this;
        update.scan.random_state = &state.seed;
        update.scan.voices = [](void* p, oa_ref32 mixer) -> int32_t {
            static_cast<Fixture*>(p)->observe(feature_tick_calls_advance, {mixer});
            return 0;
        };
        update.model = [](void* p, oa_ref32 model) {
            auto& f = *static_cast<Fixture*>(p);
            OA_CHECK(model == 2);
            return FeatureModelState{
                &f.state.model.machine, &f.state.root, f.state.model.parts, f.model_effect
            };
        };
        update.advance = [](void* p, oa_ref32 effect) {
            static_cast<Fixture*>(p)->observe(feature_tick_calls_advance, {effect});
        };
        events.sequence = [](void* p, oa_ref32 id) -> const oa::formats::gaf::Sequence* {
            OA_CHECK(id == 1);
            return &static_cast<Fixture*>(p)->sequence;
        };
        update.create_effect = [](void* p, uint32_t capacity) -> oa_ref32 {
            OA_CHECK(capacity == 10);
            auto& f = *static_cast<Fixture*>(p);
            f.observe(feature_tick_calls_reserve, {20});
            return f.allocated;
        };
        update.smoke = [](void* p,
                          oa_ref32 effect,
                          int32_t count,
                          const map::CellPoint& point,
                          int32_t a,
                          int32_t b,
                          int32_t d) {
            auto& f = *static_cast<Fixture*>(p);
            f.observe(feature_tick_calls_smoke, {effect, count, 0, a, b, d});
            OA_CHECK(
                point.x == f.smoke_point.x && point.y == f.smoke_point.y &&
                point.z == f.smoke_point.z
            );
        };
    }
};

template <class Cases, class Changes, class Call, std::size_t N>
void check(
    const Cases& cases,
    const Changes& changes,
    const Call (&calls)[N],
    std::span<const map::CellPoint> smoke_points = {}
) {
    for (const auto& c : cases) {
        auto f = std::make_unique<Fixture<Call>>(c, calls);
        auto expected = std::make_unique<State>();
        std::memcpy(expected.get(), &f->state, sizeof(State));
        for (uint32_t i = 0; i < c.change_count; ++i)
            expected->apply(changes[c.first_change + i]);
        // Use the same compact handle for a newly returned object as for
        // objects present at the beginning of a tick.
        for (const auto& call : f->calls) {
            if (static_cast<uint8_t>(call.called) == feature_tick_calls_smoke) {
                OA_CHECK(!smoke_points.empty());
                if (!smoke_points.empty()) {
                    f->smoke_point = smoke_points.front();
                    smoke_points = smoke_points.subspan(1);
                }
            }
            if (static_cast<uint8_t>(call.called) == feature_tick_calls_reserve) {
                f->allocated = handle(call.result);
                OA_CHECK((expected->anims[0].effect != 0) == (f->allocated != 0));
                expected->anims[0].effect = f->allocated;
            }
        }
        f->expected_seed = expected->seed;
        net_tick_map_features(f->update);
        OA_CHECK(f->calls.empty());
        OA_CHECK(std::memcmp(expected.get(), &f->state, sizeof(State)) == 0);
    }
    OA_CHECK(smoke_points.empty());
}
} // namespace

int main() {
    check(feature_tick_cases, feature_tick_changes, feature_tick_calls);
    // Coordinates passed by address, in smoke emission order.
    constexpr map::CellPoint smoke_points[] = {
        {2818048, -5308416, 1048576},
        {3735552, -2818048, 1048576},
        {2883584, -6356992, 1048576},
        {4194304, -5701632, 1048576},
        {5439488, -5439488, 1048576},
    };
    check(feature_flame_cases, feature_flame_changes, feature_flame_calls, smoke_points);
    return oa::test::check_exit_status();
}
