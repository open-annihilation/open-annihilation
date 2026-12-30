// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/overlay.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present;
using namespace oa::kingdoms::present::model;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/model/tests/cases/overlay_test.txt"};

struct DetailRangeCase {
    const char* name{};
    int32_t upper{};
    int32_t lower{};
    uint32_t steps{};
    bool upper_written{};
    int32_t upper_after{};
    bool lower_written{};
    int32_t lower_after{};
    bool steps_written{};
    uint32_t steps_after{};
};

inline const auto& detail_range_cases = reference_file.cases<DetailRangeCase, 1>("detail_range");


enum UnitSceneBuffer : int8_t { unit_scene_cache, unit_scene_holder, unit_scene_device, unit_scene_table, unit_scene_side, unit_scene_picture, unit_scene_pixels, unit_scene_game, unit_scene_settings, unit_scene_options, unit_scene_unit, unit_scene_kind, unit_scene_model };

struct UnitSceneCase {
    const char* name{};
    oa::test::Ref cache_ref{};
    oa::test::Ref model_ref{};
    oa::test::Ref device_methods{};
    uint32_t table_query{};
    uint32_t table_state{};
    uint32_t side_palette{};
    uint32_t side_extra{};
    oa::test::Ref picture_pixels{};
    uint8_t pixels_data[16]{};
    uint8_t game_sea{};
    uint8_t game_mode{};
    int32_t game_view[2]{};
    uint32_t game_tick{};
    oa::test::Ref settings_options{};
    uint8_t options_shadow{};
    uint8_t options_lighting{};
    int32_t options_body_detail{};
    int32_t options_shadow_detail{};
    int32_t options_refresh{};
    uint16_t unit_slot{};
    int32_t unit_xyz[3]{};
    oa::test::Ref unit_type{};
    uint8_t unit_seat{};
    /// Bit pattern.
    uint32_t unit_build{};
    uint8_t unit_activity{};
    uint32_t unit_flags{};
    uint32_t kind_flags{};
    uint32_t kind_special{};
    uint32_t model_draws{};
    oa::test::Ref model_unit{};
    uint8_t model_preview{};
    uint8_t model_no_shadow{};
    uint8_t model_use_alpha{};
    uint8_t model_mask{};
    uint8_t model_dirty{};
    /// Bit pattern.
    uint32_t model_alpha{};
    oa::test::Ref model_first{};
    int32_t model_wait{};
    uint8_t model_scale{};
    uint8_t model_covered{};
    int32_t model_water{};
    oa::test::Ref model_second{};
    int32_t model_wait2{};
    uint8_t model_scale2{};
    oa::test::Ref model_shadow{};
    int32_t model_wait3{};
    uint8_t model_scale3{};
    oa::test::Ref model_shimmer{};
    oa::test::Ref model_side{};
    oa::test::Ref model_effect{};
    oa::test::Ref world{};
    oa::test::Ref environment{};
    uint32_t updates{};
    uint8_t animated{};
    uint8_t filtered{};
    uint32_t detail_steps{};
    int32_t detail_limit{};
    bool updates_written{};
    uint32_t updates_after{};
    bool animated_written{};
    uint8_t animated_after{};
    bool filtered_written{};
    uint8_t filtered_after{};
    bool detail_steps_written{};
    uint32_t detail_steps_after{};
    bool detail_limit_written{};
    int32_t detail_limit_after{};
    /// Index into unit_scene_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into unit_scene_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UnitSceneCalled : uint8_t { unit_scene_calls_holder, unit_scene_calls_acquire, unit_scene_calls_leave, unit_scene_calls_query, unit_scene_calls_bind, unit_scene_calls_random, unit_scene_calls_height, unit_scene_calls_state, unit_scene_calls_shadow, unit_scene_calls_quad, unit_scene_calls_measure, unit_scene_calls_layer, unit_scene_calls_shimmer, unit_scene_calls_behind, unit_scene_calls_front };
using UnitSceneCall = oa::test::Call<UnitSceneCalled, 6>;

inline const auto& unit_scene_cases = reference_file.cases<UnitSceneCase, 27>("unit_scene");
inline const auto& unit_scene_changes = reference_file.changes<165>("unit_scene");
inline const auto& unit_scene_calls = reference_file.calls<UnitSceneCalled, 6, 466>("unit_scene");

// clang-format on

/// Tracks the layer and drawing calls, including state changes without a picture.
struct ScenePainter {
    const UnitSceneCase& input;
    KingdomsModelObject& object;
    uint32_t cursor{};

    /// Checks the ordered operation and returns the captured register and stack arguments.
    const UnitSceneCall& next(UnitSceneCalled name) {
        if (cursor >= input.call_count ||
            unit_scene_calls[input.first_call + cursor].called != name) {
            std::fprintf(stderr, "%s, operation %u, got %u\n", input.name, cursor, unsigned(name));
            std::abort();
        }
        return unit_scene_calls[input.first_call + cursor++];
    }

    /// Enters the device holder.
    oa_ref32 acquire() {
        next(unit_scene_calls_holder);
        return static_cast<oa_ref32>(next(unit_scene_calls_acquire).result.buffer);
    }

    /// Exits the device holder.
    void leave() {
        next(unit_scene_calls_holder);
        next(unit_scene_calls_leave);
    }

    /// Supplies the animation draw.
    int32_t random() { return static_cast<int32_t>(next(unit_scene_calls_random).result.offset); }

    /// Supplies terrain elevation.
    int32_t height(const KingdomsUnit&) {
        return static_cast<int32_t>(next(unit_scene_calls_height).result.offset);
    }

    /// Supplies device capability.
    int32_t query(oa_ref32, int32_t selector) {
        const auto& c = next(unit_scene_calls_query);
        OA_CHECK(c.arguments[1].offset == selector);
        return static_cast<int32_t>(c.result.offset);
    }

    /// Checks blend and filter modes.
    void state(oa_ref32 device, int32_t mode) {
        const auto& c = next(unit_scene_calls_state);
        OA_CHECK(c.arguments[0].buffer == static_cast<int>(device));
        OA_CHECK(c.arguments[1].offset == mode);
    }

    /// Checks the layer, hotspot and opacity of each submitted texture.
    void quad(KingdomsModelLayer& target, core::PicturePoint at, uint8_t opacity) {
        const auto& c = next(unit_scene_calls_quad);
        OA_CHECK(
            c.arguments[0].offset ==
            reinterpret_cast<const uint8_t*>(&target) - reinterpret_cast<const uint8_t*>(&object)
        );
        OA_CHECK(c.arguments[1].offset == at.x && c.arguments[2].offset == at.y);
        OA_CHECK(static_cast<uint8_t>(c.arguments[3].offset) == opacity);
    }

    /// Marks a new shadow projection.
    void shadow() { next(unit_scene_calls_shadow); }

    /// Checks model resolution.
    void bounds(uint8_t detail) {
        const auto& c = next(unit_scene_calls_measure);
        OA_CHECK(c.arguments[4].offset == detail && c.arguments[5].offset == 0);
    }

    /// Checks the requested cache layer.
    void layer(bool cached, uint8_t detail) {
        const auto& c = next(unit_scene_calls_layer);
        OA_CHECK(c.arguments[4].offset == int(cached) && c.arguments[5].offset == detail);
    }

    /// Checks build palette uploads.
    void bind(KingdomsModelLayer& layer, oa_ref32 palette, bool packed) {
        const auto& c = next(unit_scene_calls_bind);
        OA_CHECK(&layer == &object.build_shimmer);
        OA_CHECK(c.arguments[1].offset == palette && c.arguments[2].offset == int(packed));
    }

    /// Checks particle order.
    void energy(oa_ref32, bool front) {
        next(front ? unit_scene_calls_front : unit_scene_calls_behind);
    }

    /// Checks the construction tick.
    void shimmer(KingdomsModelLayer&, uint32_t tick) {
        OA_CHECK(next(unit_scene_calls_shimmer).arguments[2].offset == tick);
    }

    /// This set has no carried units.
    void carried(oa_ref32, bool) { OA_CHECK(false); }

    /// This set has no alternate animation.
    void alternate(core::PicturePoint) { OA_CHECK(false); }

    /// This set has no foreground or background animation.
    void animation(KingdomsFeatureCursor&, core::PicturePoint) { OA_CHECK(false); }

    /// This set has no particle emitter callbacks.
    void emitter(oa_ref32) { OA_CHECK(false); }
};

/// Draws one case and compares the complete object and redraw count.
void check_scene(const UnitSceneCase& c) {
    KingdomsUnit unit{};
    unit.flags = c.unit_flags;
    unit.slot_index = c.unit_slot;
    unit.pos_x = c.unit_xyz[0];
    unit.pos_y = c.unit_xyz[1];
    unit.pos_z = c.unit_xyz[2];
    unit.build_remaining = std::bit_cast<float>(c.unit_build);
    unit.activity = c.unit_activity;
    KingdomsModelObject object{};
    object.draw_count = c.model_draws;
    object.no_shadow = c.model_no_shadow;
    object.preview = c.model_preview;
    object.use_opacity = c.model_use_alpha;
    object.opacity = std::bit_cast<float>(c.model_alpha);
    object.silhouette = c.model_mask;
    object.refresh_layers = c.model_dirty;
    object.first_surface.picture = c.model_first.buffer == unit_scene_picture;
    object.first_surface.detail_divisor = c.model_scale;
    object.first_surface.silhouette = c.model_covered;
    object.first_surface.refresh_countdown = c.model_wait;
    object.first_surface.water_tint = c.model_water;
    object.second_surface.picture = c.model_second.buffer == unit_scene_picture;
    object.second_surface.detail_divisor = c.model_scale2;
    object.second_surface.refresh_countdown = c.model_wait2;
    object.shadow.picture = c.model_shadow.buffer == unit_scene_picture;
    object.shadow.detail_divisor = c.model_scale3;
    object.shadow.refresh_countdown = c.model_wait3;
    object.build_shimmer.picture = c.model_shimmer.buffer == unit_scene_picture;
    object.build_emitter = c.model_effect.buffer == unit_scene_pixels;
    ModelOverlay scene{
        {object, unit, c.kind_flags, c.side_palette, c.game_sea, c.options_lighting != 0},
        {(unit.pos_x >> 16) - c.game_view[0],
         (unit.pos_z >> 16) - (unit.pos_y >> 17) - c.game_view[1]},
        c.game_view[1],
        c.kind_special,
        c.side_extra,
        c.game_tick,
        c.options_body_detail,
        c.options_shadow_detail,
        c.options_refresh,
        c.options_shadow != 0,
        false,
        false,
        c.game_mode != 0,
        c.filtered != 0,
        c.animated != 0
    };
    ModelRefresh budget{c.updates};
    OA_CHECK(c.detail_steps == ModelRefresh::detail_steps);
    budget.detail_limit = c.detail_limit;
    ScenePainter painter{c, object};
    using Bytes = std::array<uint8_t, sizeof(object)>;
    auto expected = std::bit_cast<Bytes>(object);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = unit_scene_changes[c.first_change + i];
        OA_CHECK(change.buffer == unit_scene_model);
        expected.at(change.offset) = change.value;
    }
    ui_hud_draw_overlay_scene(painter, scene, budget);
    OA_CHECK(painter.cursor == c.call_count);
    OA_CHECK(std::bit_cast<Bytes>(object) == expected);
    OA_CHECK(budget.updates == (c.updates_written ? c.updates_after : c.updates));
}
} // namespace

int main() {
    for (const auto& c : detail_range_cases) {
        OA_CHECK(ModelRefresh::detail_start == c.lower);
        OA_CHECK(ModelRefresh{}.detail_limit == c.upper);
        OA_CHECK(c.steps_written && ModelRefresh::detail_steps == c.steps_after);
    }
    for (const auto& c : unit_scene_cases)
        check_scene(c);
    return oa::test::check_exit_status();
}
