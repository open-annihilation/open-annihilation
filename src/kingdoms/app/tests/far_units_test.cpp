// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' far units. Rendered, the default, keeps every unit a model, so
// the drawer is given no marker size. Dots, farther out than After zoom,
// gives the drawer's five-pixel marker. At zoom 0.1 that is past unit size
// (one sixth) and nearer than one sixteenth. A choice stored for Total
// Annihilation does not mark Kingdoms' units.

#include "unit_markers.hpp"

#include "oa/app/shell/live_picture.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/engine_settings.hpp"

#include <cstdint>
#include <string>
#include <vector>

using oa::kingdoms::app::lay_unit_markers;
using oa::kingdoms::app::marker_square_covers;

namespace {

namespace settings = oa::ui::engine_settings;

/// Zoom between unit size (1/6) and one sixteenth.
constexpr float far_zoom = 0.1F;
/// Nearer than unit size, so dots have not begun.
constexpr float near_zoom = 0.2F;
/// The drawer's marker, in pixels (strategic_marker_pixels).
constexpr float marker = 5.0F;

float markers(const settings::EngineSettings& chosen, float zoom) {
    const bool dots = chosen.zoomed_out_units == settings::ZoomedOutUnits::dots;
    return oa::app::far_unit_marker_pixels(
        dots, zoom, settings::zoomed_out_zoom(chosen.zoomed_out_after)
    );
}

/// One mesh of the walked frame, or null when that unit was not recorded.
const oa::present::scene::MeshDraw* mesh_of(const oa::present::scene::Frame& frame, uint32_t id) {
    for (const auto& mesh : frame.meshes)
        if (mesh.id == id)
            return &mesh;
    return nullptr;
}

/// Past After zoom a seen unit is one marker of its owner and has no model.
/// Nearer, or with no marker size, the models stay and there is no marker.
/// A unit in black fog, and one only explored, has neither.
void check_markers() {
    namespace scene = oa::present::scene;
    constexpr int32_t fixed = 65536;
    constexpr uint32_t seen_id = 3;
    constexpr uint32_t other_id = 8;
    constexpr uint32_t black_id = 2;
    constexpr uint32_t grey_id = 6;
    constexpr uint32_t carried_id = 5;
    constexpr uint32_t scenery_id = 4;
    constexpr uint8_t seen_owner = 4;
    constexpr uint8_t other_owner = 1;
    const scene::MeshModel body{};
    const oa::formats::gaf::RenderedFrame burst{};
    const uint16_t ink = 0xfc00;
    const scene::PackedPicture plate_picture{
        &ink, 1, 1, 0, 0, false, scene::PackedFormat::argb1555
    };

    scene::Frame frame{};
    const auto unit = [&](uint32_t id, uint8_t owner, int32_t east, bool drawn, bool scenery) {
        scene::MeshDraw mesh{};
        mesh.id = id;
        mesh.owner = owner;
        mesh.model = &body;
        mesh.drawn = drawn;
        mesh.scenery = scenery;
        mesh.position = {east * fixed, 0, 8 * fixed};
        frame.meshes.push_back(mesh);
    };
    // Sight cells are 32 map pixels. Cell 0 is seen, 1 is black, 2 is grey.
    unit(seen_id, seen_owner, 8, true, false);
    unit(seen_id, seen_owner, 8, true, false);
    unit(other_id, other_owner, 8, true, false);
    unit(black_id, 2, 40, true, false);
    unit(grey_id, 2, 72, true, false);
    unit(carried_id, seen_owner, 8, false, false);
    unit(scenery_id, 0, 8, true, true);

    scene::SpriteDraw plate{};
    plate.packed = &plate_picture;
    plate.use = oa::present::PictureUse::effect;
    frame.sprites.push_back(plate);
    scene::SpriteDraw explosion{};
    explosion.frame = &burst;
    explosion.use = oa::present::PictureUse::effect;
    frame.sprites.push_back(explosion);
    scene::SpriteDraw shadow{};
    shadow.frame = &burst;
    shadow.under_unit = true;
    frame.sprites.push_back(shadow);

    std::vector<uint16_t> coverage{1, 0, 0};
    std::vector<uint16_t> mapped{1, 0, 1};
    oa::app::LiveSight sight{};
    sight.coverage = coverage;
    sight.player_bits = mapped;
    sight.width = 3;
    sight.height = 1;
    sight.mapped_bits = 1;
    sight.mapping = true;
    sight.line_of_sight = true;
    const uint32_t selected[] = {seen_id};

    lay_unit_markers(frame, sight, 0.0F, far_zoom, selected);
    OA_CHECK(frame.unit_markers.empty());
    OA_CHECK(mesh_of(frame, seen_id)->drawn && mesh_of(frame, seen_id)->model == &body);
    OA_CHECK(frame.sprites[0].packed == &plate_picture);
    OA_CHECK(frame.sprites[2].frame == &burst);
    OA_CHECK(frame.lines.empty());

    frame.unit_markers.push_back({9, 1, {}});
    lay_unit_markers(frame, sight, 0.0F, near_zoom, selected);
    OA_CHECK(frame.unit_markers.empty());
    OA_CHECK(mesh_of(frame, seen_id)->drawn && mesh_of(frame, seen_id)->model == &body);
    OA_CHECK(frame.sprites[0].packed == &plate_picture);

    lay_unit_markers(frame, sight, marker, far_zoom, selected);
    OA_CHECK(frame.unit_markers.size() == 2);
    OA_CHECK(frame.unit_markers[0].id == seen_id && frame.unit_markers[0].owner == seen_owner);
    OA_CHECK(frame.unit_markers[1].id == other_id && frame.unit_markers[1].owner == other_owner);
    OA_CHECK(!mesh_of(frame, seen_id)->drawn && mesh_of(frame, seen_id)->model == nullptr);
    OA_CHECK(!mesh_of(frame, other_id)->drawn && mesh_of(frame, other_id)->model == nullptr);
    OA_CHECK(!mesh_of(frame, black_id)->drawn && mesh_of(frame, black_id)->model == nullptr);
    OA_CHECK(!mesh_of(frame, grey_id)->drawn && mesh_of(frame, grey_id)->model == nullptr);
    for (const auto& drawn : frame.unit_markers)
        OA_CHECK(
            drawn.id != black_id && drawn.id != grey_id && drawn.id != carried_id &&
            drawn.id != scenery_id
        );
    OA_CHECK(!mesh_of(frame, carried_id)->drawn && mesh_of(frame, carried_id)->model == &body);
    OA_CHECK(mesh_of(frame, scenery_id)->drawn && mesh_of(frame, scenery_id)->model == &body);
    OA_CHECK(frame.sprites[0].packed == nullptr);
    OA_CHECK(frame.sprites[1].frame == &burst);
    OA_CHECK(frame.sprites[2].frame == nullptr);
    OA_CHECK(frame.lines.size() == 4);
    const auto& box = *frame.lines[0].world;
    constexpr int32_t half = 35 * fixed;
    OA_CHECK(box[1].x - box[0].x == half * 2 || box[1].z - box[0].z == half * 2);
}

} // namespace

int main() {
    settings::Inputs kingdoms{};
    kingdoms.own_keys = "open-annihilation.kingdoms.";
    const auto defaults = settings::default_settings(kingdoms);
    OA_CHECK(defaults.zoomed_out_units == settings::ZoomedOutUnits::rendered);
    OA_CHECK(markers(defaults, far_zoom) == 0.0F);
    OA_CHECK(settings::default_settings({}).zoomed_out_units == settings::ZoomedOutUnits::dots);

    using Values = oa::platform::preferences::Values;
    Values totala;
    totala[std::string{settings::key::zoomed_out_units}] = "dots";
    totala[std::string{settings::key::zoomed_out_after}] = "1/16";
    const auto from_totala = settings::read_settings(totala, kingdoms, false);
    OA_CHECK(from_totala.zoomed_out_units == settings::ZoomedOutUnits::rendered);
    OA_CHECK(markers(from_totala, far_zoom) == 0.0F);

    Values dots;
    dots["open-annihilation.kingdoms.zoomed-out-units"] = "dots";
    const auto as_dots = settings::read_settings(dots, kingdoms, false);
    OA_CHECK(as_dots.zoomed_out_units == settings::ZoomedOutUnits::dots);
    OA_CHECK(as_dots.zoomed_out_after == settings::ZoomedOutAfter::unit_size);
    OA_CHECK(markers(as_dots, far_zoom) == marker);
    OA_CHECK(markers(as_dots, near_zoom) == 0.0F);

    Values farther;
    farther["open-annihilation.kingdoms.zoomed-out-units"] = "dots";
    farther["open-annihilation.kingdoms.zoomed-out-after"] = "1/16";
    const auto past = settings::read_settings(farther, kingdoms, false);
    OA_CHECK(past.zoomed_out_after == settings::ZoomedOutAfter::one_sixteenth);
    OA_CHECK(markers(past, far_zoom) == 0.0F);

    OA_CHECK(marker_square_covers(10, 20, 8, 18));
    OA_CHECK(marker_square_covers(10, 20, 12, 22));
    OA_CHECK(!marker_square_covers(10, 20, 7, 18));
    OA_CHECK(!marker_square_covers(10, 20, 13, 20));
    check_markers();
    return oa::test::check_exit_status();
}
