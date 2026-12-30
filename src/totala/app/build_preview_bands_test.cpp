// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// build_preview_bands on a tall box that stands off its origin: where the
// scanline starts and ends as it climbs and as it sweeps toward each
// facing, and where the processor's picture of the box lights the sweep,
// on its top and on its south wall.

#include "build_preview_bands.hpp"
#include "oa/present/display.hpp"
#include "oa/present/scene/model_values.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <utility>
#include <vector>

namespace {

namespace draw = oa::present::model;
namespace vr = oa::app::view_rules;
using oa::data::mod_profile::UiBuildPreview;
using oa::data::mod_profile::UiBuildPreviewSweep;
using oa::formats::objects3d::Model;

constexpr int32_t unit_fixed = 0x10000;
/// A building facing south stands half a turn from heading 0, as the
/// preview does (ready_build_preview): its model's x runs east and its z
/// north.
constexpr oa::oa_angle facing_south = 0x8000;
/// The box, in pixels from its origin: from 4 west of it to 12 east, from
/// 12 north of it to 4 south, and from 2 to 18 above the ground.
constexpr int32_t box_west = -4;
constexpr int32_t box_east = 12;
constexpr int32_t box_north = -12;
constexpr int32_t box_south = 4;
constexpr int32_t box_foot = 2;
constexpr int32_t box_top = 18;
/// The ticks of the pulse the scanline starts at, crosses the place 9 of
/// the box's 16 at, and ends at, and one between passes.
constexpr uint32_t first_tick = 0;
constexpr uint32_t ninth_place_tick = 8;
constexpr uint32_t last_tick = vr::build_preview_scan_ticks - 1;
constexpr uint32_t between_ticks = vr::build_preview_scan_ticks;
constexpr uint8_t ink = 0x55;

/// The box, each face wound to face out; the model's z runs north.
std::shared_ptr<Model> box_model() {
    auto model = std::make_shared<Model>();
    oa::formats::objects3d::Object object;
    const int32_t west = box_west * unit_fixed;
    const int32_t east = box_east * unit_fixed;
    const int32_t south = -box_south * unit_fixed;
    const int32_t north = -box_north * unit_fixed;
    const int32_t foot = box_foot * unit_fixed;
    const int32_t top = box_top * unit_fixed;
    object.vertices = {
        {west, foot, south},
        {east, foot, south},
        {east, foot, north},
        {west, foot, north},
        {west, top, south},
        {east, top, south},
        {east, top, north},
        {west, top, north}
    };
    constexpr std::array<std::array<uint16_t, 4>, 6> faces{
        {{0, 1, 2, 3}, {4, 7, 6, 5}, {0, 4, 5, 1}, {3, 2, 6, 7}, {0, 3, 7, 4}, {1, 5, 6, 2}}
    };
    for (const auto& corners : faces) {
        oa::formats::objects3d::Primitive primitive;
        primitive.vertex_indices.assign(corners.begin(), corners.end());
        primitive.color_index = ink;
        primitive.is_colored = 1;
        object.primitives.push_back(primitive);
    }
    model->objects.push_back(object);
    return model;
}

/// A grey palette: each entry its own index in every channel.
oa::Palette gray_palette() {
    oa::Palette palette{};
    for (int i = 0; i < OA_PALETTE_COLORS; ++i)
        palette.entries[i] = {
            static_cast<uint8_t>(i), static_cast<uint8_t>(i), static_cast<uint8_t>(i), 0
        };
    return palette;
}

/// The box as the building being placed, its pieces placed at rest, and
/// the processor that draws its picture.
struct Scene {
    oa::World* world = oa::world_create();
    std::shared_ptr<const Model> model = box_model();
    oa::sim::model_runtime::Instance instance = oa::sim::model_runtime::make_instance(model);
    draw::ModelLibrary library;
    draw::ModelState state;
    draw::ModelRenderer renderer;
    draw::ModelDisplay display;
    oa::Unit* unit{};

    Scene() {
        const oa::WorldCapacity capacity{4, 2, 0};
        oa::world_alloc_tables(world, &capacity);
        unit = &world->units[1];
        unit->def = oa::oa_ref_from_index(1);
        unit->position = {100 * unit_fixed, 0, 100 * unit_fixed};
        unit->heading = facing_south;
        unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        unit->build_remaining = 1;
        renderer.world = world;
        draw::init_composite_buffer(renderer);
        draw::build_model_display(display, gray_palette());
        oa::present::bind_display(&display.context);
        draw::update_model_transforms(ref());
    }

    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    ~Scene() {
        oa::present::bind_display(nullptr);
        oa::world_destroy(world);
    }

    /// Returns the box as the draws take it.
    /// @return the box's model reference
    draw::ModelRef ref() {
        return {
            &instance,
            &draw::prepare_model(library, model),
            &state,
            unit,
            oa::world_unit_def_of(world, unit)
        };
    }

    /// Returns the bands of the profile's preview at a tick of its pulse.
    /// @param sweep the profile's sweep
    /// @param facing the facing the building is built in
    /// @param tick the tick of the pulse
    /// @return the bands
    draw::BuildEffectBands bands(UiBuildPreviewSweep sweep, vr::BuildFacing facing, uint32_t tick) {
        UiBuildPreview rules;
        rules.enabled = true;
        rules.sweep = sweep;
        return oa::app::build_preview_bands(ref(), rules, facing, tick);
    }
};

/// A pixel of the processor's picture the scanline lit: where it lies from
/// the box's origin on screen, and its height above the ground.
struct Lit {
    int32_t x{};
    int32_t y{};
    int32_t height{};
};

/// Draws the box's picture in a preview's bands and returns the pixels its
/// scanline lit.
std::vector<Lit> lit_pixels(Scene& scene, const draw::BuildEffectBands& bands) {
    scene.state.build_bands = bands;
    OA_CHECK(draw::prepare_model_image(scene.renderer, scene.ref(), false, draw::pass_all_pieces));
    OA_CHECK(draw::apply_build_effect(scene.renderer, scene.state.image.sprite, scene.ref()));
    const auto& image = scene.state.image.sprite;
    const auto* pixels = static_cast<const uint8_t*>(image.data);
    const auto* depths = static_cast<const uint8_t*>(image.aux);
    std::vector<Lit> lit;
    for (int32_t y = 0; y < image.height; ++y)
        for (int32_t x = 0; x < image.width; ++x) {
            const auto at = static_cast<std::size_t>(y) * image.width + x;
            if (pixels[at] == vr::build_preview_scan_colour)
                lit.push_back(
                    {x - image.origin_x,
                     y - image.origin_y,
                     int32_t{depths[at]} - oa::present::scene::model_depth_base}
                );
        }
    return lit;
}

/// As it sweeps, the scanline starts at the box's back and ends past its
/// front along the facing's axis: the box's north and south as the map has
/// them, the model's z running the other way, and its west and east.
/// Between sweeps its strip is empty.
void sweep_runs_from_back_to_front() {
    Scene scene;

    struct Case {
        vr::BuildFacing facing;
        float back;
        float front;
    };

    constexpr std::array cases{
        Case{vr::BuildFacing::south, box_north, box_south},
        Case{vr::BuildFacing::north, -box_south, -box_north},
        Case{vr::BuildFacing::east, box_west, box_east},
        Case{vr::BuildFacing::west, -box_east, -box_west}
    };
    for (const auto& [facing, back, front] : cases) {
        const auto axis = vr::build_preview_scan_axis(facing);
        const auto first = scene.bands(UiBuildPreviewSweep::facing, facing, first_tick);
        OA_CHECK(first.scan.has_value());
        if (!first.scan)
            continue;
        OA_CHECK(first.scan->axis_x == axis[0] && first.scan->axis_z == axis[1]);
        OA_CHECK(first.scan->colour == vr::build_preview_scan_colour);
        // The box is 16 pixels deep each way: a pixel a place at its ends.
        OA_CHECK(first.scan->low == back && first.scan->high == back + 1);
        const auto last = scene.bands(UiBuildPreviewSweep::facing, facing, last_tick);
        OA_CHECK(last.scan && last.scan->low == front && last.scan->high == front + 1);
        const auto between = scene.bands(UiBuildPreviewSweep::facing, facing, between_ticks);
        OA_CHECK(between.scan && between.scan->low == between.scan->high);
        // The depth bands take no part.
        OA_CHECK(first.band_low == 0 && first.band_end == 0);
        OA_CHECK(first.band == draw::remap_clear && first.above == draw::remap_clear);
    }
}

/// As it climbs, the scanline lights the box's depths from its foot, 2
/// above the ground, to its top, 18 above, and the facing takes no part.
void climb_runs_from_foot_to_top() {
    Scene scene;
    for (const auto facing : {vr::BuildFacing::south, vr::BuildFacing::east}) {
        const auto first = scene.bands(UiBuildPreviewSweep::climb, facing, first_tick);
        OA_CHECK(!first.scan);
        OA_CHECK(first.band == vr::build_preview_scan_colour);
        OA_CHECK(first.band_low == oa::present::scene::model_depth_base + box_foot);
        OA_CHECK(first.band_end == oa::present::scene::model_depth_base + box_foot + 1);
        const auto last = scene.bands(UiBuildPreviewSweep::climb, facing, last_tick);
        OA_CHECK(last.band_low == oa::present::scene::model_depth_base + box_top);
        OA_CHECK(last.band_end == oa::present::scene::model_depth_base + box_top + 1);
        const auto between = scene.bands(UiBuildPreviewSweep::climb, facing, between_ticks);
        OA_CHECK(between.band == draw::remap_clear && between.band_low == between.band_end);
    }
}

/// The processor's picture lights the ground the sweep has reached at
/// every height. Sweeping south or north, the strip crosses the box's top
/// alone, 18 up, where the picture draws a ground place half its height,
/// 9 rows, nearer the top of the screen: at place 9 of 16 from the back,
/// 3 north of the origin sweeping south and 5 north sweeping north.
/// Sweeping east, it crosses the top and the south wall in one column.
void sweep_lights_its_ground_at_every_height() {
    Scene scene;
    const auto row_lit = [&](vr::BuildFacing facing, int32_t ground_z) {
        const auto lit =
            lit_pixels(scene, scene.bands(UiBuildPreviewSweep::facing, facing, ninth_place_tick));
        OA_CHECK(!lit.empty());
        for (const auto& pixel : lit) {
            OA_CHECK(pixel.height == box_top);
            OA_CHECK(pixel.y == ground_z - box_top / 2);
            OA_CHECK(pixel.x >= box_west && pixel.x <= box_east);
        }
    };
    row_lit(vr::BuildFacing::south, box_north + 9);
    row_lit(vr::BuildFacing::north, -(-box_south + 9));
    const auto lit = lit_pixels(
        scene, scene.bands(UiBuildPreviewSweep::facing, vr::BuildFacing::east, ninth_place_tick)
    );
    int32_t lowest = box_top;
    int32_t on_top = 0;
    for (const auto& pixel : lit) {
        OA_CHECK(pixel.x == box_west + 9);
        lowest = std::min(lowest, pixel.height);
        if (pixel.height == box_top)
            ++on_top;
    }
    // The top's column runs its 16 pixels of depth; the wall's, 16 high,
    // takes 8 rows of the screen.
    OA_CHECK(on_top >= 15);
    OA_CHECK(lowest <= box_foot + 2);
    OA_CHECK(lit.size() >= 22);
}

} // namespace

int main() {
    sweep_runs_from_back_to_front();
    climb_runs_from_foot_to_top();
    sweep_lights_its_ground_at_every_height();
    std::cout << "build preview bands checked\n";
    return oa::test::check_exit_status();
}
