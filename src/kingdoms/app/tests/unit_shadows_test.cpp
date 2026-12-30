// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' New unit shadows. Off, the default, lays an aircraft's silhouette
// on the ground. On lays the same silhouette with a soft edge on the water.
// A choice stored for Total Annihilation does not change Kingdoms' picture.

#include "flat_map.hpp"
#include "renderer_live_scene.hpp"

#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/terrain_source.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/engine_settings.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>

namespace {

namespace scene = oa::present::scene;
namespace live = oa::app::renderer_live_scene;
namespace settings = oa::ui::engine_settings;
using oa::kingdoms::app::test::FlatMap;

/// What the shared drawer does with one aircraft silhouette.
struct Cast {
    bool built{};
    uint32_t shadows{};
    std::size_t aircraft{};
    int silhouette{}; ///< vertices of the shadow, at the vehicles' opacity
    bool below_sea{}; ///< every one of them lies under the sea
    bool on_water{};  ///< every one lies on the water, with the soft edge
};

/// The sea the pinned aircraft shadow is measured against, and how far the
/// soft one sits above it. Both are the drawer's own figures for this
/// silhouette: sea 8, the soft shadow at 8.05, half opacity.
constexpr float sea = 8.0F;
constexpr float on_the_water = 8.05F;
constexpr float half_opacity = 0.5F;
constexpr float tolerance = 0.01F;

/// Draws one flying unit's silhouette with New unit shadows as asked.
///
/// @param on the row as Kingdoms has it
/// @return where the silhouette lies
Cast cast_aircraft(bool on) {
    FlatMap level(1, 1, 1);
    std::array<uint8_t, 64> indices{};
    indices.fill(1);
    scene::Frame frame;
    frame.view.sea_level = static_cast<int32_t>(sea);
    scene::MeshDraw mesh;
    constexpr int32_t fixed = 65536;
    mesh.position = {16 * fixed, 104 * fixed, 16 * fixed};
    mesh.drawn = true;
    mesh.flies = true;
    mesh.shadow.shape = scene::ShadowShape::outline;
    mesh.image.indices = indices.data();
    mesh.image.width = 8;
    mesh.image.height = 8;
    mesh.image.key = 0;
    frame.meshes.push_back(mesh);
    oa::PaletteBytes palette{};
    palette[4] = 255;
    live::Inputs inputs;
    inputs.terrain = &level.source;
    inputs.palette = &palette;
    inputs.frame = &frame;
    inputs.nanolathe_lighting = false;
    inputs.models_on_card = false;
    inputs.new_unit_shadows = on;
    inputs.left = 0;
    inputs.top = 0;
    inputs.right = scene::terrain_cell_edge;
    inputs.bottom = scene::terrain_cell_edge;
    live::Scene built;
    std::string error;
    Cast result;
    result.built = live::build(inputs, built, error);
    if (!result.built)
        return result;
    result.shadows = built.shadow_count;
    result.aircraft = built.frame.aircraft_shadows.size();
    result.below_sea = true;
    result.on_water = true;
    for (std::size_t i = built.terrain_vertex_count; i < built.vertices.size(); ++i) {
        const auto& vertex = built.vertices[i];
        if (std::abs(vertex.opacity - half_opacity) >= tolerance)
            continue;
        ++result.silhouette;
        result.below_sea = result.below_sea && vertex.height < sea && vertex.terrain_size != -1.0F;
        result.on_water = result.on_water && std::abs(vertex.height - on_the_water) < tolerance &&
                          vertex.terrain_size == -1.0F;
    }
    if (result.silhouette == 0) {
        result.below_sea = false;
        result.on_water = false;
    }
    return result;
}

/// Builds a battle with one unit's picture shadow lying on the ground.
///
/// @param drawn the frame draws the game's own shadows
/// @return the vertices the scene adds to the ground's
std::size_t picture_shadow_vertices(bool drawn) {
    FlatMap level(1, 1, 1);
    scene::Frame frame;
    oa::formats::gaf::RenderedFrame picture;
    picture.width = 8;
    picture.height = 8;
    picture.pixels.assign(64, 4);
    picture.coverage.assign(64, 1);
    scene::SpriteDraw shadow;
    shadow.frame = &picture;
    shadow.place = {4, 4};
    shadow.world_position = scene::FixedPoint{4 << 16, 0, 4 << 16};
    shadow.terrain_decal = true;
    shadow.under_unit = true;
    frame.sprites.push_back(shadow);
    frame.draws.push_back({scene::DrawKind::sprite, 0});
    oa::PaletteBytes palette{};
    live::Inputs inputs;
    inputs.terrain = &level.source;
    inputs.palette = &palette;
    inputs.frame = &frame;
    inputs.nanolathe_lighting = false;
    inputs.models_on_card = false;
    inputs.sight.mapping = false;
    inputs.sight.line_of_sight = false;
    inputs.drawn_shadows = drawn;
    inputs.right = scene::terrain_cell_edge;
    inputs.bottom = scene::terrain_cell_edge;
    live::Scene built;
    std::string error;
    OA_CHECK(live::build(inputs, built, error));
    return built.vertices.size() - built.terrain_vertex_count + built.translucent_vertices.size();
}

} // namespace

/// Off, including a Total Annihilation choice of On, is the silhouette on the
/// ground. Kingdoms' own On is the soft one on the water. Total Annihilation
/// still starts with the row on.
int main() {
    settings::Inputs kingdoms{};
    kingdoms.own_keys = "open-annihilation.kingdoms.";
    const auto defaults = settings::default_settings(kingdoms);
    OA_CHECK(!defaults.new_unit_shadows);
    oa::platform::preferences::Values totala;
    totala[std::string{settings::key::new_unit_shadows}] = "1";
    const auto from_totala = settings::read_settings(totala, kingdoms, false);
    OA_CHECK(!from_totala.new_unit_shadows);
    const auto hard = cast_aircraft(from_totala.new_unit_shadows);
    OA_CHECK(hard.built);
    OA_CHECK(hard.shadows == 1);
    OA_CHECK(hard.aircraft == 0);
    OA_CHECK(hard.silhouette > 0);
    OA_CHECK(hard.below_sea);
    OA_CHECK(!hard.on_water);

    oa::platform::preferences::Values own;
    own["open-annihilation.kingdoms.new-unit-shadows"] = "1";
    const auto chosen = settings::read_settings(own, kingdoms, false);
    OA_CHECK(chosen.new_unit_shadows);
    const auto soft = cast_aircraft(chosen.new_unit_shadows);
    OA_CHECK(soft.built);
    OA_CHECK(soft.shadows == 1);
    OA_CHECK(soft.aircraft == 1);
    OA_CHECK(soft.silhouette > 0);
    OA_CHECK(soft.on_water);
    OA_CHECK(!soft.below_sea);
    OA_CHECK(settings::default_settings({}).new_unit_shadows);
    // Where the sun casts the unit's shadow, its picture is not laid as well.
    OA_CHECK(picture_shadow_vertices(true) > 0);
    OA_CHECK(picture_shadow_vertices(false) == 0);
    return oa::test::check_exit_status();
}
