// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/feature.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstring>
#include <memory>
#include <optional>
#include <type_traits>

namespace {
using namespace oa::kingdoms;
using oa::formats::gaf::Frame;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/model/tests/cases/feature_test.txt"
};

enum DrawMapFeatureBuffer : int8_t {
    draw_map_feature_game,
    draw_map_feature_options,
    draw_map_feature_graphics,
    draw_map_feature_plots,
    draw_map_feature_type,
    draw_map_feature_anim,
    draw_map_feature_device,
    draw_map_feature_table
};

struct DrawMapFeatureCase {
    const char* name{};
    oa::test::Ref origin{};
    int32_t x{};
    int32_t z{};
    int32_t game_vx{};
    int32_t game_vy{};
    oa::test::Ref game_types{};
    uint32_t game_width{};
    oa::test::Ref game_anim{};
    oa::test::Ref options_graphics{};
    uint8_t graphics_shadows{};
    uint8_t plots_h0{};
    uint8_t plots_h1{};
    uint8_t plots_h2{};
    uint8_t plots_h3{};
    uint8_t plots_bits{};
    int16_t type_width{};
    int16_t type_depth{};
    uint32_t type_body{};
    uint32_t type_shade{};
    uint32_t type_bits{};
    uint8_t anim_shadow{};
    uint32_t anim_front{};
    uint32_t anim_back{};
    oa::test::Ref device_methods{};
    uint32_t table_state{};
    oa::test::Ref match{};
    oa::test::Ref settings{};
    /// Index into draw_map_feature_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DrawMapFeatureCalled : uint8_t {
    draw_map_feature_calls_manager,
    draw_map_feature_calls_acquire,
    draw_map_feature_calls_release,
    draw_map_feature_calls_current,
    draw_map_feature_calls_first,
    draw_map_feature_calls_draw,
    draw_map_feature_calls_state
};

using DrawMapFeatureCall = oa::test::Call<DrawMapFeatureCalled, 6>;

inline const auto& draw_map_feature_cases =
    reference_file.cases<DrawMapFeatureCase, 20>("draw_map_feature");
inline const auto& draw_map_feature_calls =
    reference_file.calls<DrawMapFeatureCalled, 6, 179>("draw_map_feature");

enum FeatureSmokeBuffer : int8_t {
    feature_smoke_game,
    feature_smoke_options,
    feature_smoke_graphics,
    feature_smoke_plots,
    feature_smoke_type,
    feature_smoke_anim,
    feature_smoke_device,
    feature_smoke_table,
    feature_smoke_emitter,
    feature_smoke_ops
};

struct FeatureSmokeCase {
    const char* name{};
    oa::test::Ref origin{};
    int32_t x{};
    int32_t z{};
    int32_t game_vx{};
    int32_t game_vy{};
    oa::test::Ref game_types{};
    uint32_t game_width{};
    oa::test::Ref game_anim{};
    oa::test::Ref options_graphics{};
    uint8_t graphics_shadows{};
    uint8_t plots_h0{};
    uint8_t plots_h1{};
    uint8_t plots_h2{};
    uint8_t plots_h3{};
    uint8_t plots_bits{};
    int16_t type_width{};
    int16_t type_depth{};
    uint32_t type_body{};
    uint32_t type_shade{};
    uint32_t type_bits{};
    uint8_t anim_shadow{};
    uint32_t anim_front{};
    uint32_t anim_back{};
    oa::test::Ref anim_effect{};
    oa::test::Ref device_methods{};
    uint32_t table_state{};
    oa::test::Ref emitter_methods{};
    uint32_t ops_paint{};
    oa::test::Ref match{};
    oa::test::Ref settings{};
    /// Index into feature_smoke_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FeatureSmokeCalled : uint8_t {
    feature_smoke_calls_manager,
    feature_smoke_calls_acquire,
    feature_smoke_calls_release,
    feature_smoke_calls_current,
    feature_smoke_calls_first,
    feature_smoke_calls_draw,
    feature_smoke_calls_state,
    feature_smoke_calls_effect
};

using FeatureSmokeCall = oa::test::Call<FeatureSmokeCalled, 6>;

inline const auto& feature_smoke_cases = reference_file.cases<FeatureSmokeCase, 2>("feature_smoke");
inline const auto& feature_smoke_calls =
    reference_file.calls<FeatureSmokeCalled, 6, 32>("feature_smoke");

template <class Call>
struct PictureTrace {
    size_t index{};
    const size_t stop{};
    const Call* calls{};
    std::array<Frame, 203> frames{};
    const KingdomsGame* game{};
    std::optional<sim::map::CellPoint> placed{};        ///< the next picture's map place
    decltype(present::model::FeatureDraw::draw) draw{}; ///< checks a picture
    const Frame* shade{};                               ///< the shadow's picture
    oa_ref32 shadow_name{};
    int32_t elevation{};
    bool upright{};

    const auto& take(uint8_t which) {
        OA_CHECK(index < stop);
        const auto& call = calls[index++];
        OA_CHECK(call.called == which);
        return call;
    }

    static PictureTrace& get(void* p) { return *static_cast<PictureTrace*>(p); }
};

enum FeatureModelBuffer : int8_t {
    feature_model_game,
    feature_model_options,
    feature_model_graphics,
    feature_model_plots,
    feature_model_type,
    feature_model_anim,
    feature_model_device,
    feature_model_table,
    feature_model_actor,
    feature_model_kind,
    feature_model_mesh
};

struct FeatureModelCase {
    const char* name{};
    oa::test::Ref origin{};
    int32_t x{};
    int32_t z{};
    int32_t game_vx{};
    int32_t game_vy{};
    oa::test::Ref game_types{};
    uint32_t game_width{};
    oa::test::Ref game_anim{};
    oa::test::Ref game_unit{};
    oa::test::Ref options_graphics{};
    uint8_t graphics_shadows{};
    uint8_t plots_h0{};
    uint8_t plots_h1{};
    uint8_t plots_h2{};
    uint8_t plots_h3{};
    uint8_t plots_bits{};
    int16_t type_width{};
    int16_t type_depth{};
    uint32_t type_body{};
    uint32_t type_shade{};
    uint32_t type_bits{};
    uint32_t type_rock{};
    uint32_t type_ice{};
    uint8_t anim_shadow{};
    uint32_t anim_front{};
    uint32_t anim_back{};
    oa::test::Ref anim_mesh{};
    int32_t anim_px{};
    int32_t anim_py{};
    int32_t anim_pz{};
    uint16_t anim_rx{};
    uint16_t anim_ry{};
    uint16_t anim_rz{};
    uint8_t anim_mode{};
    uint8_t anim_blend{};
    uint32_t anim_scale{};
    uint32_t anim_sink{};
    oa::test::Ref device_methods{};
    uint32_t table_state{};
    oa::test::Ref actor_kind{};
    uint32_t actor_flags{};
    uint32_t kind_traits{};
    oa::test::Ref match{};
    oa::test::Ref settings{};
    /// Index into feature_model_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into feature_model_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FeatureModelCalled : uint8_t {
    feature_model_calls_manager,
    feature_model_calls_acquire,
    feature_model_calls_release,
    feature_model_calls_current,
    feature_model_calls_first,
    feature_model_calls_draw,
    feature_model_calls_state,
    feature_model_calls_submit
};

inline const auto& feature_model_cases = reference_file.cases<FeatureModelCase, 6>("feature_model");
inline const auto& feature_model_changes = reference_file.changes<165>("feature_model");
inline const auto& feature_model_calls =
    reference_file.calls<FeatureModelCalled, 1, 30>("feature_model");

/// Draws a case's feature, whose pictures must be the recorded ones.
/// @param stands it has a height, and is drawn for a view from another side
template <typename Case>
void check(const Case& c, bool stands = false) {
    auto game = std::make_unique<KingdomsGame>();
    game->view_x = c.game_vx;
    game->view_y = c.game_vy;
    game->map_tiles_x = static_cast<int32_t>(c.game_width);
    std::array<sim::map::MapPlot, 6> cells{};
    auto& origin = cells[0];
    origin.height = c.plots_h0;
    cells[1].height = c.plots_h1;
    cells[c.game_width].height = c.plots_h2;
    cells[c.game_width + 1].height = c.plots_h3;
    origin.marks = static_cast<uint16_t>(c.plots_bits << 8);
    KingdomsFeature type{};
    type.footprint_x = static_cast<uint16_t>(c.type_width);
    type.footprint_z = static_cast<uint16_t>(c.type_depth);
    type.flags = c.type_bits;
    type.seq_name = c.type_body;
    type.seq_name_shadow = c.type_shade;
    type.animation_cursor.frame = offsetof(KingdomsFeature, animation_cursor);
    type.shadow_cursor.frame = offsetof(KingdomsFeature, shadow_cursor);
    using sim::features::FeatureAnimation;
    FeatureAnimation live{};
    live.allow = c.anim_shadow;
    live.front_flame.sequence = c.anim_front;
    live.back_flame.sequence = c.anim_back;
    live.front_flame.frame = offsetof(FeatureAnimation, front_flame);
    live.back_flame.frame = offsetof(FeatureAnimation, back_flame);
    if constexpr (requires { c.anim_mesh; }) {
        struct Capture {
            KingdomsUnit unit{};
            KingdomsUnitDef def{};
            KingdomsModelObject object{};
            size_t call{};

            void take(FeatureModelCalled expected) {
                OA_CHECK(feature_model_calls[call++].called == expected);
            }
        } capture;

        capture.call = c.first_call;
        capture.unit.flags = c.actor_flags;
        capture.def.trait_flags = c.kind_traits;
        type.stone = c.type_rock;
        type.frozen = c.type_ice;
        game->feature_unit = static_cast<oa_ref32>(c.game_unit.buffer);
        live.model = static_cast<oa_ref32>(c.anim_mesh.buffer);
        live.phase = c.anim_blend;
        live.state = c.anim_mode;
        live.scale = std::bit_cast<float>(c.anim_scale);
        live.sink_ticks = c.anim_sink;
        live.pos_x = c.anim_px;
        live.pos_y = c.anim_py;
        live.pos_z = c.anim_pz;
        live.angle_xy = static_cast<int16_t>(c.anim_rx);
        live.angle_xz = static_cast<int16_t>(c.anim_ry);
        live.angle_yz = static_cast<int16_t>(c.anim_rz);
        auto expected = capture;
        for (auto change :
             std::span(feature_model_changes).subspan(c.first_change, c.change_count)) {
            auto apply = [&](auto& value) {
                OA_CHECK(change.offset < sizeof(value));
                if (change.offset < sizeof(value))
                    reinterpret_cast<uint8_t*>(&value)[change.offset] = change.value;
            };
            switch (change.buffer) {
            case feature_model_actor:
                apply(expected.unit);
                break;
            case feature_model_kind:
                apply(expected.def);
                break;
            case feature_model_mesh:
                apply(expected.object);
                break;
            default:
                OA_CHECK(false);
                break;
            }
        }
        // Compare references by their buffer ordinals rather than their storage addresses.
        OA_CHECK(expected.unit.script_machine && expected.object.unit);
        expected.unit.script_machine = live.model;
        expected.object.unit = game->feature_unit;
        present::model::FeatureDraw h{&capture, c.graphics_shadows != 0};
        h.acquire = [](void* p) -> oa_ref32 {
            auto& log = *static_cast<Capture*>(p);
            log.take(feature_model_calls_manager);
            log.take(feature_model_calls_acquire);
            return feature_model_device;
        };
        h.release = [](void* p) {
            auto& log = *static_cast<Capture*>(p);
            log.take(feature_model_calls_manager);
            log.take(feature_model_calls_release);
        };
        h.model = [](void* p, oa_ref32 ref) -> present::model::FeatureModel {
            auto& log = *static_cast<Capture*>(p);
            OA_CHECK(ref == feature_model_mesh);
            return {log.unit, log.def, log.object};
        };
        h.submit = [](void* p, const KingdomsUnit& u) {
            auto& log = *static_cast<Capture*>(p);
            OA_CHECK(&u == &log.unit);
            OA_CHECK(feature_model_calls[log.call].arguments[0].buffer == feature_model_actor);
            log.take(feature_model_calls_submit);
        };
        present::model::render_draw_map_feature(*game, cells, type, {&live, 1}, c.x, c.z, h);
        OA_CHECK(capture.call == c.first_call + c.call_count);
        OA_CHECK(!std::memcmp(&capture.unit, &expected.unit, sizeof(capture.unit)));
        OA_CHECK(!std::memcmp(&capture.def, &expected.def, sizeof(capture.def)));
        OA_CHECK(!std::memcmp(&capture.object, &expected.object, sizeof(capture.object)));
    } else {
        for (const auto offset :
             {offsetof(FeatureAnimation, model), offsetof(FeatureAnimation, pos_z)}) {
            KingdomsFeatureCursor cursor{};
            cursor.frame = static_cast<uint16_t>(offset);
            sim::features::set_picture_cursor(live, offset, cursor);
        }
        using Draws = std::conditional_t<requires {
            c.anim_effect;
        }, PictureTrace<FeatureSmokeCall>, PictureTrace<DrawMapFeatureCall>>;
        Draws trace{c.first_call, c.first_call + c.call_count};
        if constexpr (requires { c.anim_effect; })
            trace.calls = feature_smoke_calls;
        else
            trace.calls = draw_map_feature_calls;
        trace.game = &*game;
        present::model::FeatureDraw h{&trace, c.graphics_shadows != 0};
        h.place = [](void* p, const sim::map::CellPoint& point) { Draws::get(p).placed = point; };
        if constexpr (requires { c.anim_effect; }) {
            live.effect = static_cast<oa_ref32>(c.anim_effect.buffer);
            h.effect = [](void* p, oa_ref32 link) {
                const auto& call = Draws::get(p).take(feature_smoke_calls_effect);
                OA_CHECK(link == static_cast<oa_ref32>(call.arguments[0].buffer));
            };
        }
        h.acquire = [](void* p) -> oa_ref32 {
            auto& log = Draws::get(p);
            log.take(draw_map_feature_calls_manager);
            return static_cast<oa_ref32>(log.take(draw_map_feature_calls_acquire).result.buffer);
        };
        h.release = [](void* p) {
            auto& log = Draws::get(p);
            log.take(draw_map_feature_calls_manager);
            log.take(draw_map_feature_calls_release);
        };
        h.state = [](void* p, oa_ref32 device, int32_t state) {
            const auto& call = Draws::get(p).take(draw_map_feature_calls_state);
            OA_CHECK(device == static_cast<oa_ref32>(call.arguments[0].buffer));
            OA_CHECK(state == call.arguments[1].offset);
        };
        h.current = [](void* p, const KingdomsFeatureCursor& cursor) -> const Frame* {
            auto& log = Draws::get(p);
            const auto& call = log.take(draw_map_feature_calls_current);
            OA_CHECK(cursor.frame == call.arguments[0].offset);
            const auto* frame = &log.frames.at(static_cast<size_t>(call.result.offset));
            if (cursor.frame == offsetof(KingdomsFeature, shadow_cursor) ||
                cursor.frame == offsetof(FeatureAnimation, pos_z))
                log.shade = frame;
            return frame;
        };
        h.first = [](void* p, oa_ref32 link) -> const Frame* {
            auto& log = Draws::get(p);
            const auto& call = log.take(draw_map_feature_calls_first);
            OA_CHECK(link == call.arguments[0].offset && call.arguments[1].offset == 0);
            const auto* frame = &log.frames.at(static_cast<size_t>(call.result.offset));
            if (link == log.shadow_name)
                log.shade = frame;
            return frame;
        };
        h.draw = [](void* p,
                    const Frame* frame,
                    int32_t x,
                    int32_t y,
                    uint8_t shade,
                    int32_t fade,
                    uint32_t alpha) {
            auto& log = Draws::get(p);
            const auto& call = log.take(draw_map_feature_calls_draw);
            const auto& args = call.arguments;
            OA_CHECK(frame - log.frames.data() == args[0].offset);
            OA_CHECK(x == static_cast<int32_t>(args[1].offset));
            OA_CHECK(y == static_cast<int32_t>(args[2].offset));
            // The picture is drawn where its place on the map shows.
            OA_CHECK(log.placed.has_value() != log.upright);
            if (log.placed) {
                const auto& at = *log.placed;
                OA_CHECK((at.x >> 16) - log.game->view_x == x);
                OA_CHECK((at.z >> 16) - (at.y >> 17) - log.game->view_y == y);
            }
            OA_CHECK(shade == static_cast<uint8_t>(args[3].offset));
            OA_CHECK(fade == args[4].offset && alpha == args[5].offset);
        };
        if (stands) {
            // All its pictures stand together, and only its shadow lies.
            type.height = 40;
            h.standing = [](void* p, const present::model::StandingPicture& picture) {
                auto& log = Draws::get(p);
                OA_CHECK(!log.placed);
                log.draw(
                    p,
                    picture.frame,
                    picture.x,
                    picture.y,
                    picture.blend,
                    picture.mode,
                    picture.alpha
                );
                OA_CHECK(picture.elevation == log.elevation);
                OA_CHECK(picture.shadow == (picture.frame == log.shade));
            };
            trace.upright = !(type.flags & OA_KINGDOMS_FEATURE_ANIM_TRANS);
            trace.draw = h.draw;
            trace.shadow_name = c.type_shade;
            trace.elevation = (c.plots_h0 + c.plots_h1 + c.plots_h2 + c.plots_h3) >> 3 << 1;
        }
        present::model::render_draw_map_feature(*game, cells, type, {&live, 1}, c.x, c.z, h);
        OA_CHECK(trace.index == trace.stop);
    }
}
} // namespace

int main() {
    for (const auto& c : feature_model_cases)
        check(c);
    for (const bool stands : {false, true}) {
        for (const auto& c : feature_smoke_cases)
            check(c, stands);
        for (const auto& c : draw_map_feature_cases)
            check(c, stands);
    }
    return oa::test::check_exit_status();
}
