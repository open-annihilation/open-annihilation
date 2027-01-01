// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Live terrain preserves painted coordinates, visibility and bounded atlas reuse.
#include "live_scene_test_inputs.hpp"
#include "renderer_live_scene.hpp"
#include "ground_index.hpp"
#include "model_shadow_metadata.hpp"
#include "parallel_model_cards.hpp"
#include "bench_timers.hpp"
#include "renderer_live_camera.hpp"
#include "renderer_water_surface.hpp"
#include "water_bank_test_map.hpp"
#include "oa/present/card_scene/renderer_aircraft_shadow.hpp"
#include "oa/present/card_scene/renderer_water_appearance.hpp"
#include "ta_render_profile.hpp"
#include "oa/present/card_model.hpp"
#include "oa/test/allocation_refusal.hpp"
#include "oa/test/check.hpp"
#include "oa/present/rle.hpp"
#include "oa/present/world_renderer/world_fog.hpp"
#include "oa/platform/job_pool.hpp"
#include "oa/sim/unit_movement/terrain.hpp"

#include <array>
#include <algorithm>
#include <bit>
#include <cfenv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <memory>
#include <new>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace {
thread_local bool watch_ground_allocations{};
thread_local std::size_t ground_allocations{}, refused_ground_allocations{};
thread_local std::size_t ground_allocation_to_refuse = std::numeric_limits<std::size_t>::max();
} // namespace

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif

/// Refuses one selected ordinary allocation only during an explicit preparation check.
/// The standard library's own container bookkeeping is neither counted nor refused.
void* operator new(std::size_t bytes) {
    if (watch_ground_allocations && !oa::test::library_bookkeeping_block(bytes) &&
        ground_allocations++ == ground_allocation_to_refuse) {
        ++refused_ground_allocations;
        throw std::bad_alloc{};
    }
    if (void* result = std::malloc(bytes == 0 ? 1 : bytes))
        return result;
    throw std::bad_alloc{};
}

/// Routes array allocation through the same bounded failure check.
void* operator new[](std::size_t bytes) {
    return ::operator new(bytes);
}

/// Releases ordinary allocation storage.
void operator delete(void* pointer) noexcept {
    std::free(pointer);
}

/// Releases array allocation storage.
void operator delete[](void* pointer) noexcept {
    std::free(pointer);
}

/// Releases sized ordinary allocation storage.
void operator delete(void* pointer, std::size_t) noexcept {
    std::free(pointer);
}

/// Releases sized array allocation storage.
void operator delete[](void* pointer, std::size_t) noexcept {
    std::free(pointer);
}

/// Allocates as operator new does, returning null instead of throwing.
void* operator new(std::size_t bytes, const std::nothrow_t&) noexcept {
    try {
        return ::operator new(bytes);
    } catch (const std::bad_alloc&) {
        return nullptr;
    }
}

/// Allocates an array as operator new[] does, returning null instead of throwing.
void* operator new[](std::size_t bytes, const std::nothrow_t&) noexcept {
    return ::operator new(bytes, std::nothrow);
}

/// Releases storage operator new (nothrow) gave.
void operator delete(void* pointer, const std::nothrow_t&) noexcept {
    ::operator delete(pointer);
}

/// Releases storage operator new[] (nothrow) gave.
void operator delete[](void* pointer, const std::nothrow_t&) noexcept {
    ::operator delete(pointer);
}

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace {
namespace live = oa::app::renderer_live_scene;
constexpr int32_t tile_edge = 32;
constexpr int32_t cell_edge = 16;
constexpr uint8_t ground_index = 1;
constexpr uint8_t alternate_index = 2;
constexpr uint16_t viewer_bit = 1;
constexpr std::array<uint8_t, 3> ground_color{120, 60, 30};
constexpr std::array<uint8_t, 3> alternate_color{30, 120, 240};
constexpr float tolerance = 0.001F;

/// Returns the triangle corners a frame's casts take of their types' as the
/// card casts them in their groups: each cast's place in the casts above 32
/// bits and its corner below, in the casts' order.
///
/// @param types the types kept
/// @param cards the frame's model draws
/// @return the corners
std::vector<uint64_t>
cast_corner_list(const live::CardTypes& types, const live::ModelCards& cards) {
    namespace gpu = oa::app::renderer_live_gpu;
    std::vector<uint64_t> result;
    for (std::size_t at = 0; at < cards.casts.size(); ++at) {
        const auto& cast = cards.casts[at];
        const auto& instance = cards.instances[cast.instance];
        for (uint32_t corner = 0; corner < instance.corner_count; ++corner) {
            const uint32_t place = types.records[2 * (std::size_t{instance.corners} + corner)];
            const uint32_t drawn = types.records[2 * (std::size_t{instance.corners} + corner) + 1];
            const uint32_t word =
                cards.piece_frames[instance.pieces + (place >> gpu::model_piece_shift)];
            const bool taken = cast.kind == gpu::shadow_cast_sheared
                                   ? (word & gpu::model_piece_silhouette) != 0
                                   : (word & gpu::model_piece_cast) != 0 &&
                                         (drawn & gpu::model_image_key_bit) == 0;
            if (taken)
                result.push_back(uint64_t{at} << 32 | corner);
        }
    }
    return result;
}

/// A flat tile with two distinguishable painted regions.
struct Fixture {
    oa::formats::tnt::Map map{};
    oa::PaletteBytes palette{};
    oa::app::WorldDrawList draws{};
    std::array<uint16_t, 1> coverage{1};
    std::array<uint16_t, 1> mapped{viewer_bit};
    live::TestInputs inputs{};
    live::Scene scene{};
    std::string error{};
    std::array<uint8_t, 256> gray{};

    /// Gives the frame the gray table of the palette as it now stands.
    void set_gray_table() {
        gray = oa::app::gray_table(palette);
        inputs.gray_table = gray;
    }

    Fixture() {
        map.attribute_width = 2;
        map.attribute_height = 2;
        map.tile_width = 1;
        map.tile_height = 1;
        map.tile_count = 1;
        map.tile_indices = {0};
        map.attributes.resize(4);
        map.attributes[0].height = 0;
        map.attributes[1].height = 0;
        map.attributes[2].height = 0;
        map.attributes[3].height = 0;
        map.tile_palette_indices.resize(tile_edge * tile_edge);
        for (int32_t y = 0; y < tile_edge; ++y)
            for (int32_t x = 0; x < tile_edge; ++x)
                map.tile_palette_indices[y * tile_edge + x] =
                    x < cell_edge ? ground_index : alternate_index;
        for (std::size_t channel = 0; channel < ground_color.size(); ++channel) {
            palette[ground_index * oa::palette_entry_bytes + channel] = ground_color[channel];
            palette[alternate_index * oa::palette_entry_bytes + channel] = alternate_color[channel];
        }
        inputs.map = &map;
        inputs.palette = &palette;
        set_gray_table();
        inputs.draws = &draws;
        inputs.sight.coverage = coverage;
        inputs.sight.player_bits = mapped;
        inputs.sight.width = 1;
        inputs.sight.height = 1;
        inputs.sight.mapped_bits = viewer_bit;
        inputs.sight.line_of_sight = true;
        inputs.sight.mapping = true;
        inputs.right = tile_edge;
        inputs.bottom = tile_edge;
    }
};

/// Returns the points a frame's model draws give the card: the processor's
/// floats and the vertices the card places.
/// @param cards the frame's model draws
/// @return their points
std::size_t card_points(const live::ModelCards& cards) {
    return cards.positions.size() / 3 + cards.placed_vertices;
}

/// Whether two frames' model draws give the card the same points: the same
/// processor's floats, piece records and placements.
/// @param a a frame's model draws
/// @param b another's
/// @return true where every one is the same
bool same_card_points(const live::ModelCards& a, const live::ModelCards& b) {
    return a.positions == b.positions && a.piece_records == b.piece_records &&
           a.placements == b.placements && a.placed_vertices == b.placed_vertices;
}

/// Discards optional coordinates so retained terrain queries read their original vertices.
/// @param scene the scene whose coordinate cache is discarded
void discard_ground_points(live::Scene& scene) {
    scene.ground_points_revision = 0;
    scene.ground_points.clear();
}

/// Requires every published coordinate to preserve the source vertex's exact bits.
/// @param scene the scene whose published coordinate cache is checked
void check_ground_points(const live::Scene& scene) {
    if (scene.ground_points_revision == 0)
        return;
    const bool cut = scene.cut_source != 0 && scene.ground_points_revision == scene.cut_revision;
    const auto& vertices = cut ? scene.cut_ground : scene.ground_vertices;
    OA_CHECK(
        scene.ground_points_revision == (cut ? scene.cut_revision : scene.kept_ground_revision)
    );
    OA_CHECK(scene.ground_points.size() == vertices.size());
    for (std::size_t index = 0; index < std::min(scene.ground_points.size(), vertices.size());
         ++index) {
        const auto& point = scene.ground_points[index];
        const auto& vertex = vertices[index];
        OA_CHECK(std::bit_cast<uint32_t>(point.x) == std::bit_cast<uint32_t>(vertex.x));
        OA_CHECK(std::bit_cast<uint32_t>(point.z) == std::bit_cast<uint32_t>(vertex.z));
        OA_CHECK(std::bit_cast<uint32_t>(point.height) == std::bit_cast<uint32_t>(vertex.height));
    }
}

/// Deferred image metadata preserves geometry, materials, detail decisions
/// and emitted-face picking bounds on both model drawing paths.
void check_deferred_image_draw(
    const live::TestInputs& inputs, oa::present::model::ModelState& state
) {
    const auto prior_deferred = state.deferred_image;
    const bool prior_depth = state.deferred_image_depth;
    for (const bool on_card : {false, true}) {
        auto in = inputs;
        in.models_on_card = on_card;
        std::array<live::Scene, 2> scenes;
        std::string error;
        OA_CHECK(live::build(in, scenes[0], error));
        auto image = std::move(state.image);
        state.image = {};
        const auto& sprite = image.sprite;
        state.deferred_image = oa::present::model::ImageFrame{
            sprite.width, sprite.height, sprite.origin_x, sprite.origin_y
        };
        state.deferred_image_depth = sprite.aux != nullptr;
        OA_CHECK(live::build(in, scenes[1], error));
        OA_CHECK(state.image.sprite.data == nullptr && state.image.pixels.empty());
        state.image = std::move(image);
        state.deferred_image = prior_deferred;
        state.deferred_image_depth = prior_depth;
        const auto& expected = scenes[0];
        const auto& actual = scenes[1];
        OA_CHECK(expected.shadow_count == 0 && actual.shadow_count == 0);
        OA_CHECK(expected.model_count == actual.model_count);
        OA_CHECK(expected.terrain_vertex_count == actual.terrain_vertex_count);
        OA_CHECK(expected.vertices.size() == actual.vertices.size());
        if (expected.vertices.size() == actual.vertices.size() && !expected.vertices.empty())
            OA_CHECK(
                std::memcmp(
                    expected.vertices.data(),
                    actual.vertices.data(),
                    expected.vertices.size() * sizeof(expected.vertices[0])
                ) == 0
            );
        OA_CHECK(expected.texture_rgba == actual.texture_rgba);
        OA_CHECK(same_card_points(expected.cards, actual.cards));
        OA_CHECK(expected.cards.indices == actual.cards.indices);
        OA_CHECK(expected.cards.piece_frames == actual.cards.piece_frames);
        OA_CHECK(expected.cards.textures == actual.cards.textures);
        OA_CHECK(
            std::equal(
                expected.unit_ranges.begin(),
                expected.unit_ranges.end(),
                actual.unit_ranges.begin(),
                actual.unit_ranges.end(),
                [](const live::UnitRange& a, const live::UnitRange& b) {
                    return a.unit_id == b.unit_id && a.first_vertex == b.first_vertex &&
                           a.vertex_count == b.vertex_count;
                }
            )
        );
        OA_CHECK(
            std::equal(
                expected.cards.units.begin(),
                expected.cards.units.end(),
                actual.cards.units.begin(),
                actual.cards.units.end(),
                [](const live::CardUnit& a, const live::CardUnit& b) {
                    return a.unit_id == b.unit_id && a.vertex == b.vertex &&
                           a.instance == b.instance && a.type == b.type &&
                           a.first_index == b.first_index && a.index_count == b.index_count &&
                           a.left == b.left && a.top == b.top && a.right == b.right &&
                           a.bottom == b.bottom && a.bounded == b.bounded &&
                           a.body_lod == b.body_lod;
                }
            )
        );
        OA_CHECK(
            std::equal(
                expected.unit_detail.begin(),
                expected.unit_detail.end(),
                actual.unit_detail.begin(),
                actual.unit_detail.end(),
                [](const live::UnitDetail& a, const live::UnitDetail& b) {
                    return a.surface == b.surface && a.shadow == b.shadow &&
                           std::bit_cast<uint32_t>(a.pixels) == std::bit_cast<uint32_t>(b.pixels) &&
                           std::bit_cast<uint32_t>(a.brightness) ==
                               std::bit_cast<uint32_t>(b.brightness) &&
                           std::bit_cast<std::array<uint32_t, 3>>(a.center) ==
                               std::bit_cast<std::array<uint32_t, 3>>(b.center) &&
                           a.eligible == b.eligible && a.marker == b.marker;
                }
            )
        );
    }
}

/// Twice the area of the painting sampled by a triangle, in texels.
float twice_texture_area(const live::Scene& scene, std::size_t first) {
    const auto face = std::span(scene.vertices).subspan(first, 3);
    const float du = face[1].u - face[0].u;
    const float dv = face[1].v - face[0].v;
    return std::abs(du * (face[2].v - face[0].v) - dv * (face[2].u - face[0].u)) *
           scene.texture_width * scene.texture_height;
}

/// Samples a triangle's interpolated centre from its material atlas.
std::array<uint8_t, 4> triangle_color(const live::Scene& scene, std::size_t first) {
    const auto& a = scene.vertices.at(first);
    const auto& b = scene.vertices.at(first + 1);
    const auto& c = scene.vertices.at(first + 2);
    const auto x = static_cast<uint32_t>((a.u + b.u + c.u) * scene.texture_width / 3);
    const auto y = static_cast<uint32_t>((a.v + b.v + c.v) * scene.texture_height / 3);
    const auto offset = (static_cast<std::size_t>(y) * scene.texture_width + x) * 4;
    const float brightness = a.terrain_size > 0
                                 ? (a.terrain_known + b.terrain_known + c.terrain_known) / 3
                                 : (a.brightness + b.brightness + c.brightness) / 3;
    const float grey = (a.terrain_grey + b.terrain_grey + c.terrain_grey) / 3;
    std::array<uint8_t, 4> result{};
    for (std::size_t channel = 0; channel < 3; ++channel) {
        float value = scene.texture_rgba.at(offset + channel);
        if (a.terrain_size > 0)
            value = std::lerp(
                value, float(scene.texture_rgba.at(offset + tile_edge * 4 + channel)), grey
            );
        const std::array modulation{
            (a.red + b.red + c.red) / 3,
            (a.green + b.green + c.green) / 3,
            (a.blue + b.blue + c.blue) / 3
        };
        result[channel] =
            static_cast<uint8_t>(std::lround(value * brightness * modulation[channel]));
    }
    result[3] = scene.texture_rgba.at(offset + 3);
    return result;
}

/// Flat terrain keeps classic pixel placement and painted UVs.
void painted_projection() {
    Fixture fixture;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.error.empty());
    OA_CHECK(fixture.scene.vertices.size() == 24);
    OA_CHECK(fixture.scene.terrain_vertex_count == fixture.scene.vertices.size());
    OA_CHECK(fixture.scene.model_count == 0);
    OA_CHECK(fixture.scene.sprite_count == 0);
    constexpr std::array<std::array<int32_t, 2>, 6> corners{
        {{0, 0}, {16, 0}, {16, 16}, {0, 0}, {16, 16}, {0, 16}}
    };
    for (std::size_t cell = 0; cell < 4; ++cell) {
        const auto origin_x = static_cast<int32_t>(cell % 2) * cell_edge;
        const auto origin_y = static_cast<int32_t>(cell / 2) * cell_edge;
        for (std::size_t corner = 0; corner < corners.size(); ++corner) {
            const auto& vertex = fixture.scene.vertices.at(cell * 6 + corner);
            const float painted_x = static_cast<float>(origin_x + corners[corner][0]);
            const float painted_y = static_cast<float>(origin_y + corners[corner][1]);
            OA_CHECK(std::abs(vertex.x - painted_x) < tolerance);
            OA_CHECK(std::abs(vertex.z - vertex.height * 0.5F - painted_y) < tolerance);
        }
        const auto sampled = triangle_color(fixture.scene, cell * 6);
        const auto& expected = cell % 2 == 0 ? ground_color : alternate_color;
        for (std::size_t channel = 0; channel < expected.size(); ++channel)
            OA_CHECK(sampled[channel] == expected[channel]);
        OA_CHECK(sampled[3] == 255);
    }
}

/// Keep a steep north/south ridge on the simulation grid and sample projected artwork.
void canonical_terrain_grid() {
    Fixture fixture;
    constexpr std::array<uint8_t, 12> heights{0, 0, 32, 96, 128, 128, 96, 16, 0, 0, 0, 0};
    fixture.map.attribute_width = 8;
    fixture.map.attribute_height = static_cast<uint32_t>(heights.size());
    fixture.map.tile_width = 4;
    fixture.map.tile_height = 6;
    fixture.map.tile_indices.assign(24, 0);
    fixture.map.attributes.resize(8 * heights.size());
    for (std::size_t row = 0; row < heights.size(); ++row)
        for (std::size_t column = 0; column < 8; ++column)
            fixture.map.attributes[row * 8 + column].height = heights[row];
    fixture.inputs.right = 128;
    fixture.inputs.bottom = 192;
    fixture.inputs.sight.mapping = fixture.inputs.sight.line_of_sight = false;
    for (int row = 0; row < tile_edge; ++row)
        for (int column = 0; column < tile_edge; ++column)
            fixture.map.tile_palette_indices[row * tile_edge + column] =
                row < cell_edge ? ground_index : alternate_index;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    bool found_cliff_top{}, found_cliff_bottom{};
    for (const auto& vertex : fixture.scene.vertices) {
        const auto row = std::clamp(static_cast<int>(vertex.z / cell_edge), 0, 11);
        const float fraction = (vertex.z - row * cell_edge) / cell_edge;
        const float expected =
            std::lerp(float(heights[row]), float(heights[std::min(row + 1, 11)]), fraction);
        OA_CHECK(std::abs(vertex.height - expected) < tolerance);
        found_cliff_top |=
            std::abs(vertex.z - 96) < tolerance && std::abs(vertex.height - 96) < tolerance;
        found_cliff_bottom |=
            std::abs(vertex.z - 112) < tolerance && std::abs(vertex.height - 16) < tolerance;
    }
    OA_CHECK(found_cliff_top && found_cliff_bottom);
    for (std::size_t first = 0; first < fixture.scene.terrain_vertex_count; first += 3) {
        const auto& a = fixture.scene.vertices[first];
        const auto& b = fixture.scene.vertices[first + 1];
        const auto& c = fixture.scene.vertices[first + 2];
        const float area = (b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z);
        OA_CHECK(area > 0);
        const float painted_y = (a.z + b.z + c.z - (a.height + b.height + c.height) * 0.5F) / 3;
        const auto row = static_cast<int>(std::floor(painted_y)) % tile_edge;
        const auto expected = row < cell_edge ? ground_color : alternate_color;
        const auto actual = triangle_color(fixture.scene, first);
        for (std::size_t channel = 0; channel < 3; ++channel)
            OA_CHECK(actual[channel] == expected[channel]);
    }
    // A surface feature on the ridge must reach the canonical plateau, without
    // moving its world anchor south by half the plateau's height.
    oa::formats::gaf::RenderedFrame geothermal{};
    geothermal.width = geothermal.height = 8;
    geothermal.pixels.assign(64, ground_index);
    geothermal.coverage.assign(64, 1);
    fixture.draws.sprites.push_back({&geothermal, {48, 12}, false, true, true});
    fixture.draws.sprites.back().world_position =
        oa::present::scene::FixedPoint{48 * 65536, 128 * 65536, 76 * 65536};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    bool plateau_decal{};
    for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
         ++i) {
        const auto& vertex = fixture.scene.vertices[i];
        if (std::abs(vertex.height - 128.05F) < tolerance) {
            plateau_decal = true;
            OA_CHECK(vertex.z >= 76 - tolerance && vertex.z <= 84 + tolerance);
        }
    }
    OA_CHECK(plateau_decal);
}

/// Returns the drawn terrain's height at a world point: the terrain triangle
/// under it, interpolated, or nothing where none is.
std::optional<float> drawn_ground(const live::Scene& scene, float x, float z) {
    for (std::size_t first = 0; first + 2 < scene.terrain_vertex_count; first += 3) {
        const auto& a = scene.vertices[first];
        const auto& b = scene.vertices[first + 1];
        const auto& c = scene.vertices[first + 2];
        const float area = (b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z);
        if (std::abs(area) < tolerance)
            continue;
        const float wb = ((x - a.x) * (c.z - a.z) - (c.x - a.x) * (z - a.z)) / area;
        const float wc = ((b.x - a.x) * (z - a.z) - (x - a.x) * (b.z - a.z)) / area;
        const float wa = 1 - wb - wc;
        if (wa < -tolerance || wb < -tolerance || wc < -tolerance)
            continue;
        return wa * a.height + wb * b.height + wc * c.height;
    }
    return std::nullopt;
}

/// A height cell whose corners lie off one plane is drawn about its middle at
/// the simulation's height there, so that the ground drawn stays within a
/// sixteenth of the cell's twist of the ground units stand on; across one
/// diagonal it was a quarter of it away at the middle. Decals drape over the
/// same triangles, and a cell in one plane keeps its two.
void twisted_terrain_follows_simulation() {
    Fixture fixture;
    fixture.map.attribute_width = 4;
    fixture.map.attribute_height = 4;
    fixture.map.tile_width = 2;
    fixture.map.tile_height = 2;
    fixture.map.tile_indices.assign(4, 0);
    fixture.inputs.right = fixture.inputs.bottom = 2 * tile_edge;
    // The first cell of the second row is a saddle, high at its top left and
    // bottom right; the one right of it lies in one plane, rising south.
    constexpr std::array<uint8_t, 16> heights{
        0, 0, 0, 0, 20, 0, 0, 0, 0, 20, 20, 20, 0, 20, 20, 20
    };
    fixture.map.attributes.assign(heights.size(), {});
    for (std::size_t i = 0; i < heights.size(); ++i)
        fixture.map.attributes[i].height = heights[i];
    fixture.inputs.sight.mapping = fixture.inputs.sight.line_of_sight = false;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const oa::sim::unit_movement::Terrain terrain(fixture.map);
    constexpr float twist = 40;
    float worst = 0;
    for (int32_t z = cell_edge; z <= 2 * cell_edge; z += 2)
        for (int32_t x = 0; x <= cell_edge; x += 2) {
            const auto drawn = drawn_ground(fixture.scene, float(x), float(z));
            OA_CHECK(drawn.has_value());
            if (!drawn)
                continue;
            const float ground = float(terrain.height(x * 65536, z * 65536));
            worst = std::max(worst, std::abs(*drawn - ground));
        }
    // A sixteenth of the twist, and the simulation's whole steps.
    OA_CHECK(worst <= twist / 16 + 1);
    const auto middle = drawn_ground(fixture.scene, 8, 24);
    OA_CHECK(
        middle && std::abs(*middle - float(terrain.height(8 * 65536, 24 * 65536))) < tolerance
    );
    // The cell right of it lies in one plane: two triangles; the saddle four.
    const auto triangles_in = [&](float left, float top) {
        std::size_t count = 0;
        for (std::size_t first = 0; first < fixture.scene.terrain_vertex_count; first += 3) {
            bool inside = true;
            for (std::size_t k = 0; k < 3; ++k) {
                const auto& vertex = fixture.scene.vertices[first + k];
                inside = inside && vertex.x >= left - tolerance &&
                         vertex.x <= left + cell_edge + tolerance && vertex.z >= top - tolerance &&
                         vertex.z <= top + cell_edge + tolerance;
            }
            count += inside ? 1 : 0;
        }
        return count;
    };
    OA_CHECK(triangles_in(0, cell_edge) == 4);
    OA_CHECK(triangles_in(cell_edge, cell_edge) == 2);
    // A decal over the saddle lies on the ground drawn under it.
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = frame.height = 12;
    frame.pixels.assign(144, ground_index);
    frame.coverage.assign(144, 1);
    fixture.draws.sprites.push_back({&frame, {2, 13}, false, true, true});
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    std::size_t decal_points = 0;
    for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
         ++i) {
        const auto& vertex = fixture.scene.vertices[i];
        const auto under = drawn_ground(fixture.scene, vertex.x, vertex.z);
        OA_CHECK(under && std::abs(vertex.height - *under - 0.05F) < 0.01F);
        ++decal_points;
    }
    OA_CHECK(decal_points > 0);
}

/// Animated textures show the frames the classic tiers draw: the first on a
/// piece the unit's image holds, whatever the unit does; the running one on
/// a moving piece of a unit that is not idle, and on a unit drawn without an
/// image.
void animated_frames_follow_classic_tiers() {
    Fixture fixture;
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    source->objects[0].vertices = {{0, 0, 0}, {fixed, 0, 0}, {fixed, fixed, 0}, {0, fixed, 0}};
    source->objects[0].primitives.resize(1);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2, 3};
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    std::array<uint8_t, 2> pixels{ground_index, alternate_index};
    drawing::TextureSequence texture;
    texture.frames.resize(2);
    for (std::size_t i = 0; i < texture.frames.size(); ++i) {
        texture.frames[i].width = texture.frames[i].height = 1;
        texture.frames[i].encoding = OA_SPRITE_RAW;
        texture.frames[i].data = &pixels[i];
    }
    const oa::formats::gaf::Sequence sequence{};
    drawing::PreparedModel prepared{};
    prepared.objects.resize(1);
    prepared.objects[0].primitives.resize(1);
    auto& primitive = prepared.objects[0].primitives[0];
    primitive.flags = drawing::primitive_animated;
    primitive.texture = &texture;
    primitive.cursor.sequence = &sequence;
    primitive.cursor.frame_index = 1;
    std::array<uint8_t, 1> image{ground_index};
    drawing::ModelState state{};
    state.image.sprite.data = image.data();
    oa::Unit unit{};
    unit.id = 7;
    unit.position = {8 * fixed, 0, 8 * fixed};
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.instance = &instance;
    draw.model.prepared = &prepared;
    draw.model.state = &state;
    draw.model.unit = &unit;
    draw.plan.linked.drawn = true;
    draw.plan.model.from_image = true;
    const auto shown = [&] {
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        check_deferred_image_draw(fixture.inputs, state);
        OA_CHECK(!fixture.scene.unit_ranges.empty());
        if (fixture.scene.unit_ranges.empty())
            return std::array<uint8_t, 4>{};
        return triangle_color(fixture.scene, fixture.scene.unit_ranges[0].first_vertex);
    };
    // A walking unit's cached piece keeps the first frame.
    auto& piece = instance.pieces()[0];
    const auto cached = static_cast<uint16_t>(oa::sim::model_runtime::PieceFlag::cached);
    OA_CHECK((piece.flags & cached) != 0);
    OA_CHECK(shown()[0] == ground_color[0]);
    // Its moving piece shows the running frame, unless the unit is idle.
    piece.flags = static_cast<uint16_t>(piece.flags & ~cached);
    OA_CHECK(shown()[0] == alternate_color[0]);
    draw.plan.linked.unlit = true;
    OA_CHECK(shown()[0] == ground_color[0]);
    // Over an image with a depth plane a moving piece always runs.
    state.image.sprite.aux = image.data();
    OA_CHECK(shown()[0] == alternate_color[0]);
    // Construction keeps the same cached/moving frame choices for both
    // kinds of unit and for the moving-piece presentation setting.
    unit.build_remaining = 0.5F;
    for (const bool building : {false, true}) {
        unit.flags = building ? OA_UNIT_FLAG_BUILDING : 0;
        for (const bool moving_once_built : {false, true}) {
            fixture.inputs.moving_pieces_once_built = moving_once_built;
            check_deferred_image_draw(fixture.inputs, state);
        }
    }
    unit.build_remaining = 0;
    unit.flags = 0;
    fixture.inputs.moving_pieces_once_built = false;
    // Without an image every piece runs unless the unit is idle.
    piece.flags = static_cast<uint16_t>(piece.flags | cached);
    draw.plan.model.from_image = false;
    OA_CHECK(shown()[0] == ground_color[0]);
    draw.plan.linked.unlit = false;
    OA_CHECK(shown()[0] == alternate_color[0]);
}

/// Keep clipped atlas coordinates valid at the map edge, including fractional intersections.
void clipped_texture_bounds() {
    Fixture fixture;
    fixture.map.attributes[0].height = 16;
    fixture.map.attributes[1].height = 16;
    fixture.map.attributes[2].height = 16;
    fixture.map.attributes[3].height = 17;
    fixture.inputs.detail_scale = 0.125F;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(!fixture.scene.vertices.empty());
    bool map_edge{};
    for (const auto& vertex : fixture.scene.vertices) {
        OA_CHECK(vertex.u >= 0 && vertex.u <= 1);
        OA_CHECK(vertex.v >= 0 && vertex.v <= 1);
        if (std::abs(vertex.z - vertex.height * 0.5F) < tolerance)
            map_edge = true;
    }
    OA_CHECK(map_edge);
}

/// Mapping always hides undiscovered pixels, including when current coverage is present.
void fog_materials() {
    Fixture fixture;
    constexpr std::size_t grey_index = 3;
    std::fill_n(fixture.palette.begin() + grey_index * oa::palette_entry_bytes, 3, 70);
    fixture.set_gray_table();
    fixture.mapped[0] = 0;
    fixture.coverage[0] = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const std::array<uint8_t, 4> black{0, 0, 0, 255};
    OA_CHECK(triangle_color(fixture.scene, 0) == black);
    fixture.coverage[0] = 1;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(triangle_color(fixture.scene, 0) == black);
    fixture.mapped[0] = viewer_bit;
    fixture.coverage[0] = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const std::array<uint8_t, 4> grey{70, 70, 70, 255};
    OA_CHECK(triangle_color(fixture.scene, 0) == grey);
    // Another gray table over the same palette is drawn at once.
    fixture.gray.fill(alternate_index);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const std::array<uint8_t, 4> regrayed{
        alternate_color[0], alternate_color[1], alternate_color[2], 255
    };
    OA_CHECK(triangle_color(fixture.scene, 0) == regrayed);
    // Player presentation uses the whole count, even at the byte wrap boundary.
    fixture.coverage[0] = 256;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const std::array<uint8_t, 4> original{120, 60, 30, 255};
    OA_CHECK(triangle_color(fixture.scene, 0) == original);
    fixture.inputs.sight.mapping = false;
    fixture.inputs.sight.line_of_sight = false;
    fixture.mapped[0] = 0;
    fixture.coverage[0] = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(triangle_color(fixture.scene, 0) == original);
}

/// Terrain mipmaps retain the exact average of their original palette colours.
void terrain_mip_colours() {
    Fixture fixture;
    for (int y = 0; y < tile_edge; ++y)
        for (int x = 0; x < tile_edge; ++x)
            fixture.map.tile_palette_indices[y * tile_edge + x] =
                (x + y) % 2 == 0 ? ground_index : alternate_index;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto& vertex = fixture.scene.vertices.front();
    const auto x = static_cast<uint32_t>(vertex.terrain_x);
    const auto y = static_cast<uint32_t>(vertex.terrain_y);
    const auto offset =
        (static_cast<std::size_t>(y + tile_edge) * fixture.scene.texture_width + x) * 4;
    for (std::size_t channel = 0; channel < 3; ++channel) {
        const auto expected = (uint32_t(ground_color[channel]) + alternate_color[channel] + 1) / 2;
        OA_CHECK(fixture.scene.texture_rgba[offset + channel] == expected);
    }
}

/// The first palette index of the tiles of wide_terrain, and how many
/// colours they cycle through.
constexpr uint8_t wide_first_colour = 1;
constexpr uint32_t wide_colours = 250;

/// Lays a flat map of across by down distinct tiles, each one colour, under
/// a view of all of it whose depth grows down the map, so that the bottom
/// rows are nearest.
void wide_terrain(Fixture& fixture, uint32_t across, uint32_t down) {
    auto& map = fixture.map;
    map.tile_width = across;
    map.tile_height = down;
    map.attribute_width = across * 2;
    map.attribute_height = down * 2;
    map.tile_count = across * down;
    map.tile_indices.resize(static_cast<std::size_t>(across) * down);
    map.tile_palette_indices.resize(map.tile_indices.size() * tile_edge * tile_edge);
    for (std::size_t tile = 0; tile < map.tile_indices.size(); ++tile) {
        map.tile_indices[tile] = static_cast<uint16_t>(tile);
        std::fill_n(
            map.tile_palette_indices.begin() +
                static_cast<std::ptrdiff_t>(tile * tile_edge * tile_edge),
            tile_edge * tile_edge,
            static_cast<uint8_t>(wide_first_colour + tile % wide_colours)
        );
    }
    map.attributes.assign(static_cast<std::size_t>(map.attribute_width) * map.attribute_height, {});
    for (uint32_t index = 0; index < wide_colours; ++index) {
        const auto entry = (wide_first_colour + index) * oa::palette_entry_bytes;
        fixture.palette[entry] = static_cast<uint8_t>(index);
        fixture.palette[entry + 1] = static_cast<uint8_t>(255 - index);
        fixture.palette[entry + 2] = static_cast<uint8_t>(index / 2 + 10);
    }
    fixture.inputs.sight.mapping = false;
    fixture.inputs.sight.line_of_sight = false;
    fixture.inputs.right = static_cast<int32_t>(across) * tile_edge;
    fixture.inputs.bottom = static_cast<int32_t>(down) * tile_edge;
    fixture.inputs.clip_projection = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0};
}

/// A wall seen from behind must have an area of art, even when the map
/// paints the whole rise on one line. Use the broad face on the other side
/// of the ridge, keeping a floor tile off the wall.
void turned_cliff_art() {
    Fixture fixture;
    wide_terrain(fixture, 4, 12);
    constexpr std::array<uint8_t, 10> ridge{13, 33, 57, 78, 99, 125, 139, 139, 139, 139};
    for (std::size_t i = 0; i < fixture.map.attributes.size(); ++i) {
        const auto row = i / fixture.map.attribute_width;
        fixture.map.attributes[i].height =
            row >= 6 && row < 6 + ridge.size() ? ridge[row - 6] : ridge.front();
    }
    auto& in = fixture.inputs;
    in.clip_width = 640;
    in.clip_height = 480;
    const auto check_face = [&](int32_t foot_row) {
        for (const auto& angle :
             {oa::app::renderer_live_camera::State{180, 0, true},
              oa::app::renderer_live_camera::State{0.5F, 17, true}}) {
            OA_CHECK(
                oa::app::renderer_live_camera::projection(
                    angle, {64, 0, 192, 320, 240, 1}, in.clip_projection
                )
            );
            OA_CHECK(live::build(in, fixture.scene, fixture.error));
            const auto& scene = fixture.scene;
            float area = 0;
            float art = 0;
            bool floor = false;
            for (std::size_t i = 0; i < scene.terrain_vertex_count; i += 3) {
                const auto& a = scene.vertices[i];
                const auto& b = scene.vertices[i + 1];
                const auto& c = scene.vertices[i + 2];
                if ((a.z + b.z + c.z) / 3 >= 12 * cell_edge)
                    continue;
                const float wall = std::abs(
                    (b.x - a.x) * (c.height - a.height) - (c.x - a.x) * (b.height - a.height)
                );
                if (wall == 0)
                    continue;
                area += wall;
                art += twice_texture_area(scene, i);
                // The descent at rows 15..16 paints its wall across tile rows 5..7.
                const auto colour = triangle_color(scene, i);
                floor |= colour[0] < 5 * fixture.map.tile_width;
            }
            OA_CHECK(area > 0);
            OA_CHECK(art >= area / 2);
            OA_CHECK(!floor);
            // The rear ramp ends at the roof. The wall stands over its foot.
            const auto foot = drawn_ground(scene, 32, static_cast<float>(foot_row * cell_edge));
            OA_CHECK(foot && *foot == ridge.front());
        }
    };
    check_face(11);
    // The Pass also has rises as high as two map pixels per pixel across.
    // At that inclination the classic projection collapses completely.
    for (std::size_t i = 0; i < fixture.map.attributes.size(); ++i) {
        const auto row = i / fixture.map.attribute_width;
        if (row >= 6 && row < 10)
            fixture.map.attributes[i].height = static_cast<uint8_t>(13 + (row - 6) * 32);
        else if (row >= 10 && row < 16)
            fixture.map.attributes[i].height = 141;
    }
    check_face(9);
}

/// Two adjoining rises share one painted row. Give every row a distinct
/// red value so a cut into the neighbouring sand shows up on either face.
void continuous_bank(
    std::array<uint8_t, 3> heights, int first, int end, std::optional<uint8_t> shared_row = {}
) {
    Fixture fixture;
    wide_terrain(fixture, 4, 8);
    auto& map = fixture.map;
    for (std::size_t i = 0; i < map.attributes.size(); ++i) {
        const auto row = i / map.attribute_width;
        map.attributes[i].height = heights[row <= 6 ? 0 : row == 7 ? 1 : 2];
    }
    // Give the lone row a green ramp along X. A change of V within
    // that row cannot change the colour at a fixed world column.
    const bool single = end - first == 1;
    constexpr auto ramp = wide_colours - tile_edge;
    if (single) {
        for (uint32_t x = 0; x < tile_edge; ++x) {
            const auto entry = (wide_first_colour + ramp + x) * oa::palette_entry_bytes;
            fixture.palette[entry] = static_cast<uint8_t>(first);
            fixture.palette[entry + 1] = static_cast<uint8_t>(x);
        }
    }
    for (std::size_t i = 0; i < map.tile_palette_indices.size(); ++i) {
        const auto tile_row = i / (tile_edge * tile_edge * map.tile_width);
        const auto row = tile_row * tile_edge + i / tile_edge % tile_edge;
        const auto colour = single && row == static_cast<std::size_t>(first)
                                ? ramp + i % tile_edge
                                : row % (single ? ramp : wide_colours);
        map.tile_palette_indices[i] = static_cast<uint8_t>(wide_first_colour + colour);
    }
    auto& in = fixture.inputs;
    in.clip_width = 640;
    in.clip_height = 480;
    in.clip_projection = {-1, 0, 0, 160, 0, -0.5F, -1, 400, 0, 1, -0.5F, 0};
    OA_CHECK(live::build(in, fixture.scene, fixture.error));
    const auto& scene = fixture.scene;
    bool below = false, above = false, joined = true, rock = true;
    std::array<bool, 256> lower_grain{}, upper_grain{};
    std::optional<uint8_t> shared_green;
    float art = 0;
    for (std::size_t i = 0; i < scene.terrain_vertex_count; i += 3) {
        const auto face = std::span(scene.vertices).subspan(i, 3);
        const float z = (face[0].z + face[1].z + face[2].z) / 3;
        if (z <= 96 || z >= 128)
            continue;
        const auto red = triangle_color(scene, i)[0];
        rock &= red >= first && red < end;
        art += twice_texture_area(scene, i);
        for (const auto& point : face) {
            // Check the ends of each fold as well as the triangle centre.
            // A row has the same colour across the whole tile.
            const auto x = static_cast<uint32_t>(point.terrain_x);
            const auto y = static_cast<uint32_t>(point.v * scene.texture_height);
            const auto offset = (static_cast<std::size_t>(y) * scene.texture_width + x) * 4;
            const auto row = scene.texture_rgba.at(offset);
            rock &= row >= first && row < end;
            if (point.x != 48)
                continue;
            const auto column = static_cast<uint32_t>(point.u * scene.texture_width);
            const auto green = scene.texture_rgba.at(offset + (column - x) * 4 + 1);
            if (point.z != 112) {
                (z < 112 ? lower_grain : upper_grain)[green] = true;
                continue;
            }
            if (!shared_green)
                shared_green = green;
            joined &= green == *shared_green;
            below |= z < 112;
            above |= z > 112;
            if (!shared_row)
                shared_row = row;
            joined &= row == *shared_row;
        }
    }
    OA_CHECK(below && above);
    OA_CHECK(joined);
    OA_CHECK(rock);
    if (single) {
        OA_CHECK(std::ranges::count(lower_grain, true) >= 3);
        OA_CHECK(std::ranges::count(upper_grain, true) >= 3);
    }
    // Eight rows stretched over the whole bank would still leave streaks.
    OA_CHECK(art >= 2 * in.right * cell_edge);
}

/// What stands at the back of a tall rise: a hillside whose columns climb each
/// in its own way, a wall whose columns all climb alike, steps two columns wide,
/// the uneven corner of a wall, or uneven supports under a sloping deck.
enum class TallBack { hillside, wall, steps, corner, bridge };

/// The back of a tall hillside has a third of its rows painted. Its art
/// walks along the bank as it climbs: one map column does not stand up as one
/// long streak of the same few texels. What was built keeps its columns upright.
void tall_bank_walks(TallBack back) {
    Fixture fixture;
    wide_terrain(fixture, 4, 14);
    auto& map = fixture.map;
    constexpr int32_t foot = 8;
    constexpr int32_t rise = 20;
    constexpr int32_t crest = 18;
    for (std::size_t i = 0; i < map.attributes.size(); ++i) {
        const auto row = static_cast<int32_t>(i / map.attribute_width);
        const auto column = static_cast<int32_t>(i % map.attribute_width);
        int32_t height = (std::clamp(row, foot, crest) - foot) * rise;
        // A wall's rows are uneven, but alike in its columns. Steps are even.
        const bool wall = back == TallBack::wall || (back == TallBack::corner && column > 3);
        const bool steps = back == TallBack::steps && (column == 3 || column == 4);
        if (!steps && row > foot && row < crest)
            height += ((wall ? 0 : 5 * column) + 3 * row) % 4;
        if (back == TallBack::bridge && row > crest)
            height -= 10 + 3 * (row - crest);
        map.attributes[i].height = static_cast<uint8_t>(height);
    }
    // Each column of a tile has its own colour.
    for (std::size_t i = 0; i < map.tile_palette_indices.size(); ++i)
        map.tile_palette_indices[i] = static_cast<uint8_t>(wide_first_colour + i % tile_edge);
    auto& in = fixture.inputs;
    in.clip_width = 640;
    in.clip_height = 480;
    in.clip_projection = {-1, 0, 0, 160, 0, -0.5F, -1, 400, 0, 1, -0.5F, 0};
    OA_CHECK(live::build(in, fixture.scene, fixture.error));
    const auto& scene = fixture.scene;
    // The middle of the second tile, where cells of the height map meet.
    constexpr float seam = 48;
    constexpr int32_t painted = 16;
    std::map<float, int32_t> columns;
    bool joined = true, near = true;
    for (std::size_t i = 0; i < scene.terrain_vertex_count; ++i) {
        const auto& point = scene.vertices[i];
        if (point.x != seam || point.height <= 0 || point.height >= (crest - foot) * rise)
            continue;
        const auto x = static_cast<uint32_t>(point.u * scene.texture_width);
        // A point on the tile's lower edge samples its last row.
        const auto y = static_cast<uint32_t>(
            std::min(point.v * scene.texture_height, point.terrain_y + tile_edge - 1)
        );
        const auto offset = (static_cast<std::size_t>(y) * scene.texture_width + x) * 4;
        const int32_t column = 255 - scene.texture_rgba.at(offset + 1);
        const auto [held, first] = columns.try_emplace(point.height, column);
        joined &= first || std::abs(held->second - column) <= 1;
        near &= std::abs(column - painted) <= cell_edge / 2 + 1;
    }
    std::set<int32_t> walked;
    for (const auto& [height, column] : columns)
        walked.insert(column);
    OA_CHECK(joined);
    OA_CHECK(near);
    if (back == TallBack::hillside)
        OA_CHECK(walked.size() >= 8);
    else
        OA_CHECK(walked == std::set<int32_t>{painted});
}

/// Checks that the ground a fixture's scene drew covers the whole map, seen
/// from straight above, with no hole.
void check_whole_ground(const Fixture& fixture) {
    const auto& map = fixture.map;
    const float last_row = static_cast<float>(map.attribute_height) * cell_edge;
    float covered = 0;
    for (std::size_t i = 0; i < fixture.scene.terrain_vertex_count; i += 3) {
        const auto* v = &fixture.scene.vertices[i];
        if (std::max({v[0].z, v[1].z, v[2].z}) <= last_row)
            covered +=
                std::abs(
                    (v[1].x - v[0].x) * (v[2].z - v[0].z) - (v[2].x - v[0].x) * (v[1].z - v[0].z)
                ) /
                2;
    }
    // The map's height samples end one cell short of its last row.
    const float ground =
        static_cast<float>(map.attribute_width) * cell_edge * (last_row - cell_edge);
    OA_CHECK(std::abs(covered - ground) < 1);
}

/// Snow lies at the foot of a tall dark bank. The bank's art folds within the
/// rock and does not take the snow up with it again and again: going up, the
/// colour changes from snow to rock once. Nor does the art walk along the bank
/// into snow that lies higher beside it. When the art of the same map changes,
/// the ground follows it as a scene that never held the old art draws it.
void bank_leaves_snow_at_its_foot() {
    Fixture fixture;
    wide_terrain(fixture, 4, 14);
    auto& map = fixture.map;
    constexpr int32_t foot = 8;
    constexpr int32_t rise = 20;
    constexpr int32_t crest = 18;
    for (std::size_t i = 0; i < map.attributes.size(); ++i) {
        const auto row = static_cast<int32_t>(i / map.attribute_width);
        const auto column = static_cast<int32_t>(i % map.attribute_width);
        int32_t height = (std::clamp(row, foot, crest) - foot) * rise;
        if (row > foot && row < crest)
            height += (5 * column + 3 * row) % 4;
        map.attributes[i].height = static_cast<uint8_t>(height);
    }
    constexpr uint8_t rock = wide_first_colour, snow = wide_first_colour + 1;
    for (std::size_t channel = 0; channel < 3; ++channel) {
        fixture.palette[rock * oa::palette_entry_bytes + channel] = 50;
        fixture.palette[snow * oa::palette_entry_bytes + channel] = 240;
    }
    fixture.set_gray_table();
    // The rise is painted on rows 128..188.
    const auto paint = [&](std::size_t last_snow) {
        for (std::size_t i = 0; i < map.tile_palette_indices.size(); ++i) {
            const auto tile_row = i / (tile_edge * tile_edge * map.tile_width);
            const auto row = tile_row * tile_edge + i / tile_edge % tile_edge;
            map.tile_palette_indices[i] = row <= last_snow ? snow : rock;
        }
    };
    auto& in = fixture.inputs;
    in.clip_width = 640;
    in.clip_height = 480;
    in.clip_projection = {-1, 0, 0, 160, 0, -0.5F, -1, 400, 0, 1, -0.5F, 0};
    for (const std::size_t last_snow : {140, 150}) {
        paint(last_snow);
        OA_CHECK(live::build(in, fixture.scene, fixture.error));
        const auto& scene = fixture.scene;
        for (const float seam : {32.0F, 48.0F, 64.0F, 80.0F}) {
            std::map<float, bool> snowy;
            for (std::size_t i = 0; i < scene.terrain_vertex_count; ++i) {
                const auto& point = scene.vertices[i];
                if (point.x != seam || point.height <= 0 || point.height >= (crest - foot) * rise)
                    continue;
                const auto x = static_cast<uint32_t>(point.terrain_x);
                const auto y = static_cast<uint32_t>(
                    std::min(point.v * scene.texture_height, point.terrain_y + tile_edge - 1)
                );
                const auto offset = (static_cast<std::size_t>(y) * scene.texture_width + x) * 4;
                snowy.try_emplace(point.height, scene.texture_rgba.at(offset) > 128);
            }
            int32_t changes = 0;
            for (auto point = snowy.begin(); std::next(point) != snowy.end(); ++point)
                changes += point->second != std::next(point)->second;
            OA_CHECK(snowy.size() > 20);
            OA_CHECK(snowy.begin()->second && !snowy.rbegin()->second);
            OA_CHECK(changes == 1);
        }
        live::Scene fresh;
        OA_CHECK(live::build(in, fresh, fixture.error));
        const auto art = [](const live::Scene& drawn) {
            std::vector<std::array<float, 5>> points;
            for (const auto& v : std::span(drawn.vertices).first(drawn.terrain_vertex_count))
                points.push_back(
                    {v.x,
                     v.height,
                     v.z,
                     v.u * drawn.texture_width - v.terrain_x,
                     v.v * drawn.texture_height - v.terrain_y}
                );
            return points;
        };
        OA_CHECK(art(scene) == art(fresh));
        check_whole_ground(fixture);
    }
    constexpr float seam = 48;
    // Snow up the whole bank, to four pixels from where two cells meet.
    for (std::size_t i = 0; i < map.tile_palette_indices.size(); ++i) {
        const auto column =
            i / (tile_edge * tile_edge) % map.tile_width * tile_edge + i % tile_edge;
        map.tile_palette_indices[i] = static_cast<float>(column) < seam - 4 ? snow : rock;
    }
    OA_CHECK(live::build(in, fixture.scene, fixture.error));
    const auto& scene = fixture.scene;
    int32_t points = 0;
    for (std::size_t i = 0; i < scene.terrain_vertex_count; ++i) {
        const auto& point = scene.vertices[i];
        if (point.x != seam || point.height <= 0 || point.height >= (crest - foot) * rise)
            continue;
        const auto x = static_cast<uint32_t>(point.u * scene.texture_width);
        const auto y = static_cast<uint32_t>(point.terrain_y);
        const auto offset = (static_cast<std::size_t>(y) * scene.texture_width + x) * 4;
        OA_CHECK(scene.texture_rgba.at(offset) < 128);
        ++points;
    }
    OA_CHECK(points > 20);
}

/// The grass at the foot of a very steep bank is a little darker than the rest.
/// Shades so near each other are no border, but the change between them shows
/// once too, and not as rows of dark lines.
void bank_shows_a_faint_change_once() {
    Fixture fixture;
    wide_terrain(fixture, 4, 14);
    auto& map = fixture.map;
    constexpr int32_t foot = 8;
    constexpr int32_t rise = 28;
    constexpr int32_t crest = 15;
    for (std::size_t i = 0; i < map.attributes.size(); ++i) {
        const auto row = static_cast<int32_t>(i / map.attribute_width);
        const auto column = static_cast<int32_t>(i % map.attribute_width);
        int32_t height = (std::clamp(row, foot, crest) - foot) * rise;
        if (row > foot && row < crest)
            height += (5 * column + 3 * row) % 4;
        map.attributes[i].height = static_cast<uint8_t>(height);
    }
    constexpr uint8_t grass = wide_first_colour, dark = wide_first_colour + 1;
    for (std::size_t channel = 0; channel < 3; ++channel) {
        fixture.palette[grass * oa::palette_entry_bytes + channel] = 50;
        fixture.palette[dark * oa::palette_entry_bytes + channel] = 34;
    }
    fixture.set_gray_table();
    // The rise is painted on rows 128..142.
    for (std::size_t i = 0; i < map.tile_palette_indices.size(); ++i) {
        const auto tile_row = i / (tile_edge * tile_edge * map.tile_width);
        const auto row = tile_row * tile_edge + i / tile_edge % tile_edge;
        map.tile_palette_indices[i] = row < 135 ? dark : grass;
    }
    auto& in = fixture.inputs;
    in.clip_width = 640;
    in.clip_height = 480;
    in.clip_projection = {-1, 0, 0, 160, 0, -0.5F, -1, 400, 0, 1, -0.5F, 0};
    OA_CHECK(live::build(in, fixture.scene, fixture.error));
    const auto& scene = fixture.scene;
    std::map<float, bool> darker;
    for (std::size_t i = 0; i < scene.terrain_vertex_count; ++i) {
        const auto& point = scene.vertices[i];
        if (point.x != 48 || point.height <= 0 || point.height >= (crest - foot) * rise)
            continue;
        const auto x = static_cast<uint32_t>(point.terrain_x);
        const auto y = static_cast<uint32_t>(
            std::min(point.v * scene.texture_height, point.terrain_y + tile_edge - 1)
        );
        const auto offset = (static_cast<std::size_t>(y) * scene.texture_width + x) * 4;
        darker.try_emplace(point.height, scene.texture_rgba.at(offset) < 42);
    }
    int32_t changes = 0;
    for (auto point = darker.begin(); std::next(point) != darker.end(); ++point)
        changes += point->second != std::next(point)->second;
    OA_CHECK(darker.size() > 20);
    OA_CHECK(darker.begin()->second && !darker.rbegin()->second);
    // It may waver once where the two shades meet.
    OA_CHECK(changes <= 3);
}

/// Where the walk along a bank folds a sliver of art flat onto the edge of a
/// tile, the ground there is drawn all the same: no hole shows in the bank.
void walked_bank_is_whole() {
    for (uint32_t bank = 0; bank < 8; ++bank) {
        Fixture fixture;
        wide_terrain(fixture, 4, 14);
        auto& map = fixture.map;
        uint32_t uneven = bank;
        for (std::size_t i = 0; i < map.attributes.size(); ++i) {
            const auto row = static_cast<int32_t>(i / map.attribute_width);
            uneven = uneven * 1103515245 + 12345;
            const auto rough = static_cast<int32_t>(uneven >> 16) % 24;
            map.attributes[i].height = static_cast<uint8_t>(
                row > 8 && row < 18 ? (row - 8) * 18 + rough
                : row < 18          ? 0
                                    : 200
            );
        }
        auto& in = fixture.inputs;
        in.clip_width = 640;
        in.clip_height = 480;
        in.clip_projection = {-1, 0, 0, 160, 0, -0.5F, -1, 400, 0, 1, -0.5F, 0};
        OA_CHECK(live::build(in, fixture.scene, fixture.error));
        check_whole_ground(fixture);
    }
}

/// A single point above all four shoulders of a Jungle Hunt hill
/// cannot pull a spike out of the rock.
void isolated_summit() {
    Fixture fixture;
    wide_terrain(fixture, 4, 12);
    constexpr std::array<uint8_t, 9> summit{139, 158, 121, 150, 174, 133, 142, 154, 123};
    for (std::size_t i = 0; i < summit.size(); ++i)
        fixture.map.attributes[(10 + i / 3) * fixture.map.attribute_width + 2 + i % 3].height =
            summit[i];
    auto& in = fixture.inputs;
    in.clip_projection = {-1, 0, 0, 160, 0, -0.5F, -1, 480, 0, 1, -0.5F, 0};
    OA_CHECK(live::build(in, fixture.scene, fixture.error));
    const auto top = drawn_ground(fixture.scene, 3 * cell_edge, 11 * cell_edge);
    OA_CHECK(top && *top == summit[1]);
    in.clip_projection = {1, 0, 0, 0, 0, -0.5F, 1, 0, 0, 1, 0.5F, 0};
    OA_CHECK(live::build(in, fixture.scene, fixture.error));
    const auto straight = drawn_ground(fixture.scene, 3 * cell_edge, 11 * cell_edge);
    OA_CHECK(straight && *straight == summit[4]);
}

/// The last painted row continues under high ground, up to the end of sight.
void high_map_edge() {
    Fixture fixture;
    wide_terrain(fixture, 4, 12);
    auto& in = fixture.inputs;
    in.clip_width = 640;
    in.clip_height = 480;
    in.clip_projection = {-1, 0, 0, 160, 0, -0.5F, -1, 480, 0, 1, -0.5F, 0};
    // Mana Quarry's lower edge, with two rows of sight above the map.
    constexpr std::array<uint8_t, 8> heights{200, 200, 223, 240, 237, 220, 203, 200};
    for (std::size_t i = 0; i < fixture.map.attributes.size(); ++i)
        fixture.map.attributes[i].height = heights[i % heights.size()];
    std::array<uint16_t, 40> mapped;
    mapped.fill(viewer_bit);
    in.sight.mapping = true;
    in.sight.player_bits = mapped;
    in.sight.width = 4;
    in.sight.height = 10;
    OA_CHECK(live::build(in, fixture.scene, fixture.error));
    float edge = 0;
    bool level = true;
    for (const auto& v : fixture.scene.vertices) {
        const float painted = v.z - v.height * 0.5F;
        if (v.terrain_known > 0) {
            edge = std::max(edge, painted);
            if (painted == 0 || painted == in.sight.height * tile_edge)
                level &= v.height == heights.front();
        }
    }
    OA_CHECK(level);
    OA_CHECK(std::abs(edge - in.sight.height * tile_edge) < tolerance);

    // A steep rise two columns over cuts the right triangle into
    // strips. The adjoining triangle keeps one straight edge.
    for (std::size_t i = 0; i < fixture.map.attributes.size(); ++i) {
        const auto row = i / fixture.map.attribute_width;
        const auto column = i % fixture.map.attribute_width;
        fixture.map.attributes[i].height = row < 21 || row == 23 ? 200 : column >= 5 ? 236 : 212;
    }
    OA_CHECK(live::build(in, fixture.scene, fixture.error));
    // At x 48, z 320..336 and heights 200..212 span painted rows
    // 220..230. Compare both sides before the tile ends at row 224.
    constexpr float probe = 222;
    int sides = 0;
    float low = 255, high = 0;
    for (std::size_t i = 0; i < fixture.scene.terrain_vertex_count; i += 3) {
        for (std::size_t n = 0; n < 3; ++n) {
            const auto& a = fixture.scene.vertices[i + n];
            const auto& b = fixture.scene.vertices[i + (n + 1) % 3];
            if (a.x != 48 || b.x != 48)
                continue;
            const float y0 = a.z - a.height * 0.5F, y1 = b.z - b.height * 0.5F;
            if (std::min(y0, y1) >= probe || std::max(y0, y1) < probe)
                continue;
            const float height = std::lerp(a.height, b.height, (probe - y0) / (y1 - y0));
            ++sides;
            low = std::min(low, height);
            high = std::max(high, height);
        }
    }
    OA_CHECK(sides == 2);
    OA_CHECK(std::abs(high - low) < tolerance);
}

/// Moving from one side of a road to the other keeps every tile's grain
/// when the whole picture fits at the installed resolution.
void moving_ground_detail() {
    Fixture fixture;
    wide_terrain(fixture, 40, 20);
    auto& in = fixture.inputs;
    in.tiles_hold_while_moving = true;
    in.clip_width = 640;
    in.clip_height = 480;
    in.clip_projection = {-1, 0, 0, 640, 0, -0.5F, -1, 480, 0, 1, -0.5F, 0};
    OA_CHECK(live::build(in, fixture.scene, fixture.error));
    in.clip_projection[3] += 480;
    OA_CHECK(live::build(in, fixture.scene, fixture.error));
    float least = tile_edge;
    float most = 0;
    for (const auto& v : fixture.scene.vertices) {
        least = std::min(least, v.terrain_size);
        most = std::max(most, v.terrain_size);
    }
    OA_CHECK(least == tile_edge);
    OA_CHECK(least == most);
}

/// A wide, low view of a map with more distinct tiles than the atlas holds
/// in full squares: the frame builds, the tiles nearest the camera in full
/// squares and the rest smaller, each sampled as its own colour; a view
/// whose tiles fit keeps them all in full squares.
void terrain_wider_than_atlas() {
    constexpr uint8_t first_colour = wide_first_colour;
    constexpr uint32_t colours = wide_colours;
    const auto check_view =
        [&](uint32_t across, uint32_t down, float expected_largest, float expected_smallest) {
            Fixture fixture;
            wide_terrain(fixture, across, down);
            OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
            OA_CHECK(fixture.error.empty());
            OA_CHECK(!fixture.scene.out_of_room);
            OA_CHECK(fixture.scene.terrain_vertex_count != 0);
            float largest = 0;
            float smallest = 64;
            float nearest_small = -1;
            float furthest_large = std::numeric_limits<float>::infinity();
            for (std::size_t first = 0; first + 2 < fixture.scene.terrain_vertex_count;
                 first += 3) {
                const auto& vertex = fixture.scene.vertices[first];
                const float size = vertex.terrain_size;
                OA_CHECK(size == 32 || size == 16 || size == 8 || size == 4);
                OA_CHECK(
                    vertex.terrain_x + 2 * size <= fixture.scene.texture_width &&
                    vertex.terrain_y + 2 * size <= fixture.scene.texture_height
                );
                largest = std::max(largest, size);
                smallest = std::min(smallest, size);
                const float z = (vertex.z + fixture.scene.vertices[first + 1].z +
                                 fixture.scene.vertices[first + 2].z) /
                                3;
                if (size == expected_largest)
                    furthest_large = std::min(furthest_large, z);
                else
                    nearest_small = std::max(nearest_small, z);
                // Every tile is one colour, whatever square it was packed into.
                const auto column = static_cast<uint32_t>(
                                        vertex.x + fixture.scene.vertices[first + 1].x +
                                        fixture.scene.vertices[first + 2].x
                                    ) /
                                    3 / tile_edge;
                const auto row = static_cast<uint32_t>(z) / tile_edge;
                const auto tile = static_cast<std::size_t>(row) * across + column;
                const auto entry = (first_colour + tile % colours) * oa::palette_entry_bytes;
                const auto sampled = triangle_color(fixture.scene, first);
                for (std::size_t channel = 0; channel < 3; ++channel)
                    OA_CHECK(sampled[channel] == fixture.palette[entry + channel]);
            }
            OA_CHECK(largest == expected_largest && smallest == expected_smallest);
            // The larger squares go to the nearest tiles.
            if (expected_largest != expected_smallest)
                OA_CHECK(nearest_small <= furthest_large + tile_edge);
            // The next frame over the same ground finds every tile packed.
            const auto revision = fixture.scene.texture_revision;
            OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
            OA_CHECK(fixture.scene.texture_revision == revision);
        };
    // 6400 tiles: the nearest in full squares and the rest in half ones.
    check_view(80, 80, 32, 16);
    // 16384 tiles, more than half squares hold: half and quarter squares.
    check_view(128, 128, 16, 8);
    // 1600 tiles fit in full squares, and every one is packed so.
    check_view(40, 40, 32, 32);
}

/// A wide view whose terrain and other materials do not fit even an emptied
/// atlas at its largest gives its terrain half the room. The next frame over
/// as many tiles starts in that room, and so finds every tile and material
/// where the last frame packed them: nothing is packed, the atlas is not
/// emptied, and the ground is the one the last frame drew. A frame over a
/// different number of tiles, as after a zoom, plans from the whole room
/// again and draws the ground a new scene draws for its view.
void terrain_room_remembered() {
    // A material as tall as a quarter of the atlas: the rows the terrain's
    // whole room leaves the other materials cannot hold it.
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = 8;
    frame.height = 1024;
    frame.pixels.assign(static_cast<std::size_t>(frame.width) * frame.height, alternate_index);
    frame.coverage.assign(frame.pixels.size(), 1);
    const auto view = [&](Fixture& fixture, uint32_t across, uint32_t down) {
        wide_terrain(fixture, 80, 80);
        fixture.inputs.right = static_cast<int32_t>(across) * tile_edge;
        fixture.inputs.bottom = static_cast<int32_t>(down) * tile_edge;
        fixture.draws.sprites.clear();
        fixture.draws.sprites.push_back({&frame, {8, 8}});
    };
    const auto ground = [](const live::Scene& scene) {
        return std::vector<oa::app::renderer_live_gpu::Vertex>(
            scene.vertices.begin(),
            scene.vertices.begin() + static_cast<std::ptrdiff_t>(scene.terrain_vertex_count)
        );
    };
    const auto same = [](const auto& a, const auto& b) {
        return a.size() == b.size() &&
               std::memcmp(a.data(), b.data(), a.size() * sizeof(a.front())) == 0;
    };
    Fixture fixture;
    view(fixture, 80, 80);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(!fixture.scene.out_of_room);
    OA_CHECK(fixture.scene.texture_width == 4096);
    const auto first = ground(fixture.scene);
    OA_CHECK(!first.empty());
    // The tall picture leaves some tiles short of a full square. The nearest
    // keep full squares, and the ground is not cut to the smallest ones.
    const auto full = std::count_if(first.begin(), first.end(), [](const auto& vertex) {
        return vertex.terrain_size == 32;
    });
    OA_CHECK(full != 0 && full < static_cast<std::ptrdiff_t>(first.size()));
    for (int frames = 0; frames < 2; ++frames) {
        const auto revision = fixture.scene.texture_revision;
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(fixture.scene.texture_revision == revision);
        OA_CHECK(fixture.scene.atlas_update.first_row == 0);
        OA_CHECK(fixture.scene.atlas_update.end_row == 0);
        OA_CHECK(same(ground(fixture.scene), first));
    }
    // Zoomed in: fewer tiles. The frame plans afresh, empties the atlas and
    // draws what a new scene does; the frame after it keeps all of it.
    view(fixture, 60, 60);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    Fixture fresh;
    view(fresh, 60, 60);
    OA_CHECK(live::build(fresh.inputs, fresh.scene, fresh.error));
    OA_CHECK(same(ground(fixture.scene), ground(fresh.scene)));
    // Emptied for the frame: it writes and uploads the rows a new scene does.
    OA_CHECK(fixture.scene.atlas_update.first_row == 0);
    OA_CHECK(fixture.scene.atlas_update.end_row == fresh.scene.atlas_update.end_row);
    const auto zoomed = fixture.scene.texture_revision;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.texture_revision == zoomed);
    OA_CHECK(same(ground(fixture.scene), ground(fresh.scene)));

    // A scroll that takes a few tiles fewer or more keeps the atlas it has.
    Fixture scrolled;
    view(scrolled, 80, 80);
    OA_CHECK(live::build(scrolled.inputs, scrolled.scene, scrolled.error));
    for (const uint32_t down : {79U, 80U, 78U, 80U}) {
        const auto packed = scrolled.scene.next_y;
        view(scrolled, 80, down);
        OA_CHECK(live::build(scrolled.inputs, scrolled.scene, scrolled.error));
        OA_CHECK(scrolled.scene.next_y >= packed);
        OA_CHECK(
            scrolled.scene.atlas_update.first_row != 0 || scrolled.scene.atlas_update.end_row == 0
        );
    }
}

/// Counts ground vertices whose tile is packed at one map pixel per texel.
std::ptrdiff_t full_ground_texels(const live::Scene& scene) {
    return std::count_if(
        scene.vertices.begin(),
        scene.vertices.begin() + static_cast<std::ptrdiff_t>(scene.terrain_vertex_count),
        [](const auto& vertex) { return vertex.terrain_size == 32; }
    );
}

/// Rows kept for a frame's own materials must not cut a ground that still
/// fits the atlas once those rows are given up. Half the atlas is what a
/// crowded frame keeps (maximum_atlas_edge / 2). The yard is 40 by 64
/// distinct tiles: 2560 full squares, 2560 rows, which do not fit in the
/// 2048 rows left beside that reservation and do fit in the whole atlas.
void reserved_rows_keep_full_ground() {
    Fixture fixture;
    wide_terrain(fixture, 40, 64);
    fixture.scene.texture_width = fixture.scene.texture_height = 4096;
    fixture.scene.frame_rows = 2048;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(!fixture.scene.out_of_room);
    OA_CHECK(fixture.scene.terrain_vertex_count != 0);
    OA_CHECK(
        full_ground_texels(fixture.scene) ==
        static_cast<std::ptrdiff_t>(fixture.scene.terrain_vertex_count)
    );
    const auto revision = fixture.scene.texture_revision;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.texture_revision == revision);
    OA_CHECK(
        full_ground_texels(fixture.scene) ==
        static_cast<std::ptrdiff_t>(fixture.scene.terrain_vertex_count)
    );
}

/// A crowded view reduces the ground. Once the tall material is gone, the
/// rows it kept are given back and the ground is the one a new scene draws
/// for the same tiles.
void terrain_detail_returns() {
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = 8;
    frame.height = 1024;
    frame.pixels.assign(static_cast<std::size_t>(frame.width) * frame.height, alternate_index);
    frame.coverage.assign(frame.pixels.size(), 1);
    const auto sizes = [](const live::Scene& scene) {
        std::vector<float> result;
        for (std::size_t index = 0; index < scene.terrain_vertex_count; ++index)
            result.push_back(scene.vertices[index].terrain_size);
        return result;
    };
    Fixture crowded;
    wide_terrain(crowded, 80, 80);
    crowded.draws.sprites.push_back({&frame, {8, 8}});
    OA_CHECK(live::build(crowded.inputs, crowded.scene, crowded.error));
    OA_CHECK(!crowded.scene.out_of_room);
    const auto reduced = full_ground_texels(crowded.scene);
    OA_CHECK(reduced != 0);
    OA_CHECK(reduced < static_cast<std::ptrdiff_t>(crowded.scene.terrain_vertex_count));
    crowded.draws.sprites.clear();
    OA_CHECK(live::build(crowded.inputs, crowded.scene, crowded.error));
    OA_CHECK(live::build(crowded.inputs, crowded.scene, crowded.error));
    Fixture fresh;
    wide_terrain(fresh, 80, 80);
    OA_CHECK(live::build(fresh.inputs, fresh.scene, fresh.error));
    OA_CHECK(sizes(crowded.scene) == sizes(fresh.scene));
    OA_CHECK(full_ground_texels(crowded.scene) > reduced);
}

/// Pictures already packed under the ground take rows the next frame must
/// leave them. 48 by 64 distinct tiles are 3072 full squares, 3072 rows,
/// which fit the atlas by area and do not fit beside a picture of 1200
/// rows. The frame before, over fewer tiles, packed that picture, so this
/// frame plans the ground in the rows that remain: most tiles stay at one
/// map pixel per texel. Halving the whole ground would leave about a third.
void picture_rows_keep_ground_detail() {
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = 8;
    frame.height = 1200;
    frame.pixels.assign(static_cast<std::size_t>(frame.width) * frame.height, alternate_index);
    frame.coverage.assign(frame.pixels.size(), 1);
    Fixture fixture;
    wide_terrain(fixture, 20, 32);
    fixture.draws.sprites.push_back({&frame, {8, 8}});
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(!fixture.scene.out_of_room);
    OA_CHECK(fixture.scene.material_rows >= 1200);
    wide_terrain(fixture, 48, 64);
    fixture.draws.sprites.clear();
    fixture.draws.sprites.push_back({&frame, {8, 8}});
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(!fixture.scene.out_of_room);
    OA_CHECK(fixture.scene.texture_width == 4096);
    const auto vertices = static_cast<std::ptrdiff_t>(fixture.scene.terrain_vertex_count);
    const auto full = full_ground_texels(fixture.scene);
    OA_CHECK(full > vertices * 4 / 5);
    OA_CHECK(full < vertices);
}

/// A picture the shelf cannot place on the rows already taken is not the
/// whole atlas. Reporting it so made the ground plan ignore those rows, fill
/// the atlas and pack the pictures coarse. Three copies of one picture fill
/// two rows of the atlas and leave the third short. The picture is packed
/// once, so the ground is planned beside that one row. The yard is the 48 by
/// 64 of picture_rows_keep_ground_detail: every tile full, and this picture,
/// do not both fit. The picture stays at its own edges, and some tiles stay
/// at one map pixel per texel.
void picture_rows_leave_the_ground_its_edges() {
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = 4096;
    frame.height = 1500;
    frame.pixels.assign(static_cast<std::size_t>(frame.width) * frame.height, alternate_index);
    frame.coverage.assign(frame.pixels.size(), 1);
    Fixture fixture;
    wide_terrain(fixture, 48, 64);
    // Wider than the atlas a scene starts in. The count and the pack both
    // use the atlas at its largest.
    fixture.scene.texture_width = fixture.scene.texture_height = 4096;
    fixture.draws.sprites.push_back({&frame, {8, 8}});
    fixture.draws.sprites.push_back({&frame, {8, 8}});
    fixture.draws.sprites.push_back({&frame, {8, 8}});
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(!fixture.scene.out_of_room);
    OA_CHECK(fixture.scene.coarseness == 0);
    OA_CHECK(fixture.scene.material_rows >= 1500);
    OA_CHECK(full_ground_texels(fixture.scene) > 0);
}

/// While the player's camera moves, a tile keeps its square while that is
/// at most one size smaller than the plan gives it, and a tile new to the
/// view is packed one size smaller than the plan's larger squares, which it
/// keeps however near it comes; once the camera has stood still long
/// enough, every tile takes the plan's square again. A recording's camera
/// packs every tile into the plan's square.
void terrain_held_while_moving() {
    // Each terrain triangle's tile detail.
    const auto sizes = [](const live::Scene& scene) {
        std::vector<float> result;
        for (std::size_t first = 0; first + 2 < scene.terrain_vertex_count; first += 3)
            result.push_back(scene.vertices[first].terrain_size);
        return result;
    };
    // A picture as large as the view, nearest at the map's foot, or at its
    // head; the depth's offset moves the camera without changing the plan.
    const auto view = [](Fixture& fixture, uint32_t columns, bool head, float offset, bool hold) {
        fixture.inputs.right = static_cast<int32_t>(columns) * tile_edge;
        fixture.inputs.clip_width = fixture.inputs.clip_height = 64;
        fixture.inputs.clip_projection[10] = head ? -1.0F : 1.0F;
        fixture.inputs.clip_projection[11] = offset;
        fixture.inputs.tiles_hold_while_moving = hold;
    };
    // The tile detail a new scene draws the view in.
    const auto planned = [&](uint32_t columns, bool head, float offset) {
        Fixture fresh;
        wide_terrain(fresh, 80, 80);
        view(fresh, columns, head, offset, true);
        OA_CHECK(live::build(fresh.inputs, fresh.scene, fresh.error));
        return sizes(fresh.scene);
    };
    // The first view's tiles all fit full squares; the wider view's nearest
    // take full squares and the rest half ones, and its tiles new to the
    // view are packed in half ones while the camera moves.
    constexpr uint32_t first_columns = 40;
    const auto wider = planned(80, false, 1);
    for (const bool hold : {true, false}) {
        Fixture moving;
        wide_terrain(moving, 80, 80);
        view(moving, first_columns, false, 0, hold);
        OA_CHECK(live::build(moving.inputs, moving.scene, moving.error));
        for (const float size : sizes(moving.scene))
            OA_CHECK(size == 32);
        view(moving, 80, false, 1, hold);
        OA_CHECK(live::build(moving.inputs, moving.scene, moving.error));
        const auto moved = sizes(moving.scene);
        OA_CHECK(moved.size() == wider.size() && !moved.empty());
        bool larger_planned = false;
        for (std::size_t triangle = 0; triangle < moved.size() && moved.size() == wider.size();
             ++triangle) {
            const auto* vertex = &moving.scene.vertices[triangle * 3];
            const bool new_tile =
                (vertex[0].x + vertex[1].x + vertex[2].x) / 3 > first_columns * tile_edge;
            if (new_tile && hold)
                OA_CHECK(moved[triangle] == 16);
            else
                OA_CHECK(moved[triangle] >= wider[triangle]);
            larger_planned |= new_tile && wider[triangle] == 32;
        }
        OA_CHECK(larger_planned);
    }
    // Nearest at the head now: the plan gives the head's tiles the full
    // squares the foot's had. A moving camera keeps every tile where it is
    // until it has stood still for ten frames.
    const auto head = planned(80, true, 2);
    for (const bool hold : {true, false}) {
        Fixture moving;
        wide_terrain(moving, 80, 80);
        view(moving, 80, false, 1, hold);
        OA_CHECK(live::build(moving.inputs, moving.scene, moving.error));
        OA_CHECK(sizes(moving.scene) == wider);
        view(moving, 80, true, 2, hold);
        auto revision = moving.scene.texture_revision;
        OA_CHECK(live::build(moving.inputs, moving.scene, moving.error));
        if (!hold) {
            OA_CHECK(moving.scene.texture_revision != revision);
            continue;
        }
        OA_CHECK(moving.scene.texture_revision == revision);
        OA_CHECK(sizes(moving.scene) == wider);
        for (int frame = 1; frame < 10; ++frame) {
            OA_CHECK(live::build(moving.inputs, moving.scene, moving.error));
            OA_CHECK(moving.scene.texture_revision == revision);
        }
        OA_CHECK(live::build(moving.inputs, moving.scene, moving.error));
        OA_CHECK(moving.scene.texture_revision != revision);
        const auto settled = sizes(moving.scene);
        OA_CHECK(settled.size() == head.size());
        for (std::size_t triangle = 0; triangle < settled.size() && settled.size() == head.size();
             ++triangle)
            OA_CHECK(settled[triangle] >= head[triangle]);
        revision = moving.scene.texture_revision;
        OA_CHECK(live::build(moving.inputs, moving.scene, moving.error));
        OA_CHECK(moving.scene.texture_revision == revision);
    }
}

/// A moving camera's view that comes nearer packs every tile its ground
/// draws in at least the square it packs a new one into, those it packed
/// smaller in the wider view too. The tiles would else outgrow their squares
/// one after another, and each have the whole ground drawn again.
void terrain_outgrown_while_moving() {
    Fixture moving;
    wide_terrain(moving, 160, 160);
    const auto view = [&](uint32_t columns, float offset) {
        moving.inputs.right = static_cast<int32_t>(columns) * tile_edge;
        moving.inputs.clip_width = moving.inputs.clip_height = 64;
        moving.inputs.clip_projection[10] = 1;
        moving.inputs.clip_projection[11] = offset;
        moving.inputs.tiles_hold_while_moving = true;
        OA_CHECK(live::build(moving.inputs, moving.scene, moving.error));
    };
    const auto smallest_size = [&] {
        float smallest = tile_edge;
        for (std::size_t vertex = 0; vertex < moving.scene.terrain_vertex_count; ++vertex)
            smallest = std::min(smallest, moving.scene.vertices[vertex].terrain_size);
        return smallest;
    };
    // More tiles than fit half squares: the farthest take quarter ones.
    view(160, 0);
    OA_CHECK(smallest_size() == 8);
    // Few enough for half squares and, nearest, full ones.
    view(40, 1);
    OA_CHECK(moving.scene.terrain_vertex_count > 0);
    OA_CHECK(smallest_size() == 16);
    // No tile outgrows its square as the camera moves on.
    const auto revision = moving.scene.texture_revision;
    view(40, 2);
    OA_CHECK(moving.scene.texture_revision == revision);
}

/// Tells whether the squares of a scene's terrain materials and its spare
/// terrain squares lie in its atlas apart from one another, each on the
/// smallest square's grid, and whether every split square whose quarters
/// are all spare has been made whole again.
bool terrain_squares_apart(const live::Scene& scene) {
    constexpr uint32_t smallest = 8;
    const uint32_t across = scene.texture_width / smallest;
    std::vector<uint8_t> taken(static_cast<std::size_t>(across) * scene.texture_height / smallest);
    bool apart = true;
    const auto take = [&](const live::AtlasRect& square) {
        if (square.x % smallest != 0 || square.y % smallest != 0 ||
            square.x + square.width > scene.texture_width ||
            square.y + square.height > scene.texture_height) {
            apart = false;
            return;
        }
        for (uint32_t y = square.y / smallest; y < (square.y + square.height) / smallest; ++y)
            for (uint32_t x = square.x / smallest; x < (square.x + square.width) / smallest; ++x)
                apart = taken[static_cast<std::size_t>(y) * across + x]++ == 0 && apart;
    };
    for (const auto& [key, material] : scene.terrain_materials)
        take(material.rectangle);
    for (const auto& spare : scene.spare_terrain_squares)
        for (const auto& square : spare)
            take(square);
    for (const auto& [key, quarters] : scene.split_terrain_squares)
        apart = apart && quarters != 0b1111;
    return apart;
}

/// A tile whose art changes is packed again into the square it leaves: the
/// atlas fills no further however often it changes.
void terrain_square_given_back() {
    Fixture fixture;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.terrain_materials.size() == 1);
    const auto square = fixture.scene.terrain_materials.begin()->second.rectangle;
    const auto next_x = fixture.scene.next_x;
    const auto next_y = fixture.scene.next_y;
    for (const uint8_t index : {alternate_index, ground_index, alternate_index}) {
        std::fill(
            fixture.map.tile_palette_indices.begin(), fixture.map.tile_palette_indices.end(), index
        );
        const auto revision = fixture.scene.texture_revision;
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(fixture.scene.texture_revision > revision);
        OA_CHECK(fixture.scene.terrain_materials.size() == 1);
        OA_CHECK(fixture.scene.terrain_materials.begin()->second.rectangle == square);
        OA_CHECK(fixture.scene.next_x == next_x && fixture.scene.next_y == next_y);
        const auto red = index == ground_index ? ground_color[0] : alternate_color[0];
        OA_CHECK(triangle_color(fixture.scene, 0)[0] == red);
    }
}

/// Zoomed in from a view of more tiles than full squares hold to one whose
/// tiles all fit in full squares, the atlas is not emptied: the tiles the
/// frame has not drawn give their squares back, the small squares are made
/// whole again, and the frame's tiles are packed in full squares in that
/// room. No two squares overlap, every tile samples its own colour, and the
/// frame after packs nothing.
void terrain_squares_given_back_whole() {
    constexpr uint32_t across = 128;
    Fixture fixture;
    wide_terrain(fixture, across, across);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.texture_width == 4096);
    OA_CHECK(terrain_squares_apart(fixture.scene));
    // An emptied atlas would be packed again from its first row.
    const auto rows = fixture.scene.next_y;
    fixture.inputs.right = fixture.inputs.bottom = 40 * tile_edge;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(!fixture.scene.out_of_room);
    OA_CHECK(fixture.scene.next_y >= rows);
    OA_CHECK(terrain_squares_apart(fixture.scene));
    OA_CHECK(!fixture.scene.spare_terrain_squares[0].empty());
    for (const auto& [key, material] : fixture.scene.terrain_materials)
        OA_CHECK(material.drawn == fixture.scene.terrain_passes);
    OA_CHECK(fixture.scene.terrain_vertex_count != 0);
    for (std::size_t first = 0; first + 2 < fixture.scene.terrain_vertex_count; first += 3) {
        const auto& a = fixture.scene.vertices[first];
        const auto& b = fixture.scene.vertices[first + 1];
        const auto& c = fixture.scene.vertices[first + 2];
        OA_CHECK(a.terrain_size == 32);
        const auto column = static_cast<uint32_t>(a.x + b.x + c.x) / 3 / tile_edge;
        const auto row = static_cast<uint32_t>(a.z + b.z + c.z) / 3 / tile_edge;
        const auto tile = static_cast<std::size_t>(row) * across + column;
        const auto entry = (wide_first_colour + tile % wide_colours) * oa::palette_entry_bytes;
        const auto sampled = triangle_color(fixture.scene, first);
        for (std::size_t channel = 0; channel < 3; ++channel)
            OA_CHECK(sampled[channel] == fixture.palette[entry + channel]);
    }
    const auto revision = fixture.scene.texture_revision;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.texture_revision == revision);
}

/// Ground too wide for the geometry budget is drawn from fewer height
/// samples: fewer triangles, each tile still sampling its own art, and the
/// samples kept at the simulation's heights.
void coarse_ground_far_out() {
    constexpr uint32_t across = 15;
    constexpr uint8_t first_colour = 1;
    const auto make = [&](live::Scene& scene,
                          std::string& error,
                          oa::formats::tnt::Map& map,
                          oa::PaletteBytes& palette,
                          live::TestInputs& inputs) {
        map.tile_width = map.tile_height = across;
        map.attribute_width = map.attribute_height = across * 2;
        map.tile_count = across * across;
        map.tile_indices.resize(static_cast<std::size_t>(across) * across);
        map.tile_palette_indices.resize(map.tile_indices.size() * tile_edge * tile_edge);
        for (std::size_t tile = 0; tile < map.tile_indices.size(); ++tile) {
            map.tile_indices[tile] = static_cast<uint16_t>(tile);
            std::fill_n(
                map.tile_palette_indices.begin() +
                    static_cast<std::ptrdiff_t>(tile * tile_edge * tile_edge),
                tile_edge * tile_edge,
                static_cast<uint8_t>(first_colour + tile)
            );
            const auto entry = (first_colour + tile) * oa::palette_entry_bytes;
            palette[entry] = static_cast<uint8_t>(tile);
            palette[entry + 1] = static_cast<uint8_t>(255 - tile);
            palette[entry + 2] = 40;
        }
        map.attributes.assign(
            static_cast<std::size_t>(map.attribute_width) * map.attribute_height, {}
        );
        for (uint32_t row = 0; row < map.attribute_height; ++row)
            for (uint32_t column = 0; column < map.attribute_width; ++column)
                map.attributes[static_cast<std::size_t>(row) * map.attribute_width + column]
                    .height = static_cast<uint8_t>((column * 3 + row * 5) % 40);
        inputs.sight.mapping = false;
        inputs.sight.line_of_sight = false;
        inputs.right = static_cast<int32_t>(across) * tile_edge;
        inputs.bottom = static_cast<int32_t>(across) * tile_edge;
        return live::build(inputs, scene, error);
    };
    Fixture fine;
    OA_CHECK(make(fine.scene, fine.error, fine.map, fine.palette, fine.inputs));
    Fixture coarse;
    coarse.scene.terrain_square_limit = 64;
    OA_CHECK(make(coarse.scene, coarse.error, coarse.map, coarse.palette, coarse.inputs));
    OA_CHECK(!coarse.scene.out_of_room);
    OA_CHECK(coarse.scene.terrain_vertex_count != 0);
    OA_CHECK(coarse.scene.terrain_vertex_count < fine.scene.terrain_vertex_count);
    bool sample_found = false;
    for (std::size_t first = 0; first + 2 < coarse.scene.terrain_vertex_count; first += 3) {
        const auto* vertex = &coarse.scene.vertices[first];
        OA_CHECK(vertex->terrain_size == 32);
        // A corner of a drawn square stands at the simulation's height.
        for (std::size_t corner = 0; corner < 3; ++corner) {
            const auto& point = vertex[corner];
            if (std::fmod(point.x, 64.0F) == 0 && std::fmod(point.z, 64.0F) == 0 &&
                point.x < across * tile_edge && point.z < across * tile_edge) {
                const auto column = static_cast<uint32_t>(point.x) / cell_edge;
                const auto row = static_cast<uint32_t>(point.z) / cell_edge;
                OA_CHECK(
                    point.height ==
                    coarse.map
                        .attributes
                            [static_cast<std::size_t>(row) * coarse.map.attribute_width + column]
                        .height
                );
                sample_found = true;
            }
        }
        const float x = (vertex[0].x + vertex[1].x + vertex[2].x) / 3;
        const float painted = (vertex[0].z - vertex[0].height * 0.5F + vertex[1].z -
                               vertex[1].height * 0.5F + vertex[2].z - vertex[2].height * 0.5F) /
                              3;
        const auto tile = static_cast<std::size_t>(painted / tile_edge) * across +
                          static_cast<std::size_t>(x / tile_edge);
        const auto entry = (first_colour + tile) * oa::palette_entry_bytes;
        const auto sampled = triangle_color(coarse.scene, first);
        for (std::size_t channel = 0; channel < 3; ++channel)
            OA_CHECK(sampled[channel] == coarse.palette[entry + channel]);
    }
    OA_CHECK(sample_found);
}

/// A turned view leaves out the ground wholly beyond its picture, and keeps
/// every triangle that reaches the picture as the whole crop draws it, at
/// full detail and with distant tiles merged.
void terrain_beyond_picture() {
    constexpr uint32_t across = 15;
    constexpr uint32_t picture_width = 200;
    constexpr uint32_t picture_height = 150;
    // Screen x, screen y and depth over map x, height and z: turned an
    // eighth, so that the crop's corners lie far beyond the picture.
    constexpr std::array<float, 12> projection{2, 0, -2, 0, 1, -1, 1, 0, 0, 1, 0, 0};
    const auto make = [&](Fixture& fixture, uint32_t width, uint32_t height, float detail) {
        auto& map = fixture.map;
        map.tile_width = map.tile_height = across;
        map.attribute_width = map.attribute_height = across * 2;
        map.tile_count = 1;
        map.tile_indices.assign(static_cast<std::size_t>(across) * across, 0);
        map.attributes.assign(
            static_cast<std::size_t>(map.attribute_width) * map.attribute_height, {}
        );
        // Level ground on the left, which merges far out, and relief on the
        // right, which does not.
        for (uint32_t row = 0; row < map.attribute_height; ++row)
            for (uint32_t column = 0; column < map.attribute_width; ++column)
                map.attributes[static_cast<std::size_t>(row) * map.attribute_width + column]
                    .height =
                    static_cast<uint8_t>(column < across ? 10 : (column * 3 + row * 5) % 40);
        fixture.inputs.sight.mapping = false;
        fixture.inputs.sight.line_of_sight = false;
        fixture.inputs.right = static_cast<int32_t>(across) * tile_edge;
        fixture.inputs.bottom = static_cast<int32_t>(across) * tile_edge;
        fixture.inputs.detail_scale = detail;
        fixture.inputs.clip_projection = projection;
        fixture.inputs.clip_width = width;
        fixture.inputs.clip_height = height;
        return live::build(fixture.inputs, fixture.scene, fixture.error);
    };
    using Corners = std::array<float, 9>;
    const auto triangles = [](const live::Scene& scene) {
        std::vector<Corners> result;
        for (std::size_t first = 0; first + 2 < scene.terrain_vertex_count; first += 3) {
            Corners corners{};
            for (std::size_t corner = 0; corner < 3; ++corner) {
                const auto& vertex = scene.vertices[first + corner];
                corners[corner * 3] = vertex.x;
                corners[corner * 3 + 1] = vertex.height;
                corners[corner * 3 + 2] = vertex.z;
            }
            result.push_back(corners);
        }
        std::sort(result.begin(), result.end());
        return result;
    };
    const auto reaches_picture = [&](const Corners& corners) {
        float left = std::numeric_limits<float>::infinity(), right = -left;
        float top = left, bottom = -left;
        for (std::size_t corner = 0; corner < 3; ++corner) {
            const float x = corners[corner * 3], height = corners[corner * 3 + 1],
                        z = corners[corner * 3 + 2];
            const float screen_x =
                projection[0] * x + projection[1] * height + projection[2] * z + projection[3];
            const float screen_y =
                projection[4] * x + projection[5] * height + projection[6] * z + projection[7];
            left = std::min(left, screen_x);
            right = std::max(right, screen_x);
            top = std::min(top, screen_y);
            bottom = std::max(bottom, screen_y);
        }
        return right > 0 && left < picture_width && bottom > 0 && top < picture_height;
    };
    for (const float detail : {1.0F, 0.5F}) {
        Fixture whole;
        OA_CHECK(make(whole, 0, 0, detail));
        Fixture pictured;
        OA_CHECK(make(pictured, picture_width, picture_height, detail));
        const auto all = triangles(whole.scene);
        const auto kept = triangles(pictured.scene);
        OA_CHECK(!kept.empty());
        OA_CHECK(kept.size() * 2 < all.size());
        // Only the crop's own triangles, and each that reaches the picture.
        OA_CHECK(std::includes(all.begin(), all.end(), kept.begin(), kept.end()));
        std::size_t reaching = 0;
        for (const auto& corners : all)
            if (reaches_picture(corners)) {
                ++reaching;
                OA_CHECK(std::binary_search(kept.begin(), kept.end(), corners));
            }
        OA_CHECK(reaching != 0);
    }
}

/// While the player's camera moves, its ground is drawn beyond the picture
/// by a tenth of the picture's larger side and kept: the frames after it
/// whose pictures move no further take that ground, the same revision,
/// which holds every triangle their own pictures show, and a picture that
/// moves further draws it again. Once the camera has settled, the ground
/// is the picture's own again.
void ground_kept_while_moving() {
    constexpr uint32_t across = 15;
    constexpr uint32_t picture_width = 200;
    constexpr uint32_t picture_height = 150;
    // Turned an eighth, as terrain_beyond_picture's view; the first row's
    // offset pans the picture across.
    constexpr std::array<float, 12> projection{2, 0, -2, 0, 1, -1, 1, 0, 0, 1, 0, 0};
    const auto make = [&](Fixture& fixture, float pan) {
        auto& map = fixture.map;
        map.tile_width = map.tile_height = across;
        map.attribute_width = map.attribute_height = across * 2;
        map.tile_count = 1;
        map.tile_indices.assign(static_cast<std::size_t>(across) * across, 0);
        map.attributes.assign(
            static_cast<std::size_t>(map.attribute_width) * map.attribute_height, {}
        );
        for (uint32_t row = 0; row < map.attribute_height; ++row)
            for (uint32_t column = 0; column < map.attribute_width; ++column)
                map.attributes[static_cast<std::size_t>(row) * map.attribute_width + column]
                    .height = static_cast<uint8_t>((column * 3 + row * 5) % 40);
        fixture.inputs.sight.mapping = false;
        fixture.inputs.sight.line_of_sight = false;
        fixture.inputs.right = static_cast<int32_t>(across) * tile_edge;
        fixture.inputs.bottom = static_cast<int32_t>(across) * tile_edge;
        fixture.inputs.clip_projection = projection;
        fixture.inputs.clip_projection[3] = pan;
        fixture.inputs.clip_width = picture_width;
        fixture.inputs.clip_height = picture_height;
        fixture.inputs.tiles_hold_while_moving = true;
    };
    using Corners = std::array<float, 9>;
    const auto triangles = [](const live::Scene& scene) {
        std::vector<Corners> result;
        for (std::size_t first = 0; first + 2 < scene.terrain_vertex_count; first += 3) {
            Corners corners{};
            for (std::size_t corner = 0; corner < 3; ++corner) {
                const auto& vertex = scene.vertices[first + corner];
                corners[corner * 3] = vertex.x;
                corners[corner * 3 + 1] = vertex.height;
                corners[corner * 3 + 2] = vertex.z;
            }
            result.push_back(corners);
        }
        std::sort(result.begin(), result.end());
        return result;
    };
    // The triangles a new scene draws for the picture panned so far.
    const auto pictured = [&](float pan) {
        Fixture fresh;
        make(fresh, pan);
        OA_CHECK(live::build(fresh.inputs, fresh.scene, fresh.error));
        return triangles(fresh.scene);
    };
    Fixture moving;
    make(moving, 0);
    const auto build = [&] {
        OA_CHECK(live::build(moving.inputs, moving.scene, moving.error));
        return moving.scene.ground_revision;
    };
    build();
    const auto still = build();
    OA_CHECK(moving.scene.ground_kept);
    OA_CHECK(triangles(moving.scene) == pictured(0));
    // Panned 5 pixels: the ground is drawn beyond the picture, 20 pixels
    // further, and kept at once.
    moving.inputs.clip_projection[3] = 5;
    const auto moved = build();
    OA_CHECK(moved != still && moving.scene.ground_kept);
    const auto wide = triangles(moving.scene);
    const auto first_picture = pictured(5);
    OA_CHECK(wide.size() > first_picture.size());
    OA_CHECK(std::includes(wide.begin(), wide.end(), first_picture.begin(), first_picture.end()));
    // Panned 15 pixels, 10 from the kept ground's picture: the same ground.
    moving.inputs.clip_projection[3] = 15;
    OA_CHECK(build() == moved);
    const auto second_picture = pictured(15);
    OA_CHECK(triangles(moving.scene) == wide);
    OA_CHECK(std::includes(wide.begin(), wide.end(), second_picture.begin(), second_picture.end()));
    // Panned 30 pixels, 25 from it: drawn again.
    moving.inputs.clip_projection[3] = 30;
    const auto further = build();
    OA_CHECK(further != moved);
    const auto third = triangles(moving.scene);
    const auto third_picture = pictured(30);
    OA_CHECK(std::includes(third.begin(), third.end(), third_picture.begin(), third_picture.end()));
    // Standing still, the camera settles after ten frames, and the ground
    // is the picture's own, kept at once.
    for (int frame = 1; frame < 10; ++frame)
        OA_CHECK(build() == further);
    const auto settled = build();
    OA_CHECK(settled != further && moving.scene.ground_kept);
    OA_CHECK(triangles(moving.scene) == third_picture);
    OA_CHECK(build() == settled);
    // A recording's camera draws each picture's own ground.
    moving.inputs.tiles_hold_while_moving = false;
    moving.inputs.clip_projection[3] = 35;
    OA_CHECK(build() != settled);
    OA_CHECK(triangles(moving.scene) == pictured(35));
    // A frame with room for its own ground but not for the wider one draws
    // its own, and the next a margin half as wide, without a second build.
    moving.inputs.tiles_hold_while_moving = true;
    moving.inputs.clip_projection[3] = 40;
    build();
    const auto wide_vertices = moving.scene.terrain_vertex_count;
    OA_CHECK(moving.scene.ground_source.picture_margin == 20);
    moving.scene.moving_margin_part = 0.5F;
    moving.scene.ground_kept = false;
    moving.inputs.clip_projection[3] = 41;
    build();
    OA_CHECK(moving.scene.ground_source.picture_margin == 10);
    OA_CHECK(moving.scene.moving_margin_part == 1);
    const auto half_vertices = moving.scene.terrain_vertex_count;
    OA_CHECK(half_vertices < wide_vertices);
    const auto filling = oa::app::renderer_live_gpu::largest_vertex_count -
                         (moving.scene.vertices.size() + moving.scene.cards.vertices) -
                         (wide_vertices - half_vertices) / 2;
    std::vector<oa::Unit> markers(filling / 6);
    for (std::size_t index = 0; index < markers.size(); ++index) {
        auto& unit = markers[index];
        unit.id = static_cast<uint16_t>(index % 60000 + 1);
        unit.position = {16 * 65536, 0, 16 * 65536};
        moving.draws.unit_markers.push_back(oa::app::unit_marker_draw(&unit, unit.position));
    }
    moving.scene.ground_kept = false;
    moving.inputs.clip_projection[3] = 42;
    build();
    OA_CHECK(moving.scene.ground_source.picture_margin == 0);
    OA_CHECK(triangles(moving.scene) == pictured(42));
    OA_CHECK(moving.scene.moving_margin_part == 0.5F);
    moving.inputs.clip_projection[3] = 43;
    const auto narrower = build();
    OA_CHECK(moving.scene.ground_source.picture_margin == 10);
    OA_CHECK(moving.scene.moving_margin_part == 0.5F);
    moving.inputs.clip_projection[3] = 45;
    OA_CHECK(build() == narrower);
    // With room again, the margin is whole again.
    moving.draws.unit_markers.clear();
    build();
    OA_CHECK(moving.scene.moving_margin_part == 1);
}

/// An inward zoom shares the exact terrain already covering its picture;
/// the ordinary path still redraws, and settling releases the wider ground.
void contained_camera_ground() {
    constexpr uint32_t tiles = 32;
    constexpr uint32_t width = 200, height = 150;
    constexpr std::array<float, 12> projection{1, 0, -1, 100, 0.5F, -1, 0.5F, -250, 0, 1, 0, 0};
    const auto make = [&](Fixture& fixture, bool contained) {
        auto& map = fixture.map;
        map.tile_width = map.tile_height = tiles;
        map.attribute_width = map.attribute_height = tiles * 2;
        map.tile_indices.assign(tiles * tiles, 0);
        map.attributes.assign(map.attribute_width * map.attribute_height, {});
        for (uint32_t row = 0; row < map.attribute_height; ++row)
            for (uint32_t column = 0; column < map.attribute_width; ++column)
                map.attributes[row * map.attribute_width + column].height =
                    static_cast<uint8_t>((column * 3 + row * 5) % 40);
        auto& in = fixture.inputs;
        in.sight.mapping = in.sight.line_of_sight = false;
        in.right = in.bottom = static_cast<int32_t>(tiles) * tile_edge;
        in.clip_width = width;
        in.clip_height = height;
        in.clip_projection = projection;
        in.detail_scale = 0.4F;
        in.tiles_hold_while_moving = true;
        in.ground_holds_contained_views = contained;
    };
    const auto zoom = [&](live::TestInputs& in, float scale) {
        for (std::size_t row : {std::size_t{0}, std::size_t{4}}) {
            for (std::size_t column = 0; column < 4; ++column)
                in.clip_projection[row + column] = projection[row + column] * scale;
            const float center = row == 0 ? width / 2.0F : height / 2.0F;
            in.clip_projection[row + 3] += center * (1 - scale);
        }
    };
    using Triangle = std::array<uint32_t, 3 * sizeof(oa::app::renderer_live_gpu::Vertex) / 4>;
    const auto triangles = [](const live::Scene& scene) {
        std::vector<Triangle> result;
        for (std::size_t first = 0; first + 2 < scene.terrain_vertex_count; first += 3) {
            Triangle triangle{};
            std::memcpy(triangle.data(), scene.vertices.data() + first, sizeof(triangle));
            result.push_back(triangle);
        }
        std::sort(result.begin(), result.end());
        return result;
    };
    Fixture moving, ordinary;
    make(moving, true);
    make(ordinary, false);
    const auto build = [](Fixture& fixture) {
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(fixture.error.empty());
        check_ground_points(fixture.scene);
        OA_CHECK(fixture.scene.vertices.size() <= oa::app::renderer_live_gpu::largest_vertex_count);
        return fixture.scene.ground_revision;
    };
    build(moving);
    const auto original = build(moving);
    build(ordinary);
    const auto ordinary_original = build(ordinary);
    const auto retained = triangles(moving.scene);
    OA_CHECK(moving.scene.ground_kept && moving.scene.ground_source.picture_margin == 0);
    for (int frame = 1; frame <= 24; ++frame) {
        const float scale = 1 + frame * 0.025F;
        zoom(moving.inputs, scale);
        zoom(ordinary.inputs, scale);
        OA_CHECK(build(moving) == original);
        OA_CHECK(build(ordinary) != ordinary_original);
        OA_CHECK(!moving.scene.ground_ahead.active);
        OA_CHECK(triangles(moving.scene) == retained);
        Fixture fresh;
        make(fresh, false);
        zoom(fresh.inputs, scale);
        build(fresh);
        const auto pictured = triangles(fresh.scene);
        OA_CHECK(std::includes(retained.begin(), retained.end(), pictured.begin(), pictured.end()));
    }
    for (int frame = 0; frame < 10; ++frame)
        build(moving);
    OA_CHECK(moving.scene.ground_revision != original);
    OA_CHECK(moving.scene.terrain_vertex_count < retained.size() * 3);
    // A pan outside the retained picture cannot take its geometry.
    const auto settled = moving.scene.ground_revision;
    moving.inputs.clip_projection[3] += width * 2;
    OA_CHECK(build(moving) != settled);
    // Every retained-source edit remains an invalidation, including edits
    // at the same address and a detail threshold crossed during the zoom.
    const auto changed = [&](const auto& edit) {
        Fixture fixture;
        make(fixture, true);
        build(fixture);
        const auto before = build(fixture);
        zoom(fixture.inputs, 1.2F);
        OA_CHECK(build(fixture) == before);
        edit(fixture);
        OA_CHECK(build(fixture) != before);
    };
    changed([](Fixture& fixture) { ++fixture.map.attributes[100].height; });
    changed([](Fixture& fixture) { ++fixture.map.tile_palette_indices[0]; });
    changed([](Fixture& fixture) { ++fixture.palette[ground_index * oa::palette_entry_bytes]; });
    changed([](Fixture& fixture) { fixture.inputs.sight.mapping = true; });
    changed([](Fixture& fixture) { fixture.inputs.detail_scale = 0.6F; });
    changed([](Fixture& fixture) { ++fixture.inputs.clip_width; });
    changed([](Fixture& fixture) {
        for (std::size_t row : {std::size_t{0}, std::size_t{4}})
            for (std::size_t column = 0; column < 4; ++column)
                fixture.inputs.clip_projection[row + column] *= 0.5F;
    });
    changed([](Fixture& fixture) {
        fixture.inputs.clip_projection[6] = -fixture.inputs.clip_projection[4];
    });
    const int rounding = std::fegetround();
    changed([](Fixture&) { OA_CHECK(std::fesetround(FE_DOWNWARD) == 0); });
    OA_CHECK(std::fesetround(rounding) == 0);
    // The wider retained ground gives way to the current picture before
    // full-detail models force the terrain to lose height samples.
    Fixture crowded, fresh;
    make(crowded, true);
    make(fresh, false);
    build(crowded);
    const auto wide = build(crowded);
    zoom(crowded.inputs, 3);
    zoom(fresh.inputs, 3);
    OA_CHECK(build(crowded) == wide);
    build(fresh);
    const auto narrow_count = fresh.scene.terrain_vertex_count;
    OA_CHECK(crowded.scene.terrain_vertex_count > narrow_count);
    constexpr std::size_t polygons = 128;
    constexpr std::size_t model_vertices = polygons * 3;
    const std::size_t population =
        (oa::app::renderer_live_gpu::largest_vertex_count - narrow_count) / model_vertices;
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    source->objects[0].vertices = {{0, 0, 0}, {4 * fixed, 0, 0}, {0, 4 * fixed, 0}};
    source->objects[0].primitives.resize(polygons);
    drawing::PreparedModel prepared;
    prepared.objects.resize(1);
    prepared.objects[0].primitives.resize(polygons);
    for (std::size_t index = 0; index < polygons; ++index) {
        source->objects[0].primitives[index].vertex_indices = {0, 1, 2};
        auto& primitive = prepared.objects[0].primitives[index];
        primitive.source_index = static_cast<uint32_t>(index);
        primitive.flags = drawing::primitive_colored;
        primitive.color = alternate_index;
    }
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    std::vector<oa::Unit> units(population);
    // The models are drawn from the frame's vertices, which they fill.
    for (Fixture* fixture : {&crowded, &fresh}) {
        fixture->inputs.models_on_card = false;
        fixture->draws.models.resize(population);
        for (std::size_t index = 0; index < population; ++index) {
            auto& unit = units[index];
            unit.id = static_cast<uint16_t>(index + 1);
            unit.flags = OA_UNIT_FLAG_BUILDING;
            unit.position = {325 * fixed, 20 * fixed, 325 * fixed};
            auto& draw = fixture->draws.models[index];
            draw.model.unit = &unit;
            draw.model.instance = &instance;
            draw.model.prepared = &prepared;
            draw.plan.linked.drawn = true;
        }
        build(*fixture);
        OA_CHECK(
            fixture->scene.vertices.size() - fixture->scene.terrain_vertex_count >=
            population * model_vertices
        );
    }
    OA_CHECK(crowded.scene.ground_revision != wide);
    OA_CHECK(crowded.scene.ground_source.step == 1 && fresh.scene.ground_source.step == 1);
    OA_CHECK(crowded.scene.terrain_square_limit == fresh.scene.terrain_square_limit);
    OA_CHECK(triangles(crowded.scene) == triangles(fresh.scene));
}

/// The turned ground fades at the edges of sight as the view from above does:
/// black and grey at each point are what the corners of its fog tile give, so
/// no ground shows that is black from above, and a unit past the edge of the
/// known ground does not show, however near it stands.
void edge_of_sight_as_from_above() {
    namespace wr = oa::present::world_renderer;
    constexpr int32_t cells = 8;
    constexpr int32_t side = cells * tile_edge;
    constexpr float level = 0.001F;
    // From never mapped (.) through seen before (o) to in sight (#).
    constexpr std::array<std::string_view, cells> rows{
        "........",
        "...oo...",
        "..ooooo.",
        "..o###..",
        ".oo####.",
        "..o##...",
        ".....#..",
        "........"
    };
    for (const bool line_of_sight : {true, false})
        for (const bool darkened : {false, true}) {
            Fixture fixture;
            fixture.map.attribute_width = fixture.map.attribute_height = 2 * cells;
            fixture.map.tile_width = fixture.map.tile_height = cells;
            fixture.map.attributes.assign(std::size_t{4} * cells * cells, {});
            fixture.map.tile_indices.assign(std::size_t{cells} * cells, 0);
            oa::sim::visibility_state::PlayerSightGrid sight;
            sight.width = sight.height = cells;
            for (const auto row : rows)
                for (const char cell : row) {
                    sight.coverage.push_back(cell == '#' ? 1 : 0);
                    sight.player_bits.push_back(cell == '.' ? 0 : viewer_bit);
                }
            sight.viewpoint_player = static_cast<uint8_t>(std::countr_zero(viewer_bit));
            auto& inputs = fixture.inputs;
            inputs.sight.coverage = sight.coverage;
            inputs.sight.player_bits = sight.player_bits;
            inputs.sight.width = inputs.sight.height = cells;
            inputs.sight.line_of_sight = line_of_sight;
            inputs.right = inputs.bottom = side;
            constexpr float unseen = 0.5F;
            if (darkened) {
                inputs.fog.explored = oa::present::ExploredLook::darkened;
                inputs.fog.darkness = 0x80;
            }
            const auto grid = wr::build_fog_grid(
                sight,
                sight.viewpoint_player,
                sight.coverage,
                {line_of_sight, true},
                0,
                0,
                side,
                side
            );
            // The black and the grey a tile's corners give a point in it.
            const auto from_above = [&](float x, float y) {
                const float across = (x - static_cast<float>(grid.offset_x)) / tile_edge;
                const float down = (y - static_cast<float>(grid.offset_z)) / tile_edge;
                const auto column = static_cast<int32_t>(across);
                const auto row = static_cast<int32_t>(down);
                const auto& tile = grid.at(column, row);
                const float u = across - static_cast<float>(column);
                const float v = down - static_cast<float>(row);
                std::array<float, 3> hidden{};
                for (const auto& [corner, share] :
                     {std::pair{wr::fog_corner_top_left, (1 - u) * (1 - v)},
                      {wr::fog_corner_top_right, u * (1 - v)},
                      {wr::fog_corner_bottom_left, (1 - u) * v},
                      {wr::fog_corner_bottom_right, u * v}}) {
                    const bool black = (tile.unmapped & corner) != 0;
                    const bool grey = (tile.unseen & corner) != 0;
                    hidden[0] += black ? share : 0;
                    hidden[1] += grey ? share : 0;
                    hidden[2] += black ? share : grey ? share * unseen : 0;
                }
                return hidden;
            };
            OA_CHECK(live::build(inputs, fixture.scene, fixture.error));
            const auto& vertices = fixture.scene.vertices;
            std::size_t fading = 0;
            for (std::size_t first = 0; first < fixture.scene.terrain_vertex_count; first += 3) {
                bool black = true;
                for (std::size_t at = first; at < first + 3; ++at) {
                    const auto& vertex = vertices[at];
                    const auto hidden = from_above(vertex.x, vertex.z);
                    const float shown = 1 - (darkened ? hidden[2] : hidden[0]);
                    OA_CHECK(std::abs(vertex.terrain_known - shown) < level);
                    if (!darkened && shown > level)
                        OA_CHECK(std::abs(vertex.terrain_grey - hidden[1]) < level);
                    black = black && hidden[0] > 1 - level;
                    fading += hidden[0] > 0.1F && hidden[0] < 0.9F;
                }
                if (black) {
                    const std::array<uint8_t, 4> nothing{0, 0, 0, 255};
                    OA_CHECK(triangle_color(fixture.scene, first) == nothing);
                }
            }
            OA_CHECK(fading > 100);
            // A step into the last known cell, and a step past it.
            constexpr int32_t edge = 7 * tile_edge;
            constexpr int32_t row = 4 * tile_edge + tile_edge / 2;
            constexpr int32_t fixed = 65536;
            inputs.unit_marker_pixels = 4;
            inputs.clip_width = inputs.clip_height = side;
            constexpr float middle = side / 2.0F;
            OA_CHECK(
                oa::app::renderer_live_camera::projection(
                    {30, -20, true}, {middle, 0, middle, middle, middle, 1}, inputs.clip_projection
                )
            );
            for (const auto& [x, drawn] :
                 {std::pair{edge - 1, true}, {edge, false}, {edge + 1, false}}) {
                oa::Unit unit{};
                unit.id = 7;
                unit.position = {x * fixed, 0, row * fixed};
                fixture.draws.unit_markers = {oa::app::unit_marker_draw(&unit, unit.position)};
                OA_CHECK(live::build(inputs, fixture.scene, fixture.error));
                OA_CHECK(fixture.scene.unit_ranges.empty() != drawn);
            }
        }
}

/// Known sight boundaries interpolate to the middle of the first unknown cell, and
/// every terrain sample beyond it remains black.
void smooth_fog_boundary() {
    Fixture fixture;
    fixture.map.attribute_width = 6;
    fixture.map.tile_width = 3;
    fixture.map.attributes.assign(12, {});
    fixture.map.tile_indices = {0, 0, 0};
    std::array<uint16_t, 3> coverage{1, 0, 0};
    std::array<uint16_t, 3> mapped{viewer_bit, viewer_bit, 0};
    fixture.inputs.sight.coverage = coverage;
    fixture.inputs.sight.player_bits = mapped;
    fixture.inputs.sight.width = 3;
    fixture.inputs.right = 96;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto brightness = [&](float x) {
        for (const auto& v : fixture.scene.vertices)
            if (v.x == x && std::abs(v.z - v.height * 0.5F - 16) < tolerance)
                return v.brightness;
        OA_CHECK(false);
        return -1.0F;
    };
    OA_CHECK(brightness(16) > brightness(32));
    OA_CHECK(brightness(32) > brightness(48));
    OA_CHECK(brightness(48) > brightness(64));
    OA_CHECK(brightness(64) > brightness(80));
    OA_CHECK(brightness(80) == 0);
    OA_CHECK(
        std::any_of(
            fixture.scene.vertices.begin(), fixture.scene.vertices.end(), [](const auto& vertex) {
                return vertex.x == 20;
            }
        )
    );
    const float grey = brightness(48);
    fixture.inputs.sight.dithered = true;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(brightness(48) > grey);
    for (std::size_t first = 0; first < fixture.scene.terrain_vertex_count; first += 3) {
        const float x = (fixture.scene.vertices[first].x + fixture.scene.vertices[first + 1].x +
                         fixture.scene.vertices[first + 2].x) /
                        3;
        if (x >= 80) {
            const std::array<uint8_t, 4> black{0, 0, 0, 255};
            OA_CHECK(triangle_color(fixture.scene, first) == black);
        }
    }
}

/// Distant tiles preserve coverage and relief, while sight transitions use fewer samples.
void terrain_zoom_detail() {
    Fixture fixture;
    for (auto& attribute : fixture.map.attributes)
        attribute.height = 10;
    const auto area = [&] {
        double result{};
        for (std::size_t i = 0; i < fixture.scene.terrain_vertex_count; i += 3) {
            const auto& a = fixture.scene.vertices[i];
            const auto& b = fixture.scene.vertices[i + 1];
            const auto& c = fixture.scene.vertices[i + 2];
            const double ay = a.z - a.height * 0.5F, by = b.z - b.height * 0.5F,
                         cy = c.z - c.height * 0.5F;
            result += std::abs((b.x - a.x) * (cy - ay) - (c.x - a.x) * (by - ay)) * 0.5;
        }
        return result;
    };
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto close_vertices = fixture.scene.terrain_vertex_count;
    const auto close_area = area();
    fixture.inputs.detail_scale = 0.25F;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.terrain_vertex_count < close_vertices);
    OA_CHECK(std::abs(area() - close_area) < tolerance);
    for (const auto& vertex : fixture.scene.vertices)
        OA_CHECK(vertex.height == 10);
    fixture.map.attributes[3].height = 26;
    fixture.inputs.detail_scale = 1;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto ridge_area = area();
    fixture.inputs.detail_scale = 0.25F;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(
        std::any_of(
            fixture.scene.vertices.begin(), fixture.scene.vertices.end(), [](const auto& v) {
                return v.x == 16 && v.height == 26;
            }
        )
    );
    OA_CHECK(std::abs(area() - ridge_area) < tolerance);
    fixture.map.attribute_width = 6;
    fixture.map.tile_width = 3;
    fixture.map.attributes.assign(12, {});
    fixture.map.tile_indices = {0, 0, 0};
    std::array<uint16_t, 3> coverage{1, 0, 0};
    std::array<uint16_t, 3> mapped{viewer_bit, viewer_bit, 0};
    fixture.inputs.sight.coverage = coverage;
    fixture.inputs.sight.player_bits = mapped;
    fixture.inputs.sight.width = 3;
    fixture.inputs.right = 96;
    fixture.inputs.detail_scale = 1;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto detailed_fog = fixture.scene.terrain_vertex_count;
    fixture.inputs.detail_scale = 0.25F;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.terrain_vertex_count < detailed_fog);
    OA_CHECK(std::abs(area() - 3072) < tolerance);
    for (std::size_t i = 0; i < fixture.scene.terrain_vertex_count; i += 3) {
        const float centre = (fixture.scene.vertices[i].x + fixture.scene.vertices[i + 1].x +
                              fixture.scene.vertices[i + 2].x) /
                             3;
        if (centre >= 80)
            OA_CHECK(triangle_color(fixture.scene, i)[0] == 0);
    }
}

/// Subpixel particle cores fade out before their wider halos disappear.
void particle_zoom_detail() {
    Fixture fixture;
    fixture.draws.spatial_particles.push_back(
        {{8 * 65536, 20 * 65536, 20 * 65536}, {80, 255, 80}, true}
    );
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() - fixture.scene.terrain_vertex_count == 48);
    fixture.inputs.detail_scale = 0.1F;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() - fixture.scene.terrain_vertex_count == 24);
    OA_CHECK(
        fixture.scene.vertices.back().opacity > 0 && fixture.scene.vertices.back().opacity < 0.16F
    );
    fixture.inputs.detail_scale = 0.01F;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.particle_count == 0);
}

/// Stable frames avoid atlas uploads; a palette change creates new material
/// pixels, the tile's in the square it gives back.
void atlas_reuse() {
    Fixture fixture;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto revision = fixture.scene.texture_revision;
    const auto materials = fixture.scene.materials.size();
    OA_CHECK(revision != 0);
    OA_CHECK(fixture.scene.atlas_update.previous_revision == 0);
    OA_CHECK(fixture.scene.atlas_update.first_row == 0);
    // The tile's rows and the row under them, which a filtered material
    // packed beside it would sample.
    OA_CHECK(fixture.scene.atlas_update.end_row == tile_edge * 2 + 1);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.texture_revision == revision);
    OA_CHECK(fixture.scene.materials.size() == materials);
    OA_CHECK(fixture.scene.atlas_update.previous_revision == revision);
    OA_CHECK(fixture.scene.atlas_update.first_row == 0);
    OA_CHECK(fixture.scene.atlas_update.end_row == 0);
    constexpr uint8_t replacement_red = 210;
    fixture.palette[ground_index * oa::palette_entry_bytes] = replacement_red;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.texture_revision > revision);
    OA_CHECK(fixture.scene.atlas_update.previous_revision == revision);
    OA_CHECK(fixture.scene.atlas_update.first_row == fixture.scene.atlas_update.end_row);
    const auto& regions = fixture.scene.atlas_update.regions;
    OA_CHECK(regions.size() == 1);
    OA_CHECK(
        !regions.empty() && regions[0].x == 0 && regions[0].y == 0 &&
        regions[0].width == tile_edge * 2 && regions[0].height == tile_edge * 2
    );
    OA_CHECK(triangle_color(fixture.scene, 0)[0] == replacement_red);
}

/// Persistent tile entries compare source bytes, including mutations at the same address.
void terrain_material_mutation() {
    Fixture fixture;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(!fixture.scene.terrain_materials.empty());
    const auto revision = fixture.scene.texture_revision;
    std::fill(
        fixture.map.tile_palette_indices.begin(),
        fixture.map.tile_palette_indices.end(),
        alternate_index
    );
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.texture_revision > revision);
    OA_CHECK(triangle_color(fixture.scene, 0)[0] == alternate_color[0]);
    fixture.map.tile_palette_indices[0] = ground_index;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto& corner = fixture.scene.vertices[0];
    const auto column = static_cast<uint32_t>(std::lround(corner.u * fixture.scene.texture_width));
    const auto row = static_cast<uint32_t>(std::lround(corner.v * fixture.scene.texture_height));
    OA_CHECK(
        fixture.scene.texture_rgba[(row * fixture.scene.texture_width + column) * 4] ==
        ground_color[0]
    );
    fixture.mapped[0] = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(triangle_color(fixture.scene, 0)[0] == 0);
    fixture.mapped[0] = viewer_bit;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(triangle_color(fixture.scene, 0)[0] == alternate_color[0]);
}

/// The ground of a frame drawn from the same as the two before it is the
/// one they drew; a change to the heights, the art, the fog or the picture
/// in place draws it again.
void ground_kept_while_unchanged() {
    Fixture fixture;
    fixture.inputs.clip_projection = {1, 0, 0, 0, 0, -0.5F, 1, 0, 0, 1, 0, 0};
    fixture.inputs.clip_width = fixture.inputs.clip_height = 64;
    const auto ground = [&] {
        return std::vector<oa::app::renderer_live_gpu::Vertex>(
            fixture.scene.vertices.begin(),
            fixture.scene.vertices.begin() +
                static_cast<std::ptrdiff_t>(fixture.scene.terrain_vertex_count)
        );
    };
    const auto same = [](const auto& a, const auto& b) {
        return a.size() == b.size() &&
               std::memcmp(a.data(), b.data(), a.size() * sizeof(a.front())) == 0;
    };
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(!fixture.scene.ground_kept);
    const auto first = ground();
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.ground_kept);
    OA_CHECK(same(ground(), first));
    const auto revision = fixture.scene.texture_revision;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.ground_kept);
    OA_CHECK(same(ground(), first));
    OA_CHECK(fixture.scene.texture_revision == revision);
    // A height changed in place.
    fixture.map.attributes[3].height = 12;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(!fixture.scene.ground_kept);
    OA_CHECK(
        std::any_of(
            fixture.scene.vertices.begin(),
            fixture.scene.vertices.begin() +
                static_cast<std::ptrdiff_t>(fixture.scene.terrain_vertex_count),
            [](const auto& vertex) { return vertex.height == 12; }
        )
    );
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.ground_kept);
    // The art changed in place: the tile is packed again, and the kept
    // ground is not taken.
    std::fill(
        fixture.map.tile_palette_indices.begin(),
        fixture.map.tile_palette_indices.end(),
        alternate_index
    );
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.texture_revision > revision);
    OA_CHECK(triangle_color(fixture.scene, 0)[0] == alternate_color[0]);
    // The cell never mapped.
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    fixture.mapped[0] = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(!fixture.scene.ground_kept);
    OA_CHECK(triangle_color(fixture.scene, 0)[0] == 0);
    // A count of sight stamps that leaves the fog as it is keeps the ground.
    fixture.mapped[0] = viewer_bit;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.ground_kept);
    fixture.coverage[0] = 2;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.ground_kept);
    // Another picture.
    fixture.inputs.clip_projection[3] = 1;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(!fixture.scene.ground_kept);
}

/// Atlas repacking uploads the rows packed afresh, and the row under them,
/// while retaining the prior GPU revision: no triangle samples the others.
void atlas_repack_rows() {
    Fixture fixture;
    fixture.scene.texture_width = fixture.scene.texture_height = tile_edge * 2;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto revision = fixture.scene.texture_revision;
    // A sprite the full atlas has no room for.
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = frame.height = 8;
    frame.pixels.assign(64, alternate_index);
    frame.coverage.assign(64, 1);
    fixture.draws.sprites.push_back({&frame, {8, 8}});
    fixture.palette[ground_index * oa::palette_entry_bytes] = 77;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.texture_width > tile_edge * 2);
    OA_CHECK(fixture.scene.atlas_update.previous_revision == revision);
    OA_CHECK(fixture.scene.atlas_update.first_row == 0);
    OA_CHECK(fixture.scene.atlas_update.end_row == tile_edge * 2 + 1);
    OA_CHECK(triangle_color(fixture.scene, 0)[0] == 77);
    // An already enlarged atlas emptied uploads only its packed rows too.
    fixture.scene.next_x = fixture.scene.texture_width;
    fixture.scene.next_y = fixture.scene.texture_height;
    const auto enlarged_revision = fixture.scene.texture_revision;
    fixture.palette[ground_index * oa::palette_entry_bytes] = 88;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.atlas_update.previous_revision == enlarged_revision);
    OA_CHECK(fixture.scene.atlas_update.first_row == 0);
    OA_CHECK(fixture.scene.atlas_update.end_row == tile_edge * 2 + 1);
    OA_CHECK(triangle_color(fixture.scene, 0)[0] == 88);
}

/// An atlas emptied at its largest uploads the rows it packs afresh and
/// none past them: every texel a triangle of the frame samples, and those
/// beside them, lie in the rows uploaded, though the rows past them hold
/// what was packed before.
void emptied_atlas_uploads_packed_rows() {
    Fixture fixture;
    wide_terrain(fixture, 40, 40);
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = frame.height = 8;
    frame.pixels.assign(64, wide_first_colour);
    frame.coverage.assign(64, 1);
    fixture.draws.sprites.push_back({&frame, {8, 8}});
    auto& scene = fixture.scene;
    scene.texture_width = scene.texture_height = 4096;
    OA_CHECK(live::build(fixture.inputs, scene, fixture.error));
    // The atlas full, and a palette change for the sprite to be packed again.
    scene.next_x = scene.texture_width;
    scene.next_y = scene.texture_height;
    const auto revision = scene.texture_revision;
    fixture.palette[(wide_first_colour + 1) * oa::palette_entry_bytes] = 77;
    OA_CHECK(live::build(fixture.inputs, scene, fixture.error));
    const auto& update = scene.atlas_update;
    OA_CHECK(update.previous_revision == revision);
    OA_CHECK(update.first_row == 0);
    OA_CHECK(update.end_row == scene.next_y + scene.row_height + 1);
    OA_CHECK(update.end_row < scene.texture_height / 2);
    OA_CHECK(update.regions.empty());
    for (const auto& vertex : scene.vertices) {
        const float row = vertex.terrain_size > 0 ? vertex.terrain_y + 2 * vertex.terrain_size
                                                  : vertex.v * scene.texture_height + 1;
        OA_CHECK(row <= static_cast<float>(update.end_row));
    }
}

/// A camera that comes to rest over a crowded view packs the atlas once,
/// however many sizes it passes over first, and draws what it would have
/// drawn by packing for each of them in turn.
void rest_packs_a_full_atlas_once() {
    constexpr int32_t edge = 512;
    constexpr std::size_t pictures = 70;
    constexpr std::size_t effects = 12;
    constexpr int settling = 12;
    Fixture crowded;
    wide_terrain(crowded, 40, 40);
    crowded.inputs.clip_width = crowded.inputs.clip_height = 40 * tile_edge;
    std::vector<oa::formats::gaf::RenderedFrame> frames(pictures + effects);
    for (std::size_t index = 0; index < frames.size(); ++index) {
        const bool effect = index >= pictures;
        auto& frame = frames[index];
        frame.width = frame.height =
            static_cast<uint16_t>(effect ? 40 + static_cast<int32_t>(index) : edge);
        const auto texels = static_cast<std::size_t>(frame.width) * frame.height;
        frame.pixels.resize(texels);
        for (std::size_t texel = 0; texel < texels; ++texel)
            frame.pixels[texel] =
                static_cast<uint8_t>(wide_first_colour + (index + texel / 7) % wide_colours);
        frame.coverage.assign(texels, 1);
        const auto at = static_cast<int32_t>(index) * 8;
        crowded.draws.sprites.push_back({&frame, {at, at}});
        if (effect)
            crowded.draws.sprites.back().world_position =
                oa::present::scene::FixedPoint{at * 65536, 0, at * 65536};
        crowded.draws.draws.push_back(
            {effect ? oa::app::WorldDrawKind::lit_sprite : oa::app::WorldDrawKind::sprite,
             static_cast<uint32_t>(index)}
        );
    }
    // The same frames for a scene that never knows what its last one drew.
    auto& scene = crowded.scene;
    live::Scene plain;
    const auto draw = [&] {
        plain.last_used.clear();
        std::string error;
        OA_CHECK(live::build(crowded.inputs, scene, crowded.error));
        OA_CHECK(live::build(crowded.inputs, plain, error));
    };
    const auto same_picture = [&scene, &plain](const auto& ours, const auto& theirs) {
        if (ours.width != theirs.width || ours.height != theirs.height)
            return false;
        for (uint32_t row = 0; row < ours.height; ++row) {
            const auto texels = [row](const live::Scene& atlas, const auto& rect) {
                return std::span<const uint8_t>(atlas.texture_rgba)
                    .subspan(
                        (std::size_t{rect.y + row} * atlas.texture_width + rect.x) * 4,
                        std::size_t{rect.width} * 4
                    );
            };
            if (!std::ranges::equal(texels(scene, ours), texels(plain, theirs)))
                return false;
        }
        return true;
    };
    draw();
    const float across = crowded.inputs.clip_projection[3];
    uint64_t most = 0;
    for (int stop = 1; stop <= 3; ++stop) {
        crowded.inputs.clip_projection[3] = across + 0.125F * static_cast<float>(stop);
        // Every stop tries the larger pictures again.
        scene.finer_wait_frames = plain.finer_wait_frames = 0;
        draw();
        const uint64_t moved = scene.repacks;
        const uint64_t plain_moved = plain.repacks;
        for (int frame = 0; frame < settling; ++frame)
            draw();
        OA_CHECK(scene.repacks == moved + 1);
        most = std::max(most, plain.repacks - plain_moved);
        // Packed alike, and measured alike for the frames after.
        OA_CHECK(scene.coarseness == 1 && plain.coarseness == 1);
        OA_CHECK(scene.frame_rows == plain.frame_rows);
        OA_CHECK(scene.material_area == plain.material_area);
        OA_CHECK(scene.material_rows == plain.material_rows);
        OA_CHECK(scene.last_frame_material_area == plain.last_frame_material_area);
        OA_CHECK(scene.next_x == plain.next_x && scene.next_y == plain.next_y);
        OA_CHECK(scene.vertices.size() == plain.vertices.size());
        OA_CHECK(scene.materials.size() == plain.materials.size());
        for (const auto& [digest, rect] : plain.materials) {
            const auto ours = scene.materials.find(digest);
            OA_CHECK(ours != scene.materials.end() && same_picture(ours->second, rect));
        }
        OA_CHECK(
            std::ranges::equal(scene.vertices, plain.vertices, [](const auto& a, const auto& b) {
                return a.x == b.x && a.z == b.z && a.height == b.height && a.u == b.u && a.v == b.v;
            })
        );
    }
    OA_CHECK(most > 1);
}

/// Pictures of more texels than the atlas holds are packed at half their
/// edges, over the same places and in the same colours, and the frame is
/// drawn. They stay so while the camera does, and are whole again once fewer
/// are left and the camera has moved and come to rest.
void pictures_beyond_atlas() {
    constexpr int32_t edge = 512;
    constexpr std::size_t pictures = 90;
    constexpr std::size_t corners = 6;
    constexpr int settling = 12;
    Fixture crowded;
    wide_terrain(crowded, 40, 40);
    crowded.inputs.clip_width = crowded.inputs.clip_height = 40 * tile_edge;
    std::vector<oa::formats::gaf::RenderedFrame> frames(pictures);
    for (std::size_t index = 0; index < pictures; ++index) {
        auto& frame = frames[index];
        frame.width = frame.height = edge;
        frame.pixels.assign(
            static_cast<std::size_t>(edge) * edge, static_cast<uint8_t>(wide_first_colour + index)
        );
        frame.coverage.assign(static_cast<std::size_t>(edge) * edge, 1);
        crowded.draws.sprites.push_back(
            {&frame, {static_cast<int32_t>(index) * 8, static_cast<int32_t>(index) * 8}}
        );
    }
    auto& scene = crowded.scene;
    OA_CHECK(live::build(crowded.inputs, scene, crowded.error));
    OA_CHECK(!scene.out_of_room && scene.coarseness == 1);
    OA_CHECK(scene.texture_width == 4096 && scene.texture_height == 4096);
    OA_CHECK(scene.sprite_count == pictures);
    OA_CHECK(scene.vertices.size() == scene.terrain_vertex_count + pictures * corners);
    if (scene.vertices.size() != scene.terrain_vertex_count + pictures * corners)
        return;
    const auto same_place = [](const oa::app::renderer_live_gpu::Vertex& a,
                               const oa::app::renderer_live_gpu::Vertex& b) {
        return a.x == b.x && a.z == b.z && a.height == b.height;
    };
    for (const std::size_t index : {std::size_t{0}, pictures / 2, pictures - 1}) {
        Fixture alone;
        wide_terrain(alone, 40, 40);
        alone.draws.sprites.push_back(crowded.draws.sprites[index]);
        OA_CHECK(live::build(alone.inputs, alone.scene, alone.error));
        OA_CHECK(alone.scene.coarseness == 0);
        const auto here = scene.terrain_vertex_count + index * corners;
        const auto there = alone.scene.terrain_vertex_count;
        for (std::size_t corner = 0; corner < corners; ++corner)
            OA_CHECK(same_place(
                scene.vertices.at(here + corner), alone.scene.vertices.at(there + corner)
            ));
        OA_CHECK(triangle_color(scene, here) == triangle_color(alone.scene, there));
    }
    // The camera at rest does not try the same frame at full size again.
    const auto revision = scene.texture_revision;
    for (int frame = 0; frame < settling; ++frame)
        OA_CHECK(live::build(crowded.inputs, scene, crowded.error));
    OA_CHECK(scene.coarseness == 1 && scene.texture_revision == revision);

    // The first rest after a move tries it, and is refused. The next rest
    // does not empty the atlas to try again, until the refusal is old.
    const auto move_and_rest = [&crowded, &scene](float across) {
        crowded.inputs.clip_projection[3] = across;
        for (int frame = 0; frame <= settling; ++frame)
            OA_CHECK(live::build(crowded.inputs, scene, crowded.error));
        OA_CHECK(!scene.out_of_room && scene.coarseness == 1);
    };
    const float across = crowded.inputs.clip_projection[3];
    move_and_rest(across + 0.125F);
    const auto refused = scene.texture_revision;
    OA_CHECK(refused != revision);
    move_and_rest(across);
    OA_CHECK(scene.texture_revision == refused);
    OA_CHECK(scene.finer_wait_frames > 1);
    scene.finer_wait_frames = 1;
    OA_CHECK(live::build(crowded.inputs, scene, crowded.error));
    OA_CHECK(scene.coarseness == 1 && scene.texture_revision != refused);

    // Far larger pictures come and go, and leave the others at a quarter of
    // their edges. The next rest puts them back at half, which was never
    // refused, and does not try the whole size, which was.
    constexpr int32_t large_edge = 1024;
    constexpr std::size_t large_pictures = 64;
    std::vector<oa::formats::gaf::RenderedFrame> large(large_pictures);
    for (std::size_t index = 0; index < large_pictures; ++index) {
        auto& frame = large[index];
        frame.width = frame.height = large_edge;
        frame.pixels.assign(
            static_cast<std::size_t>(large_edge) * large_edge,
            static_cast<uint8_t>(wide_first_colour + index)
        );
        frame.coverage.assign(static_cast<std::size_t>(large_edge) * large_edge, 1);
        crowded.draws.sprites.push_back({&frame, {8, 8}});
    }
    OA_CHECK(live::build(crowded.inputs, scene, crowded.error));
    OA_CHECK(!scene.out_of_room && scene.coarseness == 2);
    crowded.draws.sprites.resize(pictures);
    move_and_rest(across + 0.125F);
    const auto halved = scene.texture_revision;
    for (int frame = 0; frame < settling; ++frame)
        OA_CHECK(live::build(crowded.inputs, scene, crowded.error));
    OA_CHECK(scene.coarseness == 1 && scene.texture_revision == halved);
    OA_CHECK(scene.finer_wait_frames > 1);

    // A frame that draws far less does not wait.
    crowded.draws.sprites.resize(1);
    crowded.inputs.clip_projection[3] = 0.25F;
    OA_CHECK(live::build(crowded.inputs, scene, crowded.error));
    OA_CHECK(scene.coarseness == 1);
    for (int frame = 0; frame < settling; ++frame)
        OA_CHECK(live::build(crowded.inputs, scene, crowded.error));
    OA_CHECK(!scene.out_of_room && scene.coarseness == 0);
}

/// Repacking due to a sprite also invalidates unchanged cached terrain rectangles.
void terrain_material_repack() {
    Fixture fixture;
    fixture.scene.texture_width = fixture.scene.texture_height = tile_edge * 2;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto original = triangle_color(fixture.scene, 0);
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = frame.height = 8;
    frame.pixels.assign(64, alternate_index);
    frame.coverage.assign(64, 1);
    fixture.draws.sprites.push_back({&frame, {8, 8}});
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.texture_width > tile_edge);
    OA_CHECK(triangle_color(fixture.scene, 0) == original);
    OA_CHECK(fixture.scene.materials.size() == 1 && fixture.scene.terrain_materials.size() == 1);
}

/// A planner-suppressed attachment never emits its otherwise visible model.
void planned_model_visibility() {
    Fixture fixture;
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    source->objects[0].vertices = {{0, 0, 0}, {fixed, 0, 0}, {0, fixed, 0}};
    source->objects[0].primitives.resize(1);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2};
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    drawing::PreparedModel prepared{};
    prepared.objects.resize(1);
    prepared.objects[0].primitives.resize(1);
    prepared.objects[0].primitives[0].flags = drawing::primitive_colored;
    prepared.objects[0].primitives[0].color = ground_index;
    oa::Unit unit{};
    unit.position = {8 * fixed, 0, 8 * fixed};
    unit.id = 7;
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.instance = &instance;
    draw.model.prepared = &prepared;
    draw.model.unit = &unit;
    draw.plan.linked.drawn = true;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.model_count == 1);
    OA_CHECK(fixture.scene.unit_ranges.size() == 1);
    OA_CHECK(fixture.scene.unit_ranges[0].unit_id == 7);
    OA_CHECK(fixture.scene.unit_ranges[0].first_vertex == fixture.scene.terrain_vertex_count);
    OA_CHECK(fixture.scene.unit_ranges[0].vertex_count == 3);
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count + 3);
    // The planner's presentation geometry survives later transforms and record positions.
    draw.shown_position = oa::FixedVec3{9 * fixed, 0, 8 * fixed};
    draw.shown_vertices.push_back(instance.pieces()[0].transformed_vertices);
    const float captured_x = draw.shown_vertices[0][0].x / static_cast<float>(fixed);
    unit.position.x = 20 * fixed;
    instance.pieces()[0].transformed_vertices[0].x += 5 * fixed;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto first = fixture.scene.unit_ranges[0].first_vertex;
    OA_CHECK(std::abs(fixture.scene.vertices[first].x - (9 + captured_x)) < tolerance);
    OA_CHECK(fixture.scene.vertices[first].emission_g == 0);
    unit.build_remaining = 0.5F;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices[first].emission_g > 0);
    OA_CHECK(std::abs(fixture.scene.vertices[first].opacity - 0.5F) < tolerance);
    OA_CHECK(fixture.scene.unit_ranges[0].vertex_count > 3);
    OA_CHECK(fixture.scene.vertices[first].emission_g > fixture.scene.vertices[first].emission_r);
    const float dim_emission = fixture.scene.vertices[first].emission_g;
    fixture.inputs.tick = 30;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const float bright_emission = fixture.scene.vertices[first].emission_g;
    OA_CHECK(bright_emission > dim_emission);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices[first].emission_g == bright_emission);
    const auto construction_vertices = fixture.scene.vertices.size();
    for (const float intensity : {0.0F, 0.5F, 1.0F, 1.5F, 2.0F}) {
        fixture.inputs.nanolathe_intensity = intensity;
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(
            std::abs(fixture.scene.vertices[first].emission_g - bright_emission * intensity) <
            tolerance
        );
        OA_CHECK(fixture.scene.vertices.size() == construction_vertices);
        OA_CHECK(std::abs(fixture.scene.vertices[first].opacity - 0.5F) < tolerance);
    }
    fixture.inputs.nanolathe_intensity = 1;
    fixture.inputs.nanolathe_lighting = false;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices[first].emission_g == 0);
    OA_CHECK(fixture.scene.vertices[first].brightness == 1);
    unit.build_remaining = 1;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.unit_ranges[0].vertex_count == 18);
    for (std::size_t index = first; index < fixture.scene.vertices.size(); ++index)
        OA_CHECK(fixture.scene.vertices[index].opacity == 1);
    unit.build_remaining = 0.1F;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices[first].opacity > 0.95F);
    unit.build_remaining = 0;
    fixture.inputs.nanolathe_lighting = true;
    fixture.draws.spatial_particles.push_back({{9 * fixed, 0, 8 * fixed}, {80, 255, 80}, true});
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices[first].emission_g > 0);
    fixture.inputs.nanolathe_lighting = false;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices[first].emission_g == 0);
    fixture.draws.spatial_particles.clear();
    draw.plan.linked.drawn = false;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.model_count == 0);
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count);
}

/// Clips a flat preview's bright sweep to the same ground strip in every facing.
void directional_preview_scan() {
    Fixture fixture;
    namespace drawing = oa::present::model;
    namespace models = oa::formats::objects3d;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    constexpr uint8_t sweep = 250;
    fixture.palette[sweep * oa::palette_entry_bytes] = 251;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    source->objects[0].vertices = {
        {-8 * fixed, 0, -8 * fixed},
        {8 * fixed, 0, -8 * fixed},
        {8 * fixed, 0, 8 * fixed},
        {-8 * fixed, 0, 8 * fixed}
    };
    source->objects[0].primitives.resize(1);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2, 3};
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    drawing::PreparedModel prepared{};
    prepared.objects.resize(1);
    prepared.objects[0].primitives.resize(1);
    prepared.objects[0].primitives[0].flags = drawing::primitive_colored;
    prepared.objects[0].primitives[0].color = ground_index;
    drawing::ModelState state{};
    oa::Unit unit{};
    unit.position = {8 * fixed, 0, 8 * fixed};
    unit.id = 7;
    unit.build_remaining = 1;
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models.front();
    draw.model.instance = &instance;
    draw.model.prepared = &prepared;
    draw.model.state = &state;
    draw.model.unit = &unit;
    draw.plan.linked.drawn = true;
    for (const auto axis :
         {std::array{0.0F, 1.0F},
          std::array{1.0F, 0.0F},
          std::array{0.0F, -1.0F},
          std::array{-1.0F, 0.0F}}) {
        state.build_bands = drawing::BuildEffectBands{
            .below = drawing::remap_clear,
            .band = drawing::remap_clear,
            .above = drawing::remap_clear,
            .outline = 0xa8,
            .scan = drawing::BuildEffectScan{axis[0], axis[1], -4, -2, sweep}
        };
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(fixture.scene.unit_ranges.size() == 1);
        if (fixture.scene.unit_ranges.size() != 1)
            continue;
        const auto& range = fixture.scene.unit_ranges.front();
        int count = 0;
        for (std::size_t at = range.first_vertex; at < range.first_vertex + range.vertex_count;
             at += 3) {
            if (triangle_color(fixture.scene, at)[0] != 251)
                continue;
            for (std::size_t corner = 0; corner < 3; ++corner) {
                const auto& vertex = fixture.scene.vertices[at + corner];
                const float along = axis[0] * (vertex.x - 8) + axis[1] * (vertex.z - 8);
                OA_CHECK(along >= -4.001F && along <= -1.999F);
            }
            ++count;
        }
        OA_CHECK(count == 2);
    }
}

/// A sweeping preview of a tall, closed model drawn without its fill shows
/// its strip and its outline on the faces toward the camera alone: the
/// strip across the middle lights the top and the south wall, never the
/// bottom or the north wall behind them, and the outline runs round the
/// near faces' edges. Without a camera to cull by, every face is drawn.
void preview_sweep_hides_far_faces() {
    Fixture fixture;
    namespace drawing = oa::present::model;
    namespace models = oa::formats::objects3d;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    constexpr uint8_t sweep = 250;
    constexpr uint8_t outline = 0xa8;
    fixture.palette[sweep * oa::palette_entry_bytes] = 251;
    fixture.palette[outline * oa::palette_entry_bytes] = 252;
    // A box 8 pixels across and 32 tall, each face wound to face out. The
    // model's z runs north.
    constexpr int32_t half = 4 * fixed;
    constexpr int32_t tall = 32 * fixed;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    auto& object = source->objects[0];
    object.vertices = {
        {-half, 0, -half},
        {half, 0, -half},
        {half, 0, half},
        {-half, 0, half},
        {-half, tall, -half},
        {half, tall, -half},
        {half, tall, half},
        {-half, tall, half}
    };
    constexpr std::array<std::array<uint16_t, 4>, 6> faces{{
        {7, 6, 5, 4}, // top
        {0, 1, 2, 3}, // bottom
        {3, 2, 6, 7}, // north
        {4, 5, 1, 0}, // south
        {5, 6, 2, 1}, // east
        {0, 3, 7, 4}  // west
    }};
    object.primitives.resize(faces.size());
    for (std::size_t face = 0; face < faces.size(); ++face)
        object.primitives[face].vertex_indices.assign(faces[face].begin(), faces[face].end());
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    drawing::PreparedModel prepared{};
    prepared.objects.resize(1);
    prepared.objects[0].primitives.resize(faces.size());
    for (uint32_t face = 0; face < faces.size(); ++face) {
        auto& primitive = prepared.objects[0].primitives[face];
        primitive.source_index = face;
        primitive.flags = drawing::primitive_colored;
        primitive.color = ground_index;
    }
    drawing::ModelState state{};
    // Sweeping east, a strip 2 pixels wide across the middle of the box,
    // over its top, its bottom and its north and south walls.
    state.build_bands = drawing::BuildEffectBands{
        .below = drawing::remap_clear,
        .band = drawing::remap_clear,
        .above = drawing::remap_clear,
        .outline = outline,
        .scan = drawing::BuildEffectScan{1, 0, -1, 1, sweep}
    };
    oa::Unit unit{};
    unit.position = {8 * fixed, 0, 8 * fixed};
    unit.id = 7;
    unit.build_remaining = 1;
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models.front();
    draw.model.instance = &instance;
    draw.model.prepared = &prepared;
    draw.model.state = &state;
    draw.model.unit = &unit;
    draw.plan.linked.drawn = true;

    // The strip's triangles on the top, the bottom and the north and south
    // walls, and the outline's.
    struct Counts {
        int top{};
        int bottom{};
        int north{};
        int south{};
        int outline{};
    };

    const auto drawn = [&] {
        Counts counts;
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(fixture.scene.unit_ranges.size() == 1);
        if (fixture.scene.unit_ranges.size() != 1)
            return counts;
        const auto& range = fixture.scene.unit_ranges.front();
        for (std::size_t at = range.first_vertex; at < range.first_vertex + range.vertex_count;
             at += 3) {
            const auto red = triangle_color(fixture.scene, at)[0];
            if (red == 252) {
                ++counts.outline;
                continue;
            }
            if (red != 251)
                continue;
            const auto all = [&](auto on) {
                return on(fixture.scene.vertices[at]) && on(fixture.scene.vertices[at + 1]) &&
                       on(fixture.scene.vertices[at + 2]);
            };
            const auto near = [](float value, float to) { return std::abs(value - to) < 0.001F; };
            if (all([&](const auto& vertex) { return near(vertex.height, 32); }))
                ++counts.top;
            else if (all([&](const auto& vertex) { return near(vertex.height, 0); }))
                ++counts.bottom;
            else if (all([&](const auto& vertex) { return near(vertex.z, 4); }))
                ++counts.north;
            else if (all([&](const auto& vertex) { return near(vertex.z, 12); }))
                ++counts.south;
        }
        return counts;
    };
    // The camera above and to the south: two triangles of strip on each of
    // the two near faces it crosses, and two of outline on each of their
    // eight edges.
    fixture.inputs.view_direction = {0, 1, 0.5F};
    const auto culled = drawn();
    OA_CHECK(culled.top == 2 && culled.south == 2);
    OA_CHECK(culled.bottom == 0 && culled.north == 0);
    OA_CHECK(culled.outline == 2 * 4 * 2);
    fixture.inputs.view_direction = {};
    const auto every = drawn();
    OA_CHECK(every.top == 2 && every.south == 2 && every.bottom == 2 && every.north == 2);
    OA_CHECK(every.outline == 6 * 4 * 2);
}

/// One upright wall seen from its front or back.
struct SingleWall {
    oa::sim::model_runtime::Instance instance{};
    oa::present::model::PreparedModel wall{};
    oa::Unit unit{};

    SingleWall(Fixture& fixture, uint8_t color) {
        namespace models = oa::formats::objects3d;
        namespace drawing = oa::present::model;
        auto source = std::make_shared<models::Model>();
        source->objects.resize(1);
        constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
        source->objects[0].vertices = {{0, 0, 0}, {fixed, 0, 0}, {0, fixed, 0}};
        source->objects[0].primitives.resize(1);
        source->objects[0].primitives[0].vertex_indices = {0, 1, 2};
        instance = oa::sim::model_runtime::make_instance(source);
        instance.rebuild_transforms();
        wall.objects.resize(1);
        wall.objects[0].primitives.resize(1);
        wall.objects[0].primitives[0].flags = drawing::primitive_colored;
        wall.objects[0].primitives[0].color = color;
        unit.position = {8 * fixed, 0, 8 * fixed};
        unit.id = 7;
        fixture.draws.models.resize(1);
        auto& draw = fixture.draws.models[0];
        draw.model.instance = &instance;
        draw.model.prepared = &wall;
        draw.model.unit = &unit;
        draw.plan.linked.drawn = true;
    }
};

/// A unit near enough for its model keeps to the edge of the known ground as a
/// unit's marker does, by the painted point it stands at.
void unit_model_at_the_edge_of_sight() {
    constexpr int32_t cells = 8;
    constexpr int32_t side = cells * tile_edge;
    // The first unknown column, and the first known row.
    constexpr int32_t right = 6 * tile_edge;
    constexpr int32_t top = 2 * tile_edge;
    for (const bool line_of_sight : {true, false}) {
        Fixture fixture;
        wide_terrain(fixture, cells, cells);
        std::array<uint16_t, std::size_t{cells} * cells> known{};
        std::array<uint16_t, std::size_t{cells} * cells> seen{};
        for (int32_t row = 0; row < cells; ++row)
            for (int32_t column = 0; column < cells; ++column)
                if (column * tile_edge < right && row * tile_edge >= top) {
                    const auto at = static_cast<std::size_t>(row * cells + column);
                    known[at] = viewer_bit;
                    seen[at] = 1;
                }
        auto& in = fixture.inputs;
        in.sight.mapping = true;
        in.sight.line_of_sight = line_of_sight;
        in.sight.player_bits = known;
        in.sight.coverage = seen;
        in.sight.width = in.sight.height = cells;
        in.clip_width = in.clip_height = side;
        constexpr float middle = side / 2.0F;
        OA_CHECK(
            oa::app::renderer_live_camera::projection(
                {30, -20, true}, {middle, 0, middle, middle, middle, 1}, in.clip_projection
            )
        );
        SingleWall model(fixture, ground_index);

        struct Place {
            int32_t x, height, z;
            bool drawn;
        };

        // A height of 40 stands 20 pixels up the picture.
        for (const auto& [x, height, z, drawn] :
             {Place{right - 1, 0, side / 2, true},
              {right, 0, side / 2, false},
              {right + 1, 0, side / 2, false},
              {side / 2, 0, top, true},
              {side / 2, 0, top - 1, false},
              {side / 2, 40, top + 20, true},
              {side / 2, 40, top + 19, false}}) {
            constexpr int32_t fixed = 65536;
            model.unit.position = {x * fixed, height * fixed, z * fixed};
            OA_CHECK(live::build(in, fixture.scene, fixture.error));
            OA_CHECK(fixture.scene.model_count == (drawn ? 1U : 0U));
            OA_CHECK(fixture.scene.unit_ranges.empty() != drawn);
        }
    }
}

/// A pictured unit's walls of the image key draw nothing, as its picture
/// leaves them clear, while a unit drawn flat keeps them as a colour; a
/// cloaked unit, or every unit under the debug overlay, is drawn at half
/// opacity after the opaque units, and keeps its range for picking.
void model_key_walls_and_cloak() {
    Fixture fixture;
    namespace drawing = oa::present::model;
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    SingleWall model(fixture, drawing::image_key);
    auto& unit = model.unit;
    drawing::ModelState state{};
    state.image = oa::present::create_sprite(8, 8);
    auto& draw = fixture.draws.models[0];
    draw.model.state = &state;
    draw.plan.model.from_image = true;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    check_deferred_image_draw(fixture.inputs, state);
    OA_CHECK(fixture.scene.model_count == 1);
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count);
    auto detailed = fixture.inputs;
    detailed.unit_marker_pixels = 5;
    detailed.clip_width = detailed.clip_height = 128;
    detailed.clip_projection = {1, 0, 0, 0, 0, -0.5F, 1, 0, 0, -0.001F, 0, 0.5F};
    check_deferred_image_draw(detailed, state);
    draw.plan.model.from_image = false;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    check_deferred_image_draw(fixture.inputs, state);
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count + 3);

    // A cloaked unit first in the plan, an opaque one after it.
    drawing::PreparedModel solid = model.wall;
    solid.objects[0].primitives[0].color = alternate_index;
    draw.model.prepared = &solid;
    unit.state_flags = OA_UNIT_STATE_CLOAKED;
    oa::Unit other = unit;
    other.id = 8;
    other.state_flags = 0;
    other.position.x += 2 * fixed;
    fixture.draws.models.push_back(draw);
    fixture.draws.models[1].model.unit = &other;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    check_deferred_image_draw(fixture.inputs, state);
    OA_CHECK(fixture.scene.unit_ranges.size() == 2);
    const auto range_of = [&](uint16_t id) {
        for (const auto& range : fixture.scene.unit_ranges)
            if (range.unit_id == id)
                return range;
        return live::UnitRange{};
    };
    const auto cloaked = range_of(7);
    const auto opaque = range_of(8);
    OA_CHECK(cloaked.vertex_count == 3 && opaque.vertex_count == 3);
    OA_CHECK(cloaked.first_vertex > opaque.first_vertex);
    OA_CHECK(std::abs(fixture.scene.vertices[cloaked.first_vertex].opacity - 0.5F) < tolerance);
    OA_CHECK(fixture.scene.vertices[opaque.first_vertex].opacity == 1);
    OA_CHECK(std::abs(fixture.scene.vertices[cloaked.first_vertex].x - 8) < tolerance);
    fixture.inputs.translucent_units = true;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    check_deferred_image_draw(fixture.inputs, state);
    OA_CHECK(std::abs(fixture.scene.vertices[range_of(8).first_vertex].opacity - 0.5F) < tolerance);
}

/// A unit a graphics pack's shader draws is held back with the translucent
/// units and listed with its range and the inputs its shader reads: one
/// cloaked unit taken by a cloak shader, one hit unit by a flash shader.
/// Until the renderer has compiled them, neither is listed and the hit unit
/// is drawn where it was.
void model_pack_shading() {
    Fixture fixture;
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace shaders = oa::present::shader_packs;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    source->objects[0].vertices = {{0, 0, 0}, {fixed, 0, 0}, {0, fixed, 0}};
    source->objects[0].primitives.resize(1);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2};
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    drawing::PreparedModel solid{};
    solid.objects.resize(1);
    solid.objects[0].primitives.resize(1);
    solid.objects[0].primitives[0].flags = drawing::primitive_colored;
    solid.objects[0].primitives[0].color = alternate_index;
    drawing::ModelState state{};
    state.image = oa::present::create_sprite(8, 8);
    oa::Unit cloaked{};
    cloaked.position = {8 * fixed, 0, 8 * fixed};
    cloaked.id = 7;
    cloaked.type_index = 1;
    cloaked.health = 300;
    cloaked.owner_index = 2;
    cloaked.state_flags = OA_UNIT_STATE_CLOAKED;
    oa::Unit hit = cloaked;
    hit.id = 8;
    hit.state_flags = 0;
    hit.damage_countdown = 0x3c;
    hit.position.x += 2 * fixed;
    fixture.draws.models.resize(2);
    for (std::size_t index = 0; index < 2; ++index) {
        auto& draw = fixture.draws.models[index];
        draw.model.instance = &instance;
        draw.model.prepared = &solid;
        draw.model.state = &state;
        draw.plan.linked.drawn = true;
    }
    fixture.draws.models[0].model.unit = &hit;
    fixture.draws.models[1].model.unit = &cloaked;
    fixture.inputs.owner_colors[2] = {255, 0, 51};
    fixture.inputs.tick = 60;

    shaders::UnitShading shading;
    std::vector<shaders::InstalledShader> installed(2);
    installed[0].priority = 1;
    installed[0].shader.manifest.draws = shaders::Draws::cloaked;
    installed[1].shader.manifest.draws = shaders::Draws::damaged;
    shading.set_shaders(std::move(installed));
    std::vector<shaders::TypeFacts> facts(2);
    facts[1] = {shaders::name_number("arm"), shaders::name_number("armpw"), 600};
    shading.set_types(std::move(facts), {}, nullptr, nullptr);
    fixture.inputs.unit_shading = &shading;

    const auto range_of = [&](uint16_t id) {
        for (const auto& range : fixture.scene.unit_ranges)
            if (range.unit_id == id)
                return range;
        return live::UnitRange{};
    };
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.shaded_ranges.empty());
    OA_CHECK(!live::shaders_draw(*live::BoundTestInputs(fixture.inputs).get().frame, shading));
    OA_CHECK(range_of(8).first_vertex < range_of(7).first_vertex);

    shading.set_state(0, shaders::ShaderState::ready);
    shading.set_state(1, shaders::ShaderState::ready);
    OA_CHECK(live::shaders_draw(*live::BoundTestInputs(fixture.inputs).get().frame, shading));
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto& shaded = fixture.scene.shaded_ranges;
    OA_CHECK(shaded.size() == 2);
    if (shaded.size() != 2)
        return;
    // Both held back, in the plan's order, after the opaque scene.
    OA_CHECK(shaded[0].first_vertex == range_of(8).first_vertex);
    OA_CHECK(shaded[0].vertex_count == 3);
    OA_CHECK(shaded[0].shader == 1);
    OA_CHECK(shaded[1].first_vertex == range_of(7).first_vertex);
    OA_CHECK(shaded[1].shader == 0);
    OA_CHECK(shaded[1].first_vertex == shaded[0].first_vertex + 3);
    OA_CHECK(fixture.scene.vertices[shaded[0].first_vertex].opacity == 1);
    OA_CHECK(std::abs(fixture.scene.vertices[shaded[1].first_vertex].opacity - 0.5F) < tolerance);
    // The block: team colour, health 300 of 600, finished, the hit a
    // quarter of its countdown ago, two seconds in, then cloaked, side and
    // name.
    const auto& hit_block = shaded[0].block;
    OA_CHECK(hit_block[0] == std::bit_cast<uint32_t>(1.0F));
    OA_CHECK(hit_block[2] == std::bit_cast<uint32_t>(0.2F));
    OA_CHECK(hit_block[4] == std::bit_cast<uint32_t>(0.5F));
    OA_CHECK(hit_block[5] == std::bit_cast<uint32_t>(1.0F));
    OA_CHECK(hit_block[6] == std::bit_cast<uint32_t>(0.25F));
    OA_CHECK(hit_block[7] == std::bit_cast<uint32_t>(2.0F));
    OA_CHECK(hit_block[8] == 0);
    OA_CHECK(hit_block[10] == shaders::name_number("ARM"));
    OA_CHECK(hit_block[11] == shaders::name_number("ARMPW"));
    OA_CHECK(shaded[1].block[8] == 1);
    OA_CHECK(shaded[1].block[6] == 0);
}

/// Team textures share only matching frames, and the next build observes edits.
void model_material_lifetime() {
    Fixture fixture;
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    source->objects[0].vertices = {{0, 0, 0}, {fixed, 0, 0}, {fixed, fixed, 0}, {0, fixed, 0}};
    source->objects[0].primitives.resize(2);
    for (auto& primitive : source->objects[0].primitives)
        primitive.vertex_indices = {0, 1, 2, 3};
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    drawing::TextureSequence texture;
    texture.frames.resize(2);
    std::array<uint8_t, 2> pixels{ground_index, alternate_index};
    for (std::size_t i = 0; i < texture.frames.size(); ++i) {
        auto& frame = texture.frames[i];
        frame.width = frame.height = 1;
        frame.encoding = OA_SPRITE_RAW;
        frame.data = &pixels[i];
    }
    drawing::PreparedModel prepared;
    prepared.objects.resize(1);
    prepared.objects[0].primitives.resize(2);
    for (uint32_t i = 0; i < 2; ++i) {
        auto& primitive = prepared.objects[0].primitives[i];
        primitive.source_index = i;
        primitive.flags = drawing::primitive_animated | drawing::primitive_team;
        primitive.texture = &texture;
    }
    std::array<oa::Unit, 2> units{};
    fixture.draws.models.resize(2);
    fixture.inputs.team_colors[1] = 1;
    for (std::size_t i = 0; i < units.size(); ++i) {
        units[i].position = {8 * fixed, 0, 8 * fixed};
        units[i].owner_index = static_cast<uint8_t>(i);
        units[i].id = static_cast<uint16_t>(i + 1);
        auto& draw = fixture.draws.models[i];
        draw.model.instance = &instance;
        draw.model.prepared = &prepared;
        draw.model.unit = &units[i];
        draw.plan.linked.drawn = true;
    }
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.unit_ranges.size() == 2);
    OA_CHECK(
        triangle_color(fixture.scene, fixture.scene.unit_ranges[0].first_vertex)[0] ==
        ground_color[0]
    );
    OA_CHECK(
        triangle_color(fixture.scene, fixture.scene.unit_ranges[1].first_vertex)[0] ==
        alternate_color[0]
    );
    pixels[0] = alternate_index;
    fixture.palette[alternate_index * oa::palette_entry_bytes] = 77;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(triangle_color(fixture.scene, fixture.scene.unit_ranges[0].first_vertex)[0] == 77);
    // A wholly off-crop animated model can be skipped, but high altitude is
    // outside the terrain crop's guaranteed height range and stays conservative.
    fixture.inputs.sight.mapping = fixture.inputs.sight.line_of_sight = false;
    units[0].position.x = units[1].position.x = 500 * fixed;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.model_count == 0);
    units[0].position.x = units[1].position.x = 33 * fixed;
    for (auto& draw : fixture.draws.models) {
        draw.shown_vertices.push_back(instance.pieces()[0].transformed_vertices);
        draw.shown_vertices[0][0].x -= 4 * fixed;
    }
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.model_count == 2);
    units[0].position.x = units[1].position.x = 500 * fixed;
    units[0].position.y = units[1].position.y = 300 * fixed;
    fixture.inputs.sight.mapping = fixture.inputs.sight.line_of_sight = false;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.model_count == 2);
    // An explicit GPU screen transform culls every altitude. This view looks
    // directly across the high models, independently of the terrain crop.
    fixture.inputs.clip_projection = {1, 0, 0, 0, 0, 1, 0, -299, 0, 0, 1, 0};
    fixture.inputs.clip_width = fixture.inputs.clip_height = 32;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.model_count == 0);
    units[0].position.x = units[1].position.x = 8 * fixed;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.model_count == 2);
    units[0].position.x = units[1].position.x = 33 * fixed;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.model_count == 2);
    units[0].position.y = units[1].position.y = 400 * fixed;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.model_count == 0);
    fixture.inputs.clip_width = fixture.inputs.clip_height = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.model_count == 2);
}

/// Opposite faces sharing one plane show the face toward the current camera.
void model_face_winding() {
    Fixture fixture;
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    auto& object = source->objects[0];
    object.vertices = {{0, 0, 0}, {fixed, 0, 0}, {0, fixed, 0}};
    object.primitives.resize(2);
    object.primitives[0].vertex_indices = {0, 1, 2};
    object.primitives[1].vertex_indices = {0, 2, 1};
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    drawing::PreparedModel prepared{};
    prepared.objects.resize(1);
    prepared.objects[0].primitives.resize(2);
    for (uint32_t index = 0; index < 2; ++index) {
        auto& primitive = prepared.objects[0].primitives[index];
        primitive.source_index = index;
        primitive.flags = drawing::primitive_colored;
        primitive.color = index == 0 ? ground_index : alternate_index;
    }
    oa::Unit unit{};
    unit.id = 7;
    unit.position = {8 * fixed, 0, 8 * fixed};
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.instance = &instance;
    draw.model.prepared = &prepared;
    draw.model.unit = &unit;
    draw.plan.linked.drawn = true;
    fixture.inputs.view_direction = {0, 1, 0.5F};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.unit_ranges[0].vertex_count == 3);
    const auto front = triangle_color(fixture.scene, fixture.scene.terrain_vertex_count);
    OA_CHECK(front[0] == ground_color[0]);
    fixture.inputs.view_direction = {0, -1, -0.5F};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.unit_ranges[0].vertex_count == 3);
    const auto back = triangle_color(fixture.scene, fixture.scene.terrain_vertex_count);
    OA_CHECK(back[0] == alternate_color[0]);
}

/// Nano particles preserve altitude, emit light and disappear outside current sight.
void spatial_particles() {
    Fixture fixture;
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    fixture.draws.spatial_particles.push_back(
        {{8 * fixed, 20 * fixed, 20 * fixed}, {80, 255, 80}, true}
    );
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.particle_count == 1);
    OA_CHECK(fixture.scene.nano_particle_count == 1);
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count + 48);
    for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
         ++i) {
        const auto& vertex = fixture.scene.vertices[i];
        OA_CHECK(vertex.height >= 17 && vertex.height <= 23);
        OA_CHECK(vertex.emission_g == 1);
    }
    const auto first_particle = fixture.scene.terrain_vertex_count;
    for (const float intensity : {0.5F, 1.0F, 1.5F, 2.0F}) {
        fixture.inputs.nanolathe_intensity = intensity;
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count + 48);
        OA_CHECK(
            std::abs(fixture.scene.vertices[first_particle + 24].opacity - 0.16F * intensity) <
            tolerance
        );
        for (std::size_t i = first_particle; i < fixture.scene.vertices.size(); ++i) {
            const auto& vertex = fixture.scene.vertices[i];
            OA_CHECK(vertex.emission_r >= 0 && vertex.emission_r <= 1);
            OA_CHECK(vertex.emission_g >= 0 && vertex.emission_g <= 1);
            OA_CHECK(vertex.emission_b >= 0 && vertex.emission_b <= 1);
            OA_CHECK(vertex.height >= 17 && vertex.height <= 23);
        }
    }
    fixture.inputs.nanolathe_intensity = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count + 24);
    OA_CHECK(fixture.scene.vertices[first_particle].emission_g == 0);
    fixture.inputs.nanolathe_intensity = 1;
    fixture.inputs.nanolathe_lighting = false;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.nano_particle_count == 1);
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count + 24);
    const auto first = fixture.scene.terrain_vertex_count;
    OA_CHECK(fixture.scene.vertices[first].emission_g == 0);
    const std::array<uint8_t, 4> untinted_colour{80, 255, 80, 255};
    OA_CHECK(triangle_color(fixture.scene, first) == untinted_colour);
    fixture.coverage[0] = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.particle_count == 0);
    OA_CHECK(fixture.scene.nano_particle_count == 0);
    fixture.mapped[0] = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.particle_count == 0);
    OA_CHECK(fixture.scene.nano_particle_count == 0);
}

/// Particle clipping retains glow crossing viewport edges and keeps RGB materials distinct.
void particle_screen_bounds() {
    Fixture fixture;
    constexpr int32_t fixed = 65536;
    fixture.inputs.sight.mapping = fixture.inputs.sight.line_of_sight = false;
    fixture.inputs.clip_projection = {1, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0};
    fixture.inputs.clip_width = fixture.inputs.clip_height = 32;
    fixture.draws.spatial_particles = {
        {{-2 * fixed, 300 * fixed, 8 * fixed}, {80, 255, 80}, true},
        {{34 * fixed, 300 * fixed, 8 * fixed}, {80, 255, 80}, true},
        {{36 * fixed, 300 * fixed, 8 * fixed}, {255, 80, 80}, true},
        {{8 * fixed, 300 * fixed, 8 * fixed}, {255, 80, 80}, false}
    };
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.particle_count == 3);
    OA_CHECK(fixture.scene.nano_particle_count == 2);
    const auto last = fixture.scene.vertices.size() - 3;
    const std::array<uint8_t, 4> red{255, 80, 80, 255};
    OA_CHECK(triangle_color(fixture.scene, last) == red);
    fixture.inputs.nanolathe_lighting = false;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.particle_count == 1);
    OA_CHECK(fixture.scene.nano_particle_count == 0);
    fixture.draws.spatial_particles.back().color = {25, 50, 75};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const std::array<uint8_t, 4> changed{25, 50, 75, 255};
    OA_CHECK(triangle_color(fixture.scene, fixture.scene.terrain_vertex_count) == changed);
}

/// A low feature follows both triangles of a height cell while a tree remains upright.
void terrain_decals() {
    Fixture fixture;
    for (std::size_t i = 0; i < fixture.map.attributes.size(); ++i)
        fixture.map.attributes[i].height = static_cast<uint8_t>(i * 2);
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = 24;
    frame.height = 24;
    frame.pixels.assign(frame.width * frame.height, ground_index);
    frame.coverage.assign(frame.width * frame.height, 1);
    fixture.draws.sprites.push_back({&frame, {4, 4}, false, true, true});
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() > fixture.scene.terrain_vertex_count + 6);
    for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
         ++i) {
        const auto& vertex = fixture.scene.vertices[i];
        const float y = vertex.z - vertex.height * 0.5F;
        OA_CHECK(vertex.x >= 4 - tolerance && vertex.x <= 28 + tolerance);
        OA_CHECK(y >= 4 - 0.026F && y <= 28 + tolerance);
        const int32_t column = static_cast<int32_t>(vertex.x) / cell_edge;
        const int32_t row = static_cast<int32_t>(vertex.z) / cell_edge;
        const auto at = [&](int32_t x, int32_t z) {
            return static_cast<float>(
                fixture.map.attributes[std::min(z, 1) * 2 + std::min(x, 1)].height
            );
        };
        const float dx = (vertex.x - column * cell_edge) / cell_edge;
        const float dy = (vertex.z - row * cell_edge) / cell_edge;
        const float a = at(column, row);
        const float b = at(column + 1, row);
        const float c = at(column + 1, row + 1);
        const float d = at(column, row + 1);
        const float height =
            dx >= dy ? a + dx * (b - a) + dy * (c - b) : a + dy * (d - a) + dx * (c - d);
        OA_CHECK(std::abs(vertex.height - height - 0.05F) < tolerance);
    }
    fixture.draws.sprites[0].terrain_decal = false;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count + 6);
    const float z = fixture.scene.vertices[fixture.scene.terrain_vertex_count].z;
    for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size(); ++i)
        OA_CHECK(fixture.scene.vertices[i].z == z);
}

/// What lies on the sea bed moves with the swells the vertex stage moves
/// the ground by, and a feature's top standing out of the water stays.
void sea_bed_follows_swells() {
    Fixture fixture;
    fixture.inputs.sea_level = 32;
    fixture.inputs.water.wind.strength = 1;
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = frame.height = 24;
    frame.pixels.assign(frame.width * frame.height, ground_index);
    frame.coverage.assign(frame.width * frame.height, 1);
    fixture.draws.sprites.push_back({&frame, {4, 4}, false, true, true});
    fixture.draws.sprites.back().world_position =
        oa::present::scene::FixedPoint{16 * 65536, 0, 16 * 65536};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto still = fixture.scene.vertices;
    fixture.inputs.water.ripples = 1;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == still.size());
    bool moved = false;
    for (std::size_t i = 0; i < std::min(still.size(), fixture.scene.vertices.size()); ++i) {
        const auto& before = still[i];
        const auto& after = fixture.scene.vertices[i];
        if (i < fixture.scene.terrain_vertex_count) {
            // The ground itself moves in the vertex stage.
            OA_CHECK(after.x == before.x && after.z == before.z);
            continue;
        }
        const float depth = 32 - before.height;
        const auto offset = oa::app::renderer_water_surface::art_offset(
            before.x, before.z + depth * 0.5F, fixture.inputs.water.wind, 0
        );
        OA_CHECK(std::abs(after.x - before.x - offset[0]) < tolerance);
        OA_CHECK(std::abs(after.z - before.z - offset[1]) < tolerance);
        moved = moved || after.x != before.x;
    }
    OA_CHECK(moved);
    // An upright feature at the sea bed keeps the top it shows above water.
    frame.origin_y = frame.height;
    fixture.draws.sprites.back().terrain_decal = false;
    fixture.draws.sprites.back().world_position =
        oa::present::scene::FixedPoint{16 * 65536, 20 * 65536, 16 * 65536};
    fixture.inputs.water.ripples = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto upright = fixture.scene.vertices;
    fixture.inputs.water.ripples = 1;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    bool foot_moved = false, top_stayed = false;
    for (std::size_t i = fixture.scene.terrain_vertex_count;
         i < std::min(upright.size(), fixture.scene.vertices.size());
         ++i) {
        if (upright[i].height >= 32) {
            OA_CHECK(fixture.scene.vertices[i].x == upright[i].x);
            top_stayed = true;
        } else {
            foot_moved = foot_moved || fixture.scene.vertices[i].x != upright[i].x;
        }
    }
    OA_CHECK(foot_moved && top_stayed);
    // Dry ground's features stay.
    fixture.inputs.sea_level = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto dry = fixture.scene.vertices;
    fixture.inputs.water.ripples = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == dry.size());
    for (std::size_t i = 0; i < std::min(dry.size(), fixture.scene.vertices.size()); ++i)
        OA_CHECK(fixture.scene.vertices[i].x == dry[i].x);
}

/// Only the map's water art takes the water's effects on the ground: the
/// ground of a river's bank painted as rock under the sea takes none of
/// them, what lies on the bank stays still while what lies on the river's
/// bed moves, and the coastal waves' foam keeps off the bank and runs along
/// the painted waterline.
void water_art_keeps_banks_still() {
    namespace bank = oa::app::water_bank_test;
    Fixture fixture;
    fixture.map = bank::river_map();
    const auto palette = bank::river_palette();
    for (std::size_t entry = 0; entry < 256; ++entry)
        for (std::size_t channel = 0; channel < 3; ++channel)
            fixture.palette[entry * oa::palette_entry_bytes + channel] =
                palette[entry * 3 + channel];
    oa::app::renderer_water::SurfaceCache surface;
    surface.reset(fixture.map, palette);
    fixture.inputs.sight.mapping = false;
    fixture.inputs.sight.line_of_sight = false;
    fixture.inputs.right = int32_t(bank::cells_across * bank::cell);
    fixture.inputs.bottom = int32_t(bank::cells_down * bank::cell);
    fixture.inputs.sea_level = int32_t(bank::sea_level);
    fixture.inputs.water_surface = &surface;
    fixture.inputs.water.wind.strength = 1;
    // The bank a cell in from its edges, the painted waterline's cell, the
    // river a cell out from its shore, in map pixels across; and the rows
    // whose water plane lies within the map.
    const auto on_bank = [](float x) {
        return x >= float((bank::bank_column + 1) * bank::cell) &&
               x <= float((bank::shallow_column - 1) * bank::cell - bank::cell / 2);
    };
    const auto at_waterline = [](float x) {
        return x >= float(bank::shallow_column * bank::cell) &&
               x <= float((bank::shallow_column + 1) * bank::cell);
    };
    const auto in_river = [](float x) { return x >= float((bank::deep_column + 1) * bank::cell); };
    const float last_row = float(bank::cells_down * bank::cell) - bank::sea_level * 0.5F - 16;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    bool bank_ground = false, river_ground = false;
    for (std::size_t i = 0; i < fixture.scene.terrain_vertex_count; ++i) {
        const auto& vertex = fixture.scene.vertices[i];
        if (vertex.z - vertex.height * 0.5F > last_row)
            continue;
        if (on_bank(vertex.x)) {
            OA_CHECK(vertex.water_art < 0.01F);
            bank_ground = true;
        }
        if (in_river(vertex.x)) {
            OA_CHECK(vertex.water_art > 0.95F);
            river_ground = true;
        }
    }
    OA_CHECK(bank_ground && river_ground);
    // A feature lying on the bank and one lying on the river's bed.
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = frame.height = 24;
    frame.pixels.assign(frame.width * frame.height, ground_index);
    frame.coverage.assign(frame.width * frame.height, 1);
    const auto lay = [&](uint32_t column, uint8_t height) {
        fixture.draws.sprites.push_back({&frame, {4, 4}, false, true, true});
        const float x = bank::middle(column), z = bank::middle(8) + height * 0.5F;
        fixture.draws.sprites.back().world_position = oa::present::scene::FixedPoint{
            int32_t(x * 65536), int32_t(height) * 65536, int32_t(z * 65536)
        };
    };
    lay(bank::bank_column + 4, bank::bank_height);
    lay(bank::deep_column + 8, bank::deep_height);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto still = fixture.scene.vertices;
    fixture.inputs.water.ripples = 1;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == still.size());
    bool bank_feature = false, bed_feature = false, bed_moved = false;
    for (std::size_t i = fixture.scene.terrain_vertex_count;
         i < std::min(still.size(), fixture.scene.vertices.size());
         ++i) {
        const auto& before = still[i];
        const auto& after = fixture.scene.vertices[i];
        if (before.x < float(bank::shallow_column * bank::cell)) {
            OA_CHECK(after.x == before.x && after.z == before.z);
            OA_CHECK(after.water_art < 0.01F);
            bank_feature = true;
        } else {
            OA_CHECK(after.water_art > 0.95F);
            bed_moved = bed_moved || after.x != before.x || after.z != before.z;
            bed_feature = true;
        }
    }
    OA_CHECK(bank_feature && bed_feature && bed_moved);
    fixture.draws.sprites.clear();
    // The foam: none on the bank, which lies shallower than the foam's
    // depth; along the painted waterline, its depth counted from there.
    fixture.inputs.water.ripples = 0;
    fixture.inputs.water.coastal_waves = 1;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    bool waterline = false;
    for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
         ++i) {
        const auto& vertex = fixture.scene.vertices[i];
        if (vertex.terrain_size != -2)
            continue;
        if (on_bank(vertex.x))
            OA_CHECK(vertex.water_art < 0.01F);
        if (in_river(vertex.x))
            OA_CHECK(vertex.terrain_x > 16);
        waterline = waterline || (at_waterline(vertex.x) && vertex.terrain_x > 0 &&
                                  vertex.terrain_x < 24 && vertex.water_art > 0.3F);
    }
    OA_CHECK(waterline);
    // Without the cache the bank takes the foam as the sea's depth gives it.
    fixture.inputs.water_surface = nullptr;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(
        std::any_of(
            fixture.scene.vertices.begin(), fixture.scene.vertices.end(), [&](const auto& vertex) {
                return vertex.terrain_size == -2 && on_bank(vertex.x) && vertex.water_art == 1 &&
                       std::abs(vertex.terrain_x - 15) < tolerance;
            }
        )
    );
}

/// Repeated frame references share materials only for the current build.
void sprite_material_lifetime() {
    Fixture fixture;
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = frame.height = 8;
    frame.pixels.assign(64, ground_index);
    frame.coverage.assign(64, 1);
    fixture.draws.sprites.push_back({&frame, {4, 4}, false, true, true});
    fixture.draws.sprites.push_back({&frame, {20, 20}, false, true, true});
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.sprite_count == 2);
    auto color = triangle_color(fixture.scene, fixture.scene.terrain_vertex_count);
    OA_CHECK(color[0] == ground_color[0]);
    frame.pixels.assign(64, alternate_index);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    color = triangle_color(fixture.scene, fixture.scene.terrain_vertex_count);
    OA_CHECK(color[0] == alternate_color[0]);
    fixture.palette[alternate_index * oa::palette_entry_bytes] = 77;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    color = triangle_color(fixture.scene, fixture.scene.terrain_vertex_count);
    OA_CHECK(color[0] == 77);
    // The same frame may be a coloured decal and a black shadow in one pass.
    fixture.draws.sprites[1].shadow = true;
    fixture.draws.shadow_level = oa::present::model::shadow_full_level;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    color = triangle_color(fixture.scene, fixture.scene.vertices.size() - 3);
    OA_CHECK(color[0] == 0 && color[1] == 0 && color[2] == 0);
}

/// Persistent counters distinguish the first packing source and charge cache misses only.
void persistent_material_sources() {
    namespace timers = oa::app::bench_timers;
    Fixture fixture;
    std::fill_n(fixture.palette.begin() + 3 * oa::palette_entry_bytes, 3, 70);
    std::fill_n(fixture.palette.begin() + 4 * oa::palette_entry_bytes, 3, 130);
    fixture.set_gray_table();
    std::array<oa::formats::gaf::RenderedFrame, 4> frames{};
    constexpr std::array<uint8_t, 4> colors{ground_index, alternate_index, 110, 3};
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    for (std::size_t index = 0; index < frames.size(); ++index) {
        auto& frame = frames[index];
        frame.width = frame.height = 4;
        frame.pixels.assign(16, colors[index]);
        frame.coverage.assign(16, 1);
        fixture.draws.sprites.push_back({&frame, {4, 4}});
    }
    fixture.draws.sprites[0].on_map = true;
    fixture.draws.sprites[1].world_position =
        oa::present::scene::FixedPoint{8 * fixed, 8 * fixed, 16 * fixed};
    fixture.draws.sprites[2].world_position =
        oa::present::scene::FixedPoint{8 * fixed, 0, 16 * fixed};
    fixture.draws.sprites[3].shadow = true;
    fixture.draws.shadow_level = oa::present::model::shadow_full_level;
    fixture.draws.draws.push_back({oa::app::WorldDrawKind::lit_sprite, 2});
    timers::reset(true);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto first = timers::timers.totals;
    const auto kind = [](timers::MaterialKind value) { return static_cast<std::size_t>(value); };
    OA_CHECK(first.persistent_materials[kind(timers::MaterialKind::surface)] == 0);
    OA_CHECK(first.persistent_materials[kind(timers::MaterialKind::scenery)] == 2);
    for (const auto value : {
             timers::MaterialKind::effect, timers::MaterialKind::light, timers::MaterialKind::shadow
         }) {
        OA_CHECK(first.persistent_materials[kind(value)] == 1);
        OA_CHECK(first.persistent_texels[kind(value)] == 16);
    }
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto reused = timers::totals_since(timers::timers.totals, first);
    for (std::size_t index = 0; index < timers::material_kind_count; ++index) {
        OA_CHECK(reused.persistent_materials[index] == 0);
        OA_CHECK(reused.persistent_texels[index] == 0);
        OA_CHECK(reused.persistent_row_texels[index] == 0);
    }
    frames[1].pixels[0] = 3;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto changed = timers::totals_since(timers::timers.totals, first);
    OA_CHECK(changed.persistent_materials[kind(timers::MaterialKind::effect)] == 0);
    OA_CHECK(changed.persistent_texels[kind(timers::MaterialKind::effect)] == 0);
    OA_CHECK(fixture.scene.frame.effect_area == 16);
    auto sum = first;
    timers::add_totals(sum, changed);
    OA_CHECK(sum.persistent_materials == timers::timers.totals.persistent_materials);
    OA_CHECK(sum.persistent_texels == timers::timers.totals.persistent_texels);
    OA_CHECK(sum.persistent_row_texels == timers::timers.totals.persistent_row_texels);
    timers::reset(false);
    fixture.scene = {};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(timers::timers.totals.persistent_materials == timers::Totals{}.persistent_materials);

    // A wide mask starts a new skyline row: the counter includes its row's
    // unused columns, rather than reporting those as painted texels.
    Fixture wide;
    oa::formats::gaf::RenderedFrame mask{};
    mask.width = 2000;
    mask.height = 200;
    mask.pixels.assign(400'000, 110);
    mask.coverage.assign(400'000, 1);
    wide.draws.sprites.push_back({&mask, {4, 4}});
    wide.draws.draws.push_back({oa::app::WorldDrawKind::lit_sprite, 0});
    timers::reset(true);
    OA_CHECK(live::build(wide.inputs, wide.scene, wide.error));
    const auto light = kind(timers::MaterialKind::light);
    OA_CHECK(timers::timers.totals.persistent_materials[light] == 1);
    OA_CHECK(timers::timers.totals.persistent_texels[light] == 400'000);
    OA_CHECK(timers::timers.totals.persistent_row_texels[light] == 200 * 2048);
    timers::reset(false);
}

/// Cropped ground sprites retain overlapping cell edges and ignore wholly unseen art.
void cropped_ground_sprites() {
    Fixture fixture;
    fixture.inputs.left = fixture.inputs.top = 17;
    fixture.inputs.right = fixture.inputs.bottom = 31;
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = frame.height = 8;
    frame.pixels.assign(64, alternate_index);
    frame.coverage.assign(64, 1);
    fixture.draws.sprites.push_back({&frame, {12, 12}, false, true, true});
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.sprite_count == 1);
    for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
         ++i) {
        const auto& vertex = fixture.scene.vertices[i];
        OA_CHECK(vertex.x >= 16 && vertex.x <= 20);
        const float painted_y = vertex.z - vertex.height * 0.5F;
        OA_CHECK(painted_y >= 16 - 0.026F && painted_y <= 20 + tolerance);
    }
    fixture.draws.sprites[0].place = {0, 0};
    // An off-crop frame is rejected before material decoding or hashing.
    frame.pixels.clear();
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.sprite_count == 0);
    fixture.draws.sprites[0].place = {20, 20};
    fixture.mapped[0] = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.sprite_count == 0);
}

/// Foundations level slopes at canonical placement height without moving models or map data.
void building_foundations() {
    Fixture fixture;
    fixture.map.attribute_width = fixture.map.attribute_height = 8;
    fixture.map.tile_width = fixture.map.tile_height = 4;
    fixture.map.tile_indices.assign(16, 0);
    fixture.map.attributes.resize(64);
    fixture.inputs.right = fixture.inputs.bottom = 128;
    fixture.inputs.sight.mapping = fixture.inputs.sight.line_of_sight = false;
    for (std::size_t i = 0; i < fixture.map.attributes.size(); ++i)
        fixture.map.attributes[i].height = static_cast<uint8_t>((i % 8) * 4);
    const auto original = fixture.map.attributes;
    constexpr int32_t fixed = 65536;
    std::array<oa::Unit, 2> units{};
    units[0].flags = units[1].flags = OA_UNIT_FLAG_BUILDING;
    units[0].footprint_x = units[0].footprint_z = 2;
    units[1].footprint_x = units[1].footprint_z = 2;
    units[0].position = {48 * fixed, 16 * fixed, 48 * fixed};
    units[1].position = {80 * fixed, 32 * fixed, 48 * fixed};
    units[0].build_remaining = 0.75F;
    fixture.draws.models.resize(2);
    for (std::size_t i = 0; i < units.size(); ++i) {
        fixture.draws.models[i].model.unit = &units[i];
        fixture.draws.models[i].plan.linked.drawn = true;
    }
    oa::formats::gaf::RenderedFrame decal{};
    decal.width = decal.height = 8;
    decal.pixels.assign(64, ground_index);
    decal.coverage.assign(64, 1);
    fixture.draws.sprites.push_back({&decal, {44, 44}, false, true, true});
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    bool first_interior{}, second_interior{}, far_unchanged{};
    for (std::size_t i = 0; i < fixture.scene.vertices.size(); ++i) {
        const auto& vertex = fixture.scene.vertices[i];
        const float y = vertex.z;
        const float offset = i < fixture.scene.terrain_vertex_count ? -0.1F : -0.05F;
        if (vertex.x > 32 + tolerance && vertex.x < 64 - tolerance && y > 32 + tolerance &&
            y < 64 - tolerance) {
            first_interior = true;
            OA_CHECK(std::abs(vertex.height - (16 + offset)) < tolerance);
        }
        if (vertex.x > 64 + tolerance && vertex.x < 96 - tolerance && y > 32 + tolerance &&
            y < 64 - tolerance) {
            second_interior = true;
            OA_CHECK(std::abs(vertex.height - (32 + offset)) < tolerance);
        }
        if (vertex.x == 0) {
            far_unchanged = true;
            OA_CHECK(vertex.height == 0);
        }
    }
    for (std::size_t i = 0; i + 2 < fixture.scene.terrain_vertex_count; i += 3) {
        float x{}, y{};
        for (std::size_t corner = i; corner < i + 3; ++corner) {
            const auto& vertex = fixture.scene.vertices[corner];
            x += vertex.x / 3;
            y += (vertex.z) / 3;
        }
        if (x > 32 && x < 96 && y > 32 && y < 64 && std::abs(x - 64) > tolerance) {
            const float expected = x < 64 ? 15.9F : 31.9F;
            for (std::size_t corner = i; corner < i + 3; ++corner)
                OA_CHECK(std::abs(fixture.scene.vertices[corner].height - expected) < tolerance);
        }
    }
    OA_CHECK(first_interior && second_interior && far_unchanged);
    OA_CHECK(units[0].position.y == 16 * fixed && units[1].position.y == 32 * fixed);
    for (std::size_t i = 0; i < original.size(); ++i)
        OA_CHECK(original[i].height == fixture.map.attributes[i].height);
    const auto forward = fixture.scene.vertices;
    const auto terrain_count = fixture.scene.terrain_vertex_count;
    std::reverse(fixture.draws.models.begin(), fixture.draws.models.end());
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.terrain_vertex_count == terrain_count);
    OA_CHECK(fixture.scene.vertices.size() == forward.size());
    for (std::size_t i = 0; i < std::min(forward.size(), fixture.scene.vertices.size()); ++i) {
        OA_CHECK(fixture.scene.vertices[i].height == forward[i].height);
        OA_CHECK(fixture.scene.vertices[i].u == forward[i].u);
        OA_CHECK(fixture.scene.vertices[i].v == forward[i].v);
    }
    // Mobile units and feature stand-ins must not alter the rendered terrain.
    units[0].flags = units[1].flags = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto unlevelled = fixture.scene.vertices;
    units[0].flags = units[1].flags = OA_UNIT_FLAG_BUILDING;
    fixture.draws.models[0].stand_in = fixture.draws.models[1].stand_in = 0;
    fixture.draws.models[0].on_map = fixture.draws.models[1].on_map = true;
    fixture.draws.stand_ins.push_back(units[0]);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == unlevelled.size());
    for (std::size_t i = 0; i < std::min(unlevelled.size(), fixture.scene.vertices.size()); ++i)
        OA_CHECK(fixture.scene.vertices[i].height == unlevelled[i].height);
    // A legal placement preview has a canonical position and footprint, but
    // uses a stand-in record rather than a live unit slot.
    fixture.draws.models.resize(1);
    fixture.draws.models[0].on_map = false;
    fixture.draws.models[0].model.unit = nullptr;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    bool preview_levelled{};
    for (std::size_t i = 0; i < fixture.scene.terrain_vertex_count; ++i) {
        const auto& vertex = fixture.scene.vertices[i];
        const float y = vertex.z;
        if (vertex.x > 32 && vertex.x < 64 && y > 32 && y < 64) {
            preview_levelled = true;
            OA_CHECK(std::abs(vertex.height - 15.9F) < tolerance);
        }
    }
    OA_CHECK(preview_levelled);
    // Invalid preview references never read an absent stand-in record.
    fixture.draws.models[0].stand_in = 99;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == unlevelled.size());
    // A flat, coplanar plot still gains depth separation below its yard plate.
    fixture.draws.models[0].stand_in = -1;
    fixture.draws.models[0].model.unit = &units[0];
    fixture.draws.sprites.clear();
    for (auto& attribute : fixture.map.attributes)
        attribute.height = 16;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    for (const auto& vertex : fixture.scene.vertices) {
        const float y = vertex.z;
        if (vertex.x >= 32 && vertex.x <= 64 && y >= 32 && y <= 64)
            OA_CHECK(std::abs(vertex.height - 15.9F) < tolerance);
    }
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    source->objects[0].vertices = {{0, 5 * fixed, 0}, {fixed, 5 * fixed, 0}, {0, 5 * fixed, fixed}};
    source->objects[0].primitives.resize(1);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2};
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    drawing::PreparedModel prepared{};
    prepared.objects.resize(1);
    prepared.objects[0].primitives.resize(1);
    prepared.objects[0].primitives[0].flags = drawing::primitive_colored;
    prepared.objects[0].primitives[0].color = ground_index;
    fixture.draws.models[0].model.instance = &instance;
    fixture.draws.models[0].model.prepared = &prepared;
    units[0].build_remaining = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count + 3);
    for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size(); ++i)
        OA_CHECK(fixture.scene.vertices[i].height == 21);
    oa::UnitDef definition{};
    definition.flags = OA_UNIT_DEF_FLAG_FLOATER;
    fixture.draws.models[0].model.def = &definition;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    for (std::size_t i = 0; i < fixture.scene.terrain_vertex_count; ++i)
        OA_CHECK(fixture.scene.vertices[i].height == 16);
}

/// The kept ground is cut once for a set of plots: a frame with the plots
/// of the frame before takes the cut ground and its revision, keeps it
/// listed at the head of its vertices, and cuts only its decals, and other
/// plots cut it again. Every frame is the one a scene cutting the ground
/// each frame builds.
void foundations_cut_once() {
    Fixture fixture;
    fixture.map.attribute_width = fixture.map.attribute_height = 8;
    fixture.map.tile_width = fixture.map.tile_height = 4;
    fixture.map.tile_indices.assign(16, 0);
    fixture.map.attributes.resize(64);
    fixture.inputs.right = fixture.inputs.bottom = 128;
    fixture.inputs.sight.mapping = fixture.inputs.sight.line_of_sight = false;
    for (std::size_t i = 0; i < fixture.map.attributes.size(); ++i)
        fixture.map.attributes[i].height = static_cast<uint8_t>((i % 8) * 4);
    constexpr int32_t fixed = 65536;
    oa::Unit unit{};
    unit.flags = OA_UNIT_FLAG_BUILDING;
    unit.footprint_x = unit.footprint_z = 2;
    unit.position = {48 * fixed, 16 * fixed, 48 * fixed};
    fixture.draws.models.resize(1);
    fixture.draws.models[0].model.unit = &unit;
    fixture.draws.models[0].plan.linked.drawn = true;
    oa::formats::gaf::RenderedFrame decal{};
    decal.width = decal.height = 8;
    decal.pixels.assign(64, ground_index);
    decal.coverage.assign(64, 1);
    fixture.draws.sprites.push_back({&decal, {44, 44}, false, true, true});
    live::Scene cutting{};
    const auto build = [&] {
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        cutting.cut_source = 0;
        cutting.passes.ground_source = 0;
        OA_CHECK(live::build(fixture.inputs, cutting, fixture.error));
        const auto& vertices = fixture.scene.vertices;
        OA_CHECK(fixture.scene.terrain_vertex_count == cutting.terrain_vertex_count);
        OA_CHECK(
            vertices.size() == cutting.vertices.size() &&
            std::memcmp(
                vertices.data(), cutting.vertices.data(), vertices.size() * sizeof(vertices.front())
            ) == 0
        );
        return fixture.scene.ground_revision;
    };
    build();
    const auto first = build();
    OA_CHECK(fixture.scene.ground_kept && fixture.scene.cut_source != 0);
    OA_CHECK(first != fixture.scene.kept_ground_revision);
    OA_CHECK(build() == first);
    // The frame lists the ground the frame before listed by keeping it at
    // the head of its vertices, and draws what a full cut draws.
    OA_CHECK(fixture.scene.listed_ground_revision == first);
    // A decal moves over the plot; the plots stay.
    fixture.draws.sprites[0].place = {52, 40};
    OA_CHECK(build() == first);
    // The structure moves: its new plot is cut once.
    unit.position.x = 64 * fixed;
    const auto moved = build();
    OA_CHECK(moved != first);
    OA_CHECK(build() == moved);
    // No plot leaves the kept ground as it is; the same plot again takes
    // the ground cut for it.
    unit.flags = 0;
    OA_CHECK(build() == fixture.scene.kept_ground_revision);
    unit.flags = OA_UNIT_FLAG_BUILDING;
    OA_CHECK(build() == moved);
    // Ground drawn again is cut again.
    fixture.map.attributes[0].height = 2;
    const auto drawn = build();
    OA_CHECK(drawn != moved);
    OA_CHECK(build() != drawn);
    const auto kept = fixture.scene.ground_revision;
    OA_CHECK(build() == kept);
}

/// A kept ground whose plots change is cut again only where a changed plot
/// reaches it: two structures far apart, one moving, give every frame the
/// ground a scene cutting all of it each frame gives, on any number of
/// threads, and a band the moving one never reaches keeps its cut (marked
/// in a scene of its own, the mark stays) until a plot reaches it.
void foundations_recut_where_plots_change() {
    constexpr uint32_t attributes = 128;
    constexpr int32_t fixed = 65536;
    const auto make = [&](Fixture& fixture) {
        fixture.map.attribute_width = fixture.map.attribute_height = attributes;
        fixture.map.tile_width = fixture.map.tile_height = attributes / 2;
        fixture.map.tile_indices.assign(
            static_cast<std::size_t>(attributes / 2) * (attributes / 2), 0
        );
        fixture.map.attributes.resize(static_cast<std::size_t>(attributes) * attributes);
        for (std::size_t i = 0; i < fixture.map.attributes.size(); ++i)
            fixture.map.attributes[i].height =
                static_cast<uint8_t>((i * 7 + i / attributes * 3) % 40);
        fixture.inputs.right = fixture.inputs.bottom = static_cast<int32_t>(attributes) * 16;
        fixture.inputs.sight.mapping = fixture.inputs.sight.line_of_sight = false;
    };
    std::array<oa::Unit, 2> units{};
    for (auto& unit : units) {
        unit.flags = OA_UNIT_FLAG_BUILDING;
        unit.footprint_x = unit.footprint_z = 2;
    }
    units[0].position = {200 * fixed, 16 * fixed, 200 * fixed};
    units[1].position = {1800 * fixed, 16 * fixed, 1800 * fixed};
    Fixture reference;
    make(reference);
    reference.draws.models.resize(units.size());
    for (std::size_t index = 0; index < units.size(); ++index) {
        reference.draws.models[index].model.unit = &units[index];
        reference.draws.models[index].plan.linked.drawn = true;
    }
    std::vector<std::unique_ptr<oa::platform::job_pool::Pool>> pools;
    pools.push_back(nullptr);
    for (const uint32_t threads : {2U, 3U})
        pools.push_back(std::make_unique<oa::platform::job_pool::Pool>(threads));
    std::vector<live::Scene> scenes(pools.size());
    live::Scene cutting{};
    live::Scene marked{};
    const auto build = [&] {
        for (std::size_t scene = 0; scene < scenes.size(); ++scene) {
            reference.inputs.pool = pools[scene].get();
            OA_CHECK(live::build(reference.inputs, scenes[scene], reference.error));
        }
        reference.inputs.pool = nullptr;
        cutting.cut_source = 0;
        cutting.passes.ground_source = 0;
        OA_CHECK(live::build(reference.inputs, cutting, reference.error));
        for (const auto& scene : scenes) {
            OA_CHECK(scene.terrain_vertex_count == cutting.terrain_vertex_count);
            OA_CHECK(
                scene.vertices.size() == cutting.vertices.size() &&
                std::memcmp(
                    scene.vertices.data(),
                    cutting.vertices.data(),
                    scene.vertices.size() * sizeof(scene.vertices.front())
                ) == 0
            );
        }
        OA_CHECK(live::build(reference.inputs, marked, reference.error));
    };
    // The first vertex of the marked scene's first band of cut ground, as
    // listed in its frame.
    const auto first_height = [&] { return marked.vertices.front().height; };
    build();
    build();
    OA_CHECK(scenes[0].ground_kept && scenes[0].cut_source != 0);
    OA_CHECK(marked.passes.ground.size() > 2);
    const float height = first_height();
    marked.passes.ground.front().vertices.front().height = height + 1000;
    for (int step = 1; step <= 4; ++step) {
        units[1].position.x = (1800 - 40 * step) * fixed;
        build();
        OA_CHECK(first_height() == height + 1000);
    }
    // The first structure moves: its band is cut again.
    units[0].position.x = 240 * fixed;
    build();
    OA_CHECK(first_height() == cutting.vertices.front().height);
    // The structure goes; the frames are still those of a full cut.
    units[1].flags = 0;
    build();
    units[1].flags = OA_UNIT_FLAG_BUILDING;
    build();
}

/// Candidate bins retain structures across bin edges and bound oversized plot indexing.
void foundation_candidates() {
    Fixture fixture;
    fixture.map.attribute_width = fixture.map.attribute_height = 32;
    fixture.map.tile_width = fixture.map.tile_height = 16;
    fixture.map.attributes.resize(32 * 32);
    fixture.map.tile_indices.assign(16 * 16, 0);
    for (auto& attribute : fixture.map.attributes)
        attribute.height = 24;
    fixture.inputs.right = fixture.inputs.bottom = 512;
    fixture.inputs.sight.mapping = fixture.inputs.sight.line_of_sight = false;
    constexpr int32_t fixed = 65536;
    oa::Unit unit{};
    unit.flags = OA_UNIT_FLAG_BUILDING;
    unit.footprint_x = unit.footprint_z = 2;
    unit.position = {128 * fixed, 16 * fixed, 136 * fixed};
    fixture.draws.models.resize(1);
    fixture.draws.models[0].model.unit = &unit;
    fixture.draws.models[0].plan.linked.drawn = true;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    bool left{}, right{};
    for (const auto& vertex : fixture.scene.vertices) {
        const float y = vertex.z - vertex.height * 0.5F;
        if (vertex.x >= 112 && vertex.x <= 144 && y >= 112 && y <= 144) {
            OA_CHECK(std::abs(vertex.height - 15.9F) < tolerance);
            left = left || vertex.x < 128;
            right = right || vertex.x > 128;
        }
        if (vertex.x >= 176)
            OA_CHECK(vertex.height == 24);
    }
    OA_CHECK(left && right);
    unit.footprint_x = unit.footprint_z = 64;
    unit.position = {256 * fixed, 16 * fixed, 264 * fixed};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    for (const auto& vertex : fixture.scene.vertices)
        OA_CHECK(std::abs(vertex.height - 15.9F) < tolerance);
}

/// A structure on ground that rises under its footprint keeps the whole of
/// its base piece above the ground drawn under it, as the aircraft plant's
/// does: a floor plate a little below the structure's height, reaching past
/// the footprint on the high side and the low side, lies on the ground with
/// no gap at every point. A piece sunk below the ground stays under it, a
/// canopy of the base high above the ground past the footprint leaves the
/// ground under it as it is, and a base piece reaching deeper than a map
/// pixel keeps the ground a map pixel below the structure. The map and the
/// structure's place do not change.
void structure_base_above_ground() {
    Fixture fixture;
    constexpr int32_t cells = 16;
    fixture.map.attribute_width = fixture.map.attribute_height = cells;
    fixture.map.tile_width = fixture.map.tile_height = cells / 2;
    fixture.map.tile_indices.assign(cells * cells / 4, 0);
    fixture.map.attributes.resize(cells * cells);
    fixture.inputs.right = fixture.inputs.bottom = cells * cell_edge;
    fixture.inputs.sight.mapping = fixture.inputs.sight.line_of_sight = false;
    // The ground rises four steps a cell eastward, from 0 to 60.
    constexpr int32_t rise = 4;
    for (std::size_t i = 0; i < fixture.map.attributes.size(); ++i)
        fixture.map.attributes[i].height = static_cast<uint8_t>((i % cells) * rise);
    const auto original = fixture.map.attributes;
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    // A footprint of four by four cells from cell 4, 4, map pixels 64 to 128:
    // the structure stands at its lowest corner's height, 16, as the game
    // places it, and the ground under it rises to 32.
    constexpr float centre = 96;
    constexpr float height = 16;
    oa::Unit unit{};
    unit.id = 1;
    unit.flags = OA_UNIT_FLAG_BUILDING;
    unit.footprint_x = unit.footprint_z = 4;
    unit.position = {96 * fixed, 16 * fixed, 96 * fixed};
    // The base piece is a floor plate 0.18 below the structure's height,
    // 72 map pixels wide, 4 past the footprint on each side, and 60 deep,
    // and a canopy 12 above it that reaches 28 past the footprint on one
    // side. A hatch hangs from it, sunk 3 below.
    const auto plate = static_cast<int32_t>(-0.18F * fixed);
    constexpr int32_t half_width = 36;
    constexpr int32_t half_depth = 30;
    constexpr int32_t canopy_height = 12;
    constexpr int32_t canopy_reach = 60;
    constexpr int32_t hatch_edge = 8;
    constexpr float hatch_depth = 3;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(2);
    auto& root = source->objects[0];
    root.vertices = {
        {-half_width * fixed, plate, -half_depth * fixed},
        {half_width * fixed, plate, -half_depth * fixed},
        {half_width * fixed, plate, half_depth * fixed},
        {-half_width * fixed, plate, half_depth * fixed},
        {0, canopy_height * fixed, 0},
        {canopy_reach * fixed, canopy_height * fixed, 0},
        {canopy_reach * fixed, canopy_height * fixed, half_depth * fixed}
    };
    root.primitives.resize(2);
    root.primitives[0].vertex_indices = {0, 1, 2, 3};
    root.primitives[1].vertex_indices = {4, 5, 6};
    root.first_child = 1;
    auto& hatch = source->objects[1];
    hatch.parent = 0;
    hatch.offset_from_parent = {0, static_cast<int32_t>(-hatch_depth * fixed), 0};
    hatch.vertices = {
        {-hatch_edge * fixed, 0, -hatch_edge * fixed},
        {hatch_edge * fixed, 0, -hatch_edge * fixed},
        {hatch_edge * fixed, 0, hatch_edge * fixed},
        {-hatch_edge * fixed, 0, hatch_edge * fixed}
    };
    hatch.primitives.resize(1);
    hatch.primitives[0].vertex_indices = {0, 1, 2, 3};
    auto instance = oa::sim::model_runtime::make_instance(source);
    OA_CHECK(instance.pieces().size() == 2);
    instance.rebuild_transforms();
    drawing::PreparedModel prepared{};
    prepared.objects.resize(2);
    for (std::size_t object = 0; object < prepared.objects.size(); ++object) {
        auto& primitives = prepared.objects[object].primitives;
        primitives.resize(source->objects[object].primitives.size());
        for (std::size_t face = 0; face < primitives.size(); ++face) {
            primitives[face].source_index = static_cast<uint32_t>(face);
            primitives[face].flags = drawing::primitive_colored;
            primitives[face].color = ground_index;
        }
    }
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.instance = &instance;
    draw.model.prepared = &prepared;
    draw.model.unit = &unit;
    draw.plan.linked.drawn = true;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.unit_ranges.size() == 1);
    const float plate_height = height + static_cast<float>(plate) / fixed;
    std::size_t plate_corners{}, canopy_corners{}, hatch_corners{};
    const auto& range = fixture.scene.unit_ranges.at(0);
    for (std::size_t i = range.first_vertex; i < range.first_vertex + range.vertex_count; ++i) {
        const auto& vertex = fixture.scene.vertices.at(i);
        const auto ground = drawn_ground(fixture.scene, vertex.x, vertex.z);
        OA_CHECK(ground.has_value());
        if (!ground)
            continue;
        if (std::abs(vertex.height - plate_height) < tolerance) {
            ++plate_corners;
            OA_CHECK(*ground < vertex.height);
        } else if (std::abs(vertex.height - (height + canopy_height)) < tolerance) {
            ++canopy_corners;
        } else {
            ++hatch_corners;
            OA_CHECK(std::abs(vertex.height - (height - hatch_depth)) < tolerance);
            OA_CHECK(*ground > vertex.height);
        }
    }
    OA_CHECK(plate_corners == 6 && canopy_corners == 3 && hatch_corners == 6);
    // Every point of the plate, inside the footprint and past it on the
    // rising east and the falling west, is above the ground, and the ground
    // lies under it with no gap the eye could see.
    constexpr float step = 2;
    constexpr float no_gap = 0.5F;
    std::size_t sampled{};
    for (float x = centre - half_width; x <= centre + half_width; x += step)
        for (float z = centre - half_depth; z <= centre + half_depth; z += step) {
            const auto ground = drawn_ground(fixture.scene, x, z);
            OA_CHECK(ground.has_value());
            if (!ground)
                continue;
            OA_CHECK(*ground < plate_height);
            OA_CHECK(*ground > plate_height - no_gap);
            ++sampled;
        }
    OA_CHECK(sampled > 1000);
    // A cell past the plate's sides, the ground is the map's again, under
    // the canopy too.
    const float east = centre + half_width + cell_edge;
    const auto east_ground = drawn_ground(fixture.scene, east, centre);
    OA_CHECK(east_ground && std::abs(*east_ground - east / cell_edge * rise) < tolerance);
    const float west = centre - half_width - cell_edge;
    constexpr float under_canopy = centre + 8;
    const auto west_ground = drawn_ground(fixture.scene, west, under_canopy);
    OA_CHECK(west_ground && std::abs(*west_ground - west / cell_edge * rise) < tolerance);
    for (std::size_t i = 0; i < original.size(); ++i)
        OA_CHECK(original[i].height == fixture.map.attributes[i].height);
    OA_CHECK(unit.position.y == 16 * fixed);
    // A base piece reaching 3 below keeps the ground a map pixel below the
    // structure, over it still.
    for (auto& corner : instance.pieces()[instance.root_piece()].transformed_vertices)
        corner.y = static_cast<int32_t>(-hatch_depth * fixed);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto deep_ground = drawn_ground(fixture.scene, centre, centre - half_depth / 2.0F);
    OA_CHECK(deep_ground && std::abs(*deep_ground - (height - 1 - 0.1F)) < tolerance);
}

/// Flash shade rows become translucent ground lighting; ordinary art keeps its colours.
void flash_masks_and_effect_altitude() {
    Fixture fixture;
    for (auto& attribute : fixture.map.attributes)
        attribute.height = 0;
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = 4;
    frame.height = 4;
    frame.transparency_index = 255;
    frame.coverage.assign(16, 1);
    for (int row = 0; row < 4; ++row)
        frame.pixels.insert(frame.pixels.end(), {79, 80, 110, 255});
    fixture.draws.sprites.push_back({&frame, {4, 4}});
    fixture.draws.draws.push_back({oa::app::WorldDrawKind::lit_sprite, 0});
    fixture.inputs.nanolathe_lighting = false;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.sprite_count == 1);
    for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size(); ++i)
        OA_CHECK(std::abs(fixture.scene.vertices[i].height - 0.05F) < tolerance);
    const auto alpha = [&](int column) {
        for (const auto& [key, rect] : fixture.scene.materials)
            if (rect.width == 4 && rect.height == 4) {
                const auto at = ((rect.y * fixture.scene.texture_width) + rect.x + column) * 4;
                OA_CHECK(fixture.scene.texture_rgba[at] == 255);
                return fixture.scene.texture_rgba[at + 3];
            }
        OA_CHECK(false);
        return uint8_t{};
    };
    OA_CHECK(alpha(0) == 0);
    OA_CHECK(alpha(1) > 0);
    OA_CHECK(alpha(2) > alpha(1) && alpha(2) <= 141);
    OA_CHECK(alpha(3) == 0);
    const auto full = alpha(2);
    fixture.draws.flash_strength = oa::app::FlashStrength::reduced;
    fixture.scene = {};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(alpha(2) > 0 && alpha(2) < full);
    // A flash of white covers by its rows' shares of 32: rows 1 and 31 here.
    fixture.draws.flash_strength = oa::app::FlashStrength::white;
    fixture.scene = {};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(alpha(0) == 0 && alpha(1) == 8 && alpha(2) == 247 && alpha(3) == 0);
    // At half that, by half the shares.
    fixture.draws.flash_strength = oa::app::FlashStrength::white_reduced;
    fixture.scene = {};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(alpha(0) == 0 && alpha(1) == 4 && alpha(2) == 124 && alpha(3) == 0);
    // The same bytes in an ordinary sprite remain palette indices, at the true effect height.
    fixture.draws.draws[0].kind = oa::app::WorldDrawKind::sprite;
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    fixture.draws.sprites[0].world_position =
        oa::present::scene::FixedPoint{8 * fixed, 20 * fixed, 25 * fixed};
    fixture.scene = {};
    fixture.palette[110 * oa::palette_entry_bytes] = 17;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count + 6);
    for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
         ++i) {
        const auto& vertex = fixture.scene.vertices[i];
        OA_CHECK(vertex.height >= 18 && vertex.height <= 20);
        OA_CHECK(std::abs((vertex.height - 20) + 0.5F * (vertex.z - 25)) < tolerance);
    }
    // Compact effect art keeps the same world anchor and uses filtering only on its own vertices.
    fixture.draws.sprites[0].effect_scale = 0.5F;
    fixture.draws.sprites[0].effect_opacity = 0.4F;
    fixture.draws.sprites[0].soft_effect = true;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
         ++i) {
        const auto& vertex = fixture.scene.vertices[i];
        OA_CHECK(vertex.height >= 19 && vertex.height <= 20);
        OA_CHECK(std::abs(vertex.opacity - 0.4F) < tolerance);
        OA_CHECK(vertex.terrain_size == -1);
    }
    // A see-through effect covers half of what is behind it, as in the unturned view.
    const oa::app::TaRenderProfile game;
    const auto* const ground = fixture.inputs.terrain;
    oa::app::name_game_rules(fixture.inputs, game.profile);
    OA_CHECK(fixture.inputs.terrain == game.profile.terrain);
    fixture.inputs.terrain = ground;
    fixture.draws.draws[0].kind = oa::app::WorldDrawKind::blended_sprite;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size(); ++i)
        OA_CHECK(std::abs(fixture.scene.vertices[i].opacity - 0.2F) < tolerance);
    fixture.inputs.profile = nullptr;
    fixture.draws.draws[0].kind = oa::app::WorldDrawKind::sprite;
    fixture.draws.sprites[0].effect_scale = 1;
    fixture.draws.sprites[0].effect_opacity = 1;
    fixture.draws.sprites[0].soft_effect = false;
    fixture.inputs.view_direction = {0.5F, 1, 0};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    for (std::size_t index = fixture.scene.terrain_vertex_count;
         index < fixture.scene.vertices.size();
         ++index) {
        const auto& vertex = fixture.scene.vertices[index];
        OA_CHECK(std::abs(0.5F * (vertex.x - 8) + (vertex.height - 20)) < tolerance);
    }
    for (const auto& [key, rect] : fixture.scene.materials)
        if (rect.width == 4 && rect.height == 4) {
            const auto at = ((rect.y * fixture.scene.texture_width) + rect.x + 2) * 4;
            OA_CHECK(fixture.scene.texture_rgba[at] == 17);
            OA_CHECK(fixture.scene.texture_rgba[at + 3] == 255);
        }
}

/// Ground explosions clear terrain crests; airborne effects and projectiles retain altitude.
void surface_explosions() {
    Fixture fixture;
    constexpr int32_t fixed = 65536;
    for (auto& attribute : fixture.map.attributes)
        attribute.height = 0;
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = frame.height = 8;
    frame.origin_x = frame.origin_y = 4;
    frame.pixels.assign(64, ground_index);
    frame.coverage.assign(64, 1);
    fixture.draws.sprites.push_back({&frame, {16, 16}});
    auto& sprite = fixture.draws.sprites[0];
    sprite.world_position = oa::present::scene::FixedPoint{16 * fixed, 0, 16 * fixed};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto before = fixture.scene.vertices;
    sprite.surface_effect = true;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto first = fixture.scene.terrain_vertex_count;
    OA_CHECK(fixture.scene.vertices.size() == first + 6);
    const float lift = fixture.scene.vertices[first].height - before[first].height;
    OA_CHECK(lift > 0);
    for (std::size_t i = first; i < fixture.scene.vertices.size(); ++i) {
        const auto& v = fixture.scene.vertices[i];
        OA_CHECK(std::abs(v.height - before[i].height - lift) < tolerance);
        OA_CHECK(v.height >= 0.1F - tolerance);
        OA_CHECK(v.x == before[i].x && v.z == before[i].z);
        OA_CHECK(v.u == before[i].u && v.v == before[i].v);
    }
    // Transparent padding must not determine the explosion's visible bottom.
    for (std::size_t i = 56; i < 64; ++i)
        frame.coverage[i] = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices[first].height - before[first].height < lift);
    frame.coverage.assign(64, 1);
    sprite.world_position->y = 20 * fixed;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    for (std::size_t i = first; i < fixture.scene.vertices.size(); ++i)
        OA_CHECK(std::abs(fixture.scene.vertices[i].height - before[i].height - 20) < tolerance);
    const auto clear_terrain = [&] {
        const auto start = fixture.scene.terrain_vertex_count;
        const auto& a = fixture.scene.vertices[start];
        const auto& b = fixture.scene.vertices[start + 1];
        const auto& c = fixture.scene.vertices[start + 5];
        int checked{};
        for (int row = 0; row <= 4; ++row)
            for (int column = 0; column <= 4; ++column) {
                const float u = column / 4.0F, v = row / 4.0F;
                const float x = a.x + u * (b.x - a.x) + v * (c.x - a.x);
                const float z = a.z + u * (b.z - a.z) + v * (c.z - a.z);
                const float h = a.height + u * (b.height - a.height) + v * (c.height - a.height);
                for (std::size_t i = 0; i + 2 < start; i += 3) {
                    const auto& p = fixture.scene.vertices[i];
                    const auto& q = fixture.scene.vertices[i + 1];
                    const auto& r = fixture.scene.vertices[i + 2];
                    const float determinant = (q.z - r.z) * (p.x - r.x) + (r.x - q.x) * (p.z - r.z);
                    if (std::abs(determinant) < tolerance)
                        continue;
                    const float s =
                        ((q.z - r.z) * (x - r.x) + (r.x - q.x) * (z - r.z)) / determinant;
                    const float t =
                        ((r.z - p.z) * (x - r.x) + (p.x - r.x) * (z - r.z)) / determinant;
                    if (s < -tolerance || t < -tolerance || s + t > 1 + tolerance)
                        continue;
                    OA_CHECK(
                        h >= s * p.height + t * q.height + (1 - s - t) * r.height + 0.1F - tolerance
                    );
                    ++checked;
                }
            }
        OA_CHECK(checked >= 25);
    };
    // A slope crossing the billboard's interior must also clear the whole card.
    fixture.map.attributes[1].height = fixture.map.attributes[3].height = 8;
    sprite.world_position = oa::present::scene::FixedPoint{16 * fixed, 8 * fixed, 20 * fixed};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    clear_terrain();
    // Clearance uses the leveled presentation foundation, not the original map.
    oa::Unit unit{};
    unit.flags = OA_UNIT_FLAG_BUILDING;
    unit.footprint_x = unit.footprint_z = 1;
    unit.position = {16 * fixed, 4 * fixed, 18 * fixed};
    fixture.draws.models.resize(1);
    fixture.draws.models[0].model.unit = &unit;
    fixture.draws.models[0].plan.linked.drawn = true;
    sprite.world_position = oa::app::scene_position(unit.position);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    clear_terrain();
}

/// Returns where a vertex shows for a camera that looks down from the south at
/// 45 degrees: to the right, up the picture, and how near it is.
std::array<float, 3> seen_from_south(const oa::app::renderer_live_gpu::Vertex& vertex) {
    const float root = std::sqrt(0.5F);
    return {vertex.x, (vertex.height - vertex.z) * root, (vertex.height + vertex.z) * root};
}

/// How much of its painted height a card facing the camera keeps.
const float facing_height = 1 / std::sqrt(1.25F);

/// A square frame of one palette index about its middle.
oa::formats::gaf::RenderedFrame square_frame(uint16_t side, uint8_t index) {
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = frame.height = side;
    frame.origin_x = frame.origin_y = static_cast<int16_t>(side / 2);
    frame.pixels.assign(std::size_t{side} * side, index);
    frame.coverage.assign(std::size_t{side} * side, 1);
    return frame;
}

/// Checks how many cells a field of small flashes needs on level ground.
void flash_ground_work() {
    Fixture fixture;
    wide_terrain(fixture, 16, 16);
    fixture.inputs.view_direction = {0, 1, 1};
    auto frame = square_frame(12, 110);
    constexpr int32_t fixed = 65536;
    constexpr uint32_t cards = 128;
    for (uint32_t index = 0; index < cards; ++index) {
        const int32_t x = cell_edge + tile_edge * static_cast<int32_t>(index % 16);
        const int32_t z = cell_edge + tile_edge * static_cast<int32_t>(index / 16);
        fixture.draws.sprites.push_back({&frame, {x, z}});
        fixture.draws.sprites.back().world_position =
            oa::present::scene::FixedPoint{x * fixed, 0, z * fixed};
        fixture.draws.draws.push_back({oa::app::WorldDrawKind::lit_sprite, index});
    }
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.sprite_count == cards);
    const auto cells_of = [](const live::Scene& scene) {
        uint64_t cells = 0;
        for (const auto& band : scene.passes.ground_cards)
            cells += band.flash_cells;
        return cells;
    };
    const auto work = [&] { return cells_of(fixture.scene); };
    // At 45 degrees the footprint extends less than one cell either way
    // from the grid crossing. Only the four cells meeting there are lit.
    OA_CHECK(work() == 4 * cards);

    // More clear canvas around the same light needs no more cells.
    frame = square_frame(64, 110);
    std::fill(frame.coverage.begin(), frame.coverage.end(), 0);
    for (int row = 26; row < 38; ++row)
        std::fill_n(frame.coverage.begin() + row * frame.width + 26, 12, 1);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(work() == 4 * cards);

    // Where the pictures do not fit and are held at half their edges, the
    // same ground is lit.
    live::Scene halved;
    halved.coarseness = halved.finer_refused_coarseness = 1;
    halved.finer_wait_frames = 100;
    OA_CHECK(live::build(fixture.inputs, halved, fixture.error));
    OA_CHECK(halved.coarseness == 1);
    OA_CHECK(cells_of(halved) == 4 * cards);
    const auto flashes = [](const live::Scene& scene) {
        return std::span(scene.vertices).subspan(scene.terrain_vertex_count);
    };
    OA_CHECK(
        std::ranges::equal(
            flashes(halved), flashes(fixture.scene), [](const auto& ours, const auto& theirs) {
                return ours.x == theirs.x && ours.height == theirs.height && ours.z == theirs.z;
            }
        )
    );

    // A new frame can leave the whole picture clear.
    std::fill(frame.coverage.begin(), frame.coverage.end(), 0);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(work() == 0);
}

/// In a tilted view a flash is as round as it is painted, about its fireball
/// and not the ground beneath, and lies on the ground; a second one lies clear
/// over the first; and ground that rises before the blast is not lit.
void flash_lies_round_its_fireball() {
    Fixture fixture;
    constexpr int32_t fixed = 65536;
    const auto frame = square_frame(12, 110);
    fixture.inputs.view_direction = {0, 1, 1};
    fixture.inputs.nanolathe_lighting = false;
    for (const float height : {0.0F, 4.0F}) {
        fixture.draws.sprites.clear();
        fixture.draws.draws.clear();
        fixture.draws.sprites.push_back({&frame, {16, 16}});
        fixture.draws.sprites[0].world_position =
            oa::present::scene::FixedPoint{16 * fixed, int32_t(height) * fixed, 16 * fixed};
        fixture.draws.draws.push_back({oa::app::WorldDrawKind::lit_sprite, 0});
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        const float middle = (height - 16) * std::sqrt(0.5F);
        std::array<float, 2> least{1000, 1000};
        std::array<float, 2> most{-1000, -1000};
        const auto first = fixture.scene.terrain_vertex_count;
        OA_CHECK(fixture.scene.vertices.size() > first);
        for (std::size_t at = first; at < fixture.scene.vertices.size(); ++at) {
            const auto& vertex = fixture.scene.vertices[at];
            const auto seen = seen_from_south(vertex);
            least = {std::min(least[0], seen[0]), std::min(least[1], seen[1])};
            most = {std::max(most[0], seen[0]), std::max(most[1], seen[1])};
            OA_CHECK(vertex.height > 0 && vertex.height < 2);
            OA_CHECK(vertex.opacity == 1);
        }
        OA_CHECK(std::abs(least[0] - 10) < tolerance && std::abs(most[0] - 22) < tolerance);
        OA_CHECK(std::abs(least[1] - (middle - 6 * facing_height)) < tolerance);
        OA_CHECK(std::abs(most[1] - (middle + 6 * facing_height)) < tolerance);
    }
    // No corner lies on the edge of the flash's place among the pictures, where
    // the next picture's texels begin.
    int places = 0;
    for (const auto& [key, rect] : fixture.scene.materials) {
        if (rect.width != 12 || rect.height != 12)
            continue;
        ++places;
        for (std::size_t at = fixture.scene.terrain_vertex_count;
             at < fixture.scene.vertices.size();
             ++at) {
            const float column = fixture.scene.vertices[at].u * fixture.scene.texture_width;
            const float row = fixture.scene.vertices[at].v * fixture.scene.texture_height;
            OA_CHECK(column > rect.x + 0.01F && column < rect.x + 11.99F);
            OA_CHECK(row > rect.y + 0.01F && row < rect.y + 11.99F);
        }
    }
    OA_CHECK(places == 1);
    // The second flash of the same art, at the same place.
    const auto start = fixture.scene.terrain_vertex_count;
    const auto alone = fixture.scene.vertices;
    fixture.draws.sprites.push_back(fixture.draws.sprites[0]);
    fixture.draws.draws.push_back({oa::app::WorldDrawKind::lit_sprite, 1});
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto count = alone.size() - start;
    OA_CHECK(fixture.scene.vertices.size() == start + 2 * count);
    for (std::size_t at = 0; at < count; ++at) {
        const auto below = seen_from_south(fixture.scene.vertices[start + at]);
        const auto above = seen_from_south(fixture.scene.vertices[start + count + at]);
        OA_CHECK(std::abs(above[0] - below[0]) < tolerance);
        OA_CHECK(std::abs(above[1] - below[1]) < tolerance);
        OA_CHECK(above[2] > below[2] + 0.01F);
    }
    // A hill between the camera and the blast.
    fixture.map.attributes[2].height = fixture.map.attributes[3].height = 40;
    fixture.draws.sprites.resize(1);
    fixture.draws.draws.resize(1);
    fixture.draws.sprites[0].world_position =
        oa::present::scene::FixedPoint{16 * fixed, 0, 1 * fixed};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    bool lit = false;
    for (std::size_t at = fixture.scene.terrain_vertex_count; at < fixture.scene.vertices.size();
         ++at) {
        const auto& vertex = fixture.scene.vertices[at];
        lit = lit || vertex.opacity > 0.5F;
        if (vertex.height > 6)
            OA_CHECK(vertex.opacity == 0);
    }
    OA_CHECK(lit);
}

/// In a tilted view an explosion is whole and shows where it is: no part of
/// its card lies in the ground, it is not moved up the picture, and the smoke
/// drawn over it stays before it. At the map's edge it ends with the map.
void explosions_whole_in_a_tilted_view() {
    Fixture fixture;
    constexpr int32_t fixed = 65536;
    const auto frame = square_frame(8, ground_index);
    fixture.inputs.view_direction = {0, 1, 1};
    fixture.draws.sprites.push_back({&frame, {16, 16}});
    fixture.draws.sprites.push_back({&frame, {16, 16}});
    for (auto& sprite : fixture.draws.sprites)
        sprite.world_position = oa::present::scene::FixedPoint{16 * fixed, 0, 16 * fixed};
    auto& ball = fixture.draws.sprites[0];
    ball.surface_effect = ball.explosion = true;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const auto start = fixture.scene.terrain_vertex_count;
    OA_CHECK(fixture.scene.vertices.size() == start + 12);
    const float middle = -16 * std::sqrt(0.5F);
    for (std::size_t at = 0; at < 6; ++at) {
        const auto& vertex = fixture.scene.vertices[start + at];
        const auto fire = seen_from_south(vertex);
        OA_CHECK(vertex.height >= 0);
        OA_CHECK(std::abs(std::abs(fire[0] - 16) - 4) < tolerance);
        OA_CHECK(std::abs(std::abs(fire[1] - middle) - 4 * facing_height) < tolerance);
        const auto smoke = seen_from_south(fixture.scene.vertices[start + 6 + at]);
        OA_CHECK(std::abs(smoke[1] - fire[1]) < tolerance && smoke[2] > fire[2]);
    }
    // The near edge of the map, whose foot shows at this height.
    fixture.draws.sprites.resize(1);
    fixture.draws.sprites[0].ends_with_map = true;
    fixture.draws.sprites[0].world_position =
        oa::present::scene::FixedPoint{16 * fixed, 0, 31 * fixed};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    const float foot = -32 * std::sqrt(0.5F);
    float top = -1000;
    OA_CHECK(fixture.scene.vertices.size() > fixture.scene.terrain_vertex_count);
    for (std::size_t at = fixture.scene.terrain_vertex_count; at < fixture.scene.vertices.size();
         ++at) {
        const auto seen = seen_from_south(fixture.scene.vertices[at]);
        OA_CHECK(seen[1] >= foot - 0.01F);
        top = std::max(top, seen[1]);
    }
    OA_CHECK(std::abs(top - (-31 * std::sqrt(0.5F) + 4 * facing_height)) < tolerance);
}

/// A destroyed tree's fire is as tall as it is painted and faces the camera,
/// where the tree itself stands upright.
void dying_features_face_the_camera() {
    Fixture fixture;
    constexpr int32_t fixed = 65536;
    const auto frame = square_frame(8, ground_index);
    fixture.inputs.view_direction = {1, 1, 0};
    fixture.draws.sprites.push_back({&frame, {16, 16}});
    auto& sprite = fixture.draws.sprites[0];
    sprite.on_map = true;
    sprite.world_position = oa::present::scene::FixedPoint{16 * fixed, 0, 16 * fixed};
    const auto extent = [&] {
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        const float root = std::sqrt(0.5F);
        std::array<float, 2> least{1000, 1000};
        std::array<float, 2> most{-1000, -1000};
        for (std::size_t at = fixture.scene.terrain_vertex_count;
             at < fixture.scene.vertices.size();
             ++at) {
            const auto& vertex = fixture.scene.vertices[at];
            const std::array seen{vertex.z, (vertex.height - vertex.x) * root};
            for (std::size_t axis = 0; axis < seen.size(); ++axis) {
                least[axis] = std::min(least[axis], seen[axis]);
                most[axis] = std::max(most[axis], seen[axis]);
            }
        }
        return std::array{most[0] - least[0], most[1] - least[1]};
    };
    // Seen from its side, an upright tree's card shows edge on.
    OA_CHECK(extent()[0] < 1);
    sprite.grounded = sprite.one_card = true;
    const auto fire = extent();
    OA_CHECK(std::abs(fire[0] - 8) < tolerance);
    OA_CHECK(std::abs(fire[1] - 8 * facing_height) < tolerance);
}

/// Shadows preserve the cached image's coverage and obey both shadow settings.
void cached_unit_shadows() {
    Fixture fixture;
    oa::present::model::ModelState state{};
    state.image = oa::present::create_sprite(8, 8);
    state.image.sprite.key = 1;
    std::fill(state.image.pixels.begin(), state.image.pixels.end(), 1);
    state.image.pixels[0] = 0;
    state.image.pixels[8] = 0;
    oa::Unit unit{};
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    unit.position = {3 * fixed, 0, 8 * fixed};
    oa::UnitDef definition{};
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.unit = &unit;
    draw.model.state = &state;
    draw.model.def = &definition;
    draw.plan.linked.drawn = true;
    draw.plan.model.from_image = true;
    fixture.inputs.graphics_flags =
        oa::present::model::graphics_shadows | oa::present::model::graphics_vehicle_shadows;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.shadow_count == 1);
    OA_CHECK(fixture.scene.vertices.size() > fixture.scene.terrain_vertex_count);
    const auto& corner = fixture.scene.vertices.at(fixture.scene.terrain_vertex_count);
    OA_CHECK(corner.opacity == 0.5F);
    const auto atlas_x = static_cast<uint32_t>(std::lround(corner.u * fixture.scene.texture_width));
    const auto atlas_y =
        static_cast<uint32_t>(std::lround(corner.v * fixture.scene.texture_height));
    const auto offset =
        (static_cast<std::size_t>(atlas_y) * fixture.scene.texture_width + atlas_x) * 4;
    OA_CHECK(fixture.scene.texture_rgba.at(offset + 3) == 255);
    OA_CHECK(fixture.scene.texture_rgba.at(offset + 7) == 0);
    fixture.inputs.graphics_flags = oa::present::model::graphics_shadows;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.shadow_count == 0);
    fixture.inputs.graphics_flags |= oa::present::model::graphics_vehicle_shadows;
    definition.flags = OA_UNIT_DEF_FLAG_NO_SHADOW;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.shadow_count == 0);
    definition.flags = 0;
    unit.flags = OA_UNIT_FLAG_BUILDING;
    fixture.inputs.graphics_flags = oa::present::model::graphics_shadows;
    oa::present::RleEncoder encoder{};
    const int32_t bytes = oa::present::encode_rle_sprite(encoder, nullptr, state.image.sprite);
    OA_CHECK(bytes > 0);
    state.shadow.pixels.resize(static_cast<std::size_t>(bytes));
    oa::present::encode_rle_sprite(encoder, state.shadow.pixels.data(), state.image.sprite);
    state.shadow.sprite = state.image.sprite;
    state.shadow.sprite.encoding = OA_SPRITE_ROW_RLE;
    state.shadow.sprite.data = state.shadow.pixels.data();
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.shadow_count == 1);
    fixture.draws.shadow_level = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.shadow_count == 0);
}

/// A unit's shadow is packed into the rows kept for the frame's own
/// materials, at the atlas's foot, and only those rows are sent; a frame
/// that casts the same shadow again finds it there and changes nothing,
/// and a changed shadow leaves the rest of the atlas alone.
void frame_rows_hold_unit_shadows() {
    Fixture fixture;
    oa::present::model::ModelState state{};
    state.image = oa::present::create_sprite(8, 8);
    state.image.sprite.key = 1;
    std::fill(state.image.pixels.begin(), state.image.pixels.end(), 1);
    state.image.pixels[0] = 0;
    oa::Unit unit{};
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    unit.position = {3 * fixed, 0, 8 * fixed};
    oa::UnitDef definition{};
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.unit = &unit;
    draw.model.state = &state;
    draw.model.def = &definition;
    draw.plan.linked.drawn = true;
    draw.plan.model.from_image = true;
    fixture.inputs.graphics_flags =
        oa::present::model::graphics_shadows | oa::present::model::graphics_vehicle_shadows;
    auto& scene = fixture.scene;
    scene.texture_width = scene.texture_height = 4096;
    scene.frame_rows = 64;
    const uint32_t first_frame_row = scene.texture_height - scene.frame_rows;
    OA_CHECK(live::build(fixture.inputs, scene, fixture.error));
    OA_CHECK(scene.shadow_count == 1);
    OA_CHECK(scene.frame.materials.size() == 1);
    OA_CHECK(scene.frame.materials.begin()->second.y == first_frame_row);
    // The shadow's rows, with the row on either side.
    OA_CHECK(scene.atlas_update.frame_first_row == first_frame_row - 1);
    OA_CHECK(scene.atlas_update.frame_end_row == first_frame_row + 9);
    OA_CHECK(scene.atlas_update.end_row < first_frame_row);
    const auto& corner = scene.vertices.at(scene.terrain_vertex_count);
    OA_CHECK(std::lround(corner.v * scene.texture_height) >= static_cast<long>(first_frame_row));
    const auto revision = scene.texture_revision;
    const auto materials = scene.materials.size();
    OA_CHECK(live::build(fixture.inputs, scene, fixture.error));
    OA_CHECK(scene.texture_revision == revision);
    OA_CHECK(scene.atlas_update.frame_first_row == scene.atlas_update.frame_end_row);
    state.image.pixels[1] = 0;
    OA_CHECK(live::build(fixture.inputs, scene, fixture.error));
    OA_CHECK(scene.texture_revision > revision);
    OA_CHECK(scene.materials.size() == materials);
    OA_CHECK(scene.atlas_update.frame_first_row == first_frame_row - 1);
    OA_CHECK(scene.atlas_update.first_row == scene.atlas_update.end_row);
    // The shadow's first row: its first two pixels covered now, the third clear.
    const auto offset = static_cast<std::size_t>(first_frame_row) * scene.texture_width * 4;
    OA_CHECK(scene.texture_rgba.at(offset + 3) == 255);
    OA_CHECK(scene.texture_rgba.at(offset + 7) == 255);
    OA_CHECK(scene.texture_rgba.at(offset + 11) == 0);
}

/// A unit's shadow taller than the rows kept for the frame's own materials
/// is packed with the other materials, and those rows grow from the foot of
/// the others' to hold it: the next frame packs it there.
void frame_rows_grow_for_spilled_shadows() {
    Fixture fixture;
    oa::present::model::ModelState state{};
    state.image = oa::present::create_sprite(8, 24);
    state.image.sprite.key = 1;
    std::fill(state.image.pixels.begin(), state.image.pixels.end(), 1);
    oa::Unit unit{};
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    unit.position = {3 * fixed, 0, 8 * fixed};
    oa::UnitDef definition{};
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.unit = &unit;
    draw.model.state = &state;
    draw.model.def = &definition;
    draw.plan.linked.drawn = true;
    draw.plan.model.from_image = true;
    fixture.inputs.graphics_flags =
        oa::present::model::graphics_shadows | oa::present::model::graphics_vehicle_shadows;
    auto& scene = fixture.scene;
    scene.texture_width = scene.texture_height = 4096;
    scene.frame_rows = 16;
    OA_CHECK(live::build(fixture.inputs, scene, fixture.error));
    OA_CHECK(scene.shadow_count == 1);
    OA_CHECK(scene.frame.materials.empty());
    OA_CHECK(scene.frame_rows == 32);
    const auto materials = scene.materials.size();
    // The shadow changed: packed afresh, in the rows grown.
    state.image.pixels[0] = 0;
    OA_CHECK(live::build(fixture.inputs, scene, fixture.error));
    OA_CHECK(scene.frame.materials.size() == 1);
    OA_CHECK(scene.frame.materials.begin()->second.y == scene.texture_height - 32);
    OA_CHECK(scene.materials.size() == materials);
    OA_CHECK(scene.frame_rows == 32);
}

/// Compares emitted geometry and sampled colors while allowing different atlas rectangles.
/// @param a the frame-local material scene
/// @param b the ordinary persistent-material reference
void same_effect_picture(const live::Scene& a, const live::Scene& b) {
    OA_CHECK(a.vertices.size() == b.vertices.size());
    OA_CHECK(a.terrain_vertex_count == b.terrain_vertex_count);
    OA_CHECK(a.shadow_count == b.shadow_count && a.sprite_count == b.sprite_count);
    OA_CHECK(a.model_count == b.model_count);
    if (a.vertices.size() != b.vertices.size())
        return;
    for (std::size_t index = 0; index < a.vertices.size(); ++index) {
        auto left = a.vertices[index];
        auto right = b.vertices[index];
        left.u = left.v = right.u = right.v = 0;
        if (left.terrain_size > 0)
            left.terrain_x = left.terrain_y = right.terrain_x = right.terrain_y = 0;
        OA_CHECK(std::memcmp(&left, &right, sizeof(left)) == 0);
    }
    for (std::size_t first = 0; first + 2 < a.vertices.size(); first += 3)
        OA_CHECK(triangle_color(a, first) == triangle_color(b, first));
}

/// Compares every RGBA texel of one transient picture with its persistent reference.
/// @param actual the frame-local atlas
/// @param rectangle its material rectangle
/// @param expected the cold persistent reference atlas
void same_effect_texels(
    const live::Scene& actual, const live::AtlasRect& rectangle, const live::Scene& expected
) {
    const auto material =
        std::find_if(expected.materials.begin(), expected.materials.end(), [&](const auto& entry) {
            return entry.second.width == rectangle.width && entry.second.height == rectangle.height;
        });
    OA_CHECK(material != expected.materials.end());
    if (material == expected.materials.end())
        return;
    const auto& other = material->second;
    for (uint32_t row = 0; row < rectangle.height; ++row) {
        const auto from = (std::size_t{rectangle.y + row} * actual.texture_width + rectangle.x) * 4;
        const auto reference = (std::size_t{other.y + row} * expected.texture_width + other.x) * 4;
        OA_CHECK(
            std::memcmp(
                actual.texture_rgba.data() + from,
                expected.texture_rgba.data() + reference,
                std::size_t{rectangle.width} * 4
            ) == 0
        );
    }
}

/// Colored and light variants share reserved rows safely with animated unit shadows.
void frame_rows_hold_effects() {
    namespace timers = oa::app::bench_timers;
    Fixture fixture;
    fixture.inputs.clip_projection = {1, 0, 0, 0, 0, -0.5F, 1, 0, 0, 1, 0, 0};
    fixture.inputs.clip_width = fixture.inputs.clip_height = 64;
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    std::array<oa::formats::gaf::RenderedFrame, 2> art{};
    art[0].width = art[0].height = 200;
    art[0].pixels.assign(40'000, 110);
    art[0].coverage.assign(40'000, 1);
    art[0].coverage[2] = 0;
    art[1].width = 16;
    art[1].height = 8;
    art[1].pixels.assign(128, ground_index);
    art[1].coverage.assign(128, 1);
    art[1].coverage[0] = 0;
    for (std::size_t index = 0; index < 3; ++index) {
        fixture.draws.sprites.push_back({&art[index == 1 ? 1 : 0], {4, 4}});
        fixture.draws.sprites.back().world_position =
            oa::present::scene::FixedPoint{8 * fixed, index == 1 ? 8 * fixed : 0, 16 * fixed};
        fixture.draws.draws.push_back(
            {index == 1 ? oa::app::WorldDrawKind::sprite : oa::app::WorldDrawKind::lit_sprite,
             static_cast<uint32_t>(index)}
        );
    }
    oa::present::model::ModelState state{};
    state.image = oa::present::create_sprite(8, 8);
    state.image.sprite.key = 1;
    std::fill(state.image.pixels.begin(), state.image.pixels.end(), 1);
    oa::Unit unit{};
    unit.position = {3 * fixed, 0, 8 * fixed};
    oa::UnitDef definition{};
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.unit = &unit;
    draw.model.state = &state;
    draw.model.def = &definition;
    draw.plan.linked.drawn = true;
    draw.plan.model.from_image = true;
    fixture.inputs.graphics_flags =
        oa::present::model::graphics_shadows | oa::present::model::graphics_vehicle_shadows;
    fixture.scene.texture_width = fixture.scene.texture_height = 4096;
    fixture.scene.frame_rows = 256;
    timers::reset(true);
    uint64_t ground{};
    for (uint32_t frame = 0; frame < 48; ++frame) {
        art[0].pixels[0] = static_cast<uint8_t>(80 + frame % 31);
        art[0].pixels[1] = static_cast<uint8_t>(80 + frame / 31);
        art[1].pixels[3] = static_cast<uint8_t>(ground_index + frame % 2);
        state.image.pixels[4] = static_cast<uint8_t>(frame % 2);
        fixture.draws.flash_strength =
            frame % 2 ? oa::app::FlashStrength::reduced : oa::app::FlashStrength::full;
        fixture.draws.sprites[1].effect_opacity = frame % 2 ? 0.4F : 1.0F;
        fixture.draws.sprites[1].effect_scale = frame % 2 ? 0.5F : 1.0F;
        const auto before = timers::timers.totals;
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        const auto packed = timers::totals_since(timers::timers.totals, before);
        for (const auto value : {timers::MaterialKind::effect, timers::MaterialKind::light})
            OA_CHECK(packed.persistent_materials[static_cast<std::size_t>(value)] == 0);
        OA_CHECK(packed.atlas_emptied == 0);
        OA_CHECK(fixture.scene.frame.effect_area == 40'128);
        OA_CHECK(fixture.scene.passes.effect_materials.size() == 3);
        OA_CHECK(fixture.scene.passes.effect_materials[0].has_value());
        OA_CHECK(fixture.scene.passes.effect_materials[1].has_value());
        OA_CHECK(
            fixture.scene.passes.effect_materials[0] == fixture.scene.passes.effect_materials[2]
        );
        for (const auto& [first_key, first] : fixture.scene.frame.materials)
            for (const auto& [second_key, second] : fixture.scene.frame.materials)
                if (first_key != second_key)
                    OA_CHECK(
                        first.x + first.width <= second.x || second.x + second.width <= first.x ||
                        first.y + first.height <= second.y || second.y + second.height <= first.y
                    );
        if (frame < 2)
            ground = fixture.scene.ground_revision;
        OA_CHECK(fixture.scene.ground_revision == ground);
        live::Scene reference{};
        reference.texture_width = reference.texture_height = 4096;
        OA_CHECK(live::build(fixture.inputs, reference, fixture.error));
        same_effect_picture(fixture.scene, reference);
        if (fixture.scene.passes.effect_materials[0] && fixture.scene.passes.effect_materials[1]) {
            same_effect_texels(fixture.scene, *fixture.scene.passes.effect_materials[0], reference);
            same_effect_texels(fixture.scene, *fixture.scene.passes.effect_materials[1], reference);
        }
        OA_CHECK(
            unit.position.x == 3 * fixed && unit.position.y == 0 && unit.position.z == 8 * fixed
        );
    }
    const auto revision = fixture.scene.texture_revision;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.texture_revision == revision);
    OA_CHECK(
        fixture.scene.atlas_update.frame_first_row == fixture.scene.atlas_update.frame_end_row
    );
    timers::reset(false);
}

/// A tall flash starts the frame arena before persistent animation variants accumulate.
void frame_rows_begin_for_tall_effects() {
    Fixture fixture;
    fixture.inputs.clip_projection = {1, 0, 0, 0, 0, -0.5F, 1, 0, 0, 1, 0, 0};
    fixture.inputs.clip_width = fixture.inputs.clip_height = 64;
    oa::formats::gaf::RenderedFrame flash{};
    flash.width = flash.height = 200;
    flash.pixels.assign(40'000, 110);
    flash.coverage.assign(40'000, 1);
    fixture.draws.sprites.push_back({&flash, {4, 4}});
    fixture.draws.sprites[0].world_position =
        oa::present::scene::FixedPoint{8 * 65536, 0, 16 * 65536};
    fixture.draws.draws.push_back({oa::app::WorldDrawKind::lit_sprite, 0});
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.frame_rows == 208);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.ground_kept);
    const auto materials = fixture.scene.materials.size();
    const auto ground = fixture.scene.ground_revision;
    fixture.draws.sprites.resize(128, fixture.draws.sprites[0]);
    for (uint32_t index = 1; index < 128; ++index)
        fixture.draws.draws.push_back({oa::app::WorldDrawKind::lit_sprite, index});
    flash.pixels[0] = 80;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.frame_rows == 208);
    OA_CHECK(fixture.scene.frame.effect_area == 40'000);
    OA_CHECK(fixture.scene.frame.spilled_area == 0);
    OA_CHECK(fixture.scene.materials.size() == materials);
    OA_CHECK(fixture.scene.ground_revision == ground);
    OA_CHECK(fixture.scene.atlas_update.first_row == fixture.scene.atlas_update.end_row);
    for (const auto& rectangle : fixture.scene.passes.effect_materials)
        OA_CHECK(rectangle == fixture.scene.passes.effect_materials[0]);
}

/// A battle's tall effects, changing every frame, beside tall pictures kept
/// from frame to frame, over ground that takes the rest of the atlas:
/// the frame that first finds too few rows for its effects empties the
/// atlas, and the ground leaves their rows and the pictures' from then on,
/// so the frames after it neither empty the atlas nor pack the ground
/// again.
void frame_rows_kept_beside_wide_ground() {
    namespace timers = oa::app::bench_timers;
    Fixture fixture;
    auto& map = fixture.map;
    map.attribute_width = map.attribute_height = 128;
    map.attributes.assign(128 * 128, {});
    map.tile_width = map.tile_height = 64;
    map.tile_count = 4096;
    map.tile_indices.resize(4096);
    for (uint16_t index = 0; index < 4096; ++index)
        map.tile_indices[index] = index;
    map.tile_palette_indices.resize(std::size_t{4096} * 32 * 32);
    for (std::size_t texel = 0; texel < map.tile_palette_indices.size(); ++texel)
        map.tile_palette_indices[texel] =
            (texel / 1024 + texel) % 2 != 0 ? ground_index : alternate_index;
    fixture.inputs.right = fixture.inputs.bottom = 2048;
    fixture.inputs.clip_projection = {0.0625F, 0, 0, 0, 0, -0.03125F, 0.0625F, 0, 0, 1, 0, 0};
    fixture.inputs.clip_width = fixture.inputs.clip_height = 128;
    fixture.inputs.sight.mapping = fixture.inputs.sight.line_of_sight = false;
    fixture.scene.texture_width = fixture.scene.texture_height = 4096;
    // A tall flash and smaller fire, each frame drawn afresh.
    std::array<oa::formats::gaf::RenderedFrame, 2> art{};
    art[0].width = art[0].height = 200;
    art[0].pixels.assign(40'000, 110);
    art[0].coverage.assign(40'000, 1);
    art[1].width = art[1].height = 96;
    art[1].pixels.assign(9'216, 120);
    art[1].coverage.assign(9'216, 1);
    for (uint32_t index = 0; index < 8; ++index) {
        fixture.draws.sprites.push_back({&art[index == 0 ? 0 : 1], {4, 4}});
        fixture.draws.sprites.back().world_position =
            oa::present::scene::FixedPoint{int32_t(64 + index * 128) * 65536, 0, 1024 * 65536};
        fixture.draws.draws.push_back({oa::app::WorldDrawKind::lit_sprite, index});
    }
    // Four tall pictures of scenery, which stay in the atlas.
    std::array<oa::formats::gaf::RenderedFrame, 4> scenery{};
    for (uint32_t index = 0; index < scenery.size(); ++index) {
        scenery[index].width = scenery[index].height = 150;
        scenery[index].pixels.assign(22'500, static_cast<uint8_t>(2 + index));
        scenery[index].coverage.assign(22'500, 1);
        fixture.draws.sprites.push_back({&scenery[index], {int32_t(256 + index * 256), 512}});
        fixture.draws.draws.push_back(
            {oa::app::WorldDrawKind::sprite,
             static_cast<uint32_t>(fixture.draws.sprites.size() - 1)}
        );
    }
    timers::reset(true);
    std::optional<uint32_t> first_emptied;
    uint64_t ground{};
    for (uint32_t frame = 0; frame < 24; ++frame) {
        art[0].pixels[0] = static_cast<uint8_t>(80 + frame);
        art[1].pixels[0] = static_cast<uint8_t>(100 + frame);
        const auto before = timers::timers.totals;
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        const auto packed = timers::totals_since(timers::timers.totals, before);
        if (packed.atlas_emptied != 0 && !first_emptied) {
            first_emptied = frame;
            continue;
        }
        if (!first_emptied)
            continue;
        if (frame == *first_emptied + 1)
            ground = fixture.scene.ground_revision;
        OA_CHECK(packed.atlas_emptied == 0);
        OA_CHECK(fixture.scene.ground_revision == ground);
    }
    OA_CHECK(first_emptied.has_value() && *first_emptied < 20);
    timers::reset(false);
}

/// Over-cap lists and pictures too tall for frame rows retain the ordinary material path.
void frame_effect_fallbacks() {
    Fixture fixture;
    oa::formats::gaf::RenderedFrame art{};
    art.width = art.height = 4;
    art.pixels.assign(16, ground_index);
    art.coverage.assign(16, 1);
    fixture.draws.sprites.resize(65'537);
    fixture.draws.sprites[0] = {&art, {4, 4}};
    fixture.draws.sprites[0].world_position =
        oa::present::scene::FixedPoint{8 * 65536, 8 * 65536, 16 * 65536};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.passes.effect_materials.empty());
    OA_CHECK(fixture.scene.frame.effect_area == 0);
    OA_CHECK(fixture.scene.sprite_count == 1);
    fixture.draws.sprites.resize(1);
    art.pixels[0] = alternate_index;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.passes.effect_materials.size() == 1);
    art.pixels[1] = alternate_index;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.passes.effect_materials[0].has_value());
    // A valid picture taller than the half-atlas arena must still fit the
    // persistent path after a previous frame reserved many transient rows.
    Fixture tall;
    art.width = 16;
    art.height = 2050;
    art.pixels.assign(32'800, ground_index);
    art.coverage.assign(32'800, 1);
    tall.draws.sprites.push_back({&art, {4, 4}});
    tall.draws.sprites[0].world_position =
        oa::present::scene::FixedPoint{8 * 65536, 8 * 65536, 16 * 65536};
    tall.map.attribute_width = tall.map.attribute_height = 128;
    tall.map.attributes.assign(128 * 128, {});
    tall.map.tile_width = tall.map.tile_height = 64;
    tall.map.tile_count = 4096;
    tall.map.tile_indices.resize(4096);
    for (uint16_t index = 0; index < 4096; ++index)
        tall.map.tile_indices[index] = index;
    tall.map.tile_palette_indices.assign(4096 * 32 * 32, ground_index);
    tall.inputs.right = tall.inputs.bottom = 2048;
    tall.inputs.sight.mapping = tall.inputs.sight.line_of_sight = false;
    tall.scene.texture_width = tall.scene.texture_height = 4096;
    tall.scene.frame_rows = 2048;
    tall.scene.last_frame_material_area = 8 * 1024 * 1024;
    OA_CHECK(live::build(tall.inputs, tall.scene, tall.error));
    OA_CHECK(!tall.scene.out_of_room);
    OA_CHECK(tall.scene.frame_rows == 0);
    OA_CHECK(tall.scene.sprite_count == 1);
    OA_CHECK(!tall.scene.passes.effect_materials[0]);
    live::Scene reference{};
    reference.texture_width = reference.texture_height = 4096;
    OA_CHECK(live::build(tall.inputs, reference, tall.error));
    same_effect_picture(tall.scene, reference);
    // Culled malformed art must not be decoded by the preparation pass.
    art.pixels.clear();
    tall.inputs.sight.mapping = tall.inputs.sight.line_of_sight = true;
    tall.mapped[0] = 0;
    OA_CHECK(live::build(tall.inputs, tall.scene, tall.error));
    OA_CHECK(tall.scene.sprite_count == 0);
}

/// Retained terrain indices match cache-cleared queries through geometry, camera and FP changes.
void ground_index_reuse() {
    namespace timers = oa::app::bench_timers;
    timers::reset(true);
    Fixture fixture;
    fixture.map.attribute_width = fixture.map.attribute_height = 8;
    fixture.map.attributes.assign(64, {});
    fixture.map.tile_width = fixture.map.tile_height = 4;
    fixture.map.tile_indices.assign(16, 0);
    fixture.inputs.right = fixture.inputs.bottom = 128;
    fixture.inputs.clip_projection = {1, 0, 0, 0, 0, -0.5F, 1, 0, 0, 1, 0, 0};
    fixture.inputs.clip_width = fixture.inputs.clip_height = 128;
    fixture.inputs.view_direction = {0, 1, 0.5F};
    std::array<uint16_t, 16> coverage{};
    std::array<uint16_t, 16> mapped{};
    coverage.fill(1);
    mapped.fill(viewer_bit);
    fixture.inputs.sight.coverage = coverage;
    fixture.inputs.sight.player_bits = mapped;
    fixture.inputs.sight.width = fixture.inputs.sight.height = 4;
    oa::formats::gaf::RenderedFrame art{};
    art.width = art.height = 8;
    art.origin_x = 4;
    art.origin_y = 8;
    art.pixels.assign(64, alternate_index);
    art.coverage.assign(64, 1);
    fixture.draws.sprites.push_back({&art, {48, 48}});
    fixture.draws.sprites[0].world_position =
        oa::present::scene::FixedPoint{48 * 65536, 0, 48 * 65536};
    fixture.draws.sprites[0].surface_effect = true;
    live::Scene reference{};
    const auto compare = [&]() {
        reference.ground_index_cache.valid = false;
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(live::build(fixture.inputs, reference, fixture.error));
        same_effect_picture(fixture.scene, reference);
        OA_CHECK(reference.passes.ground_indices.builds == 1);
        OA_CHECK(reference.passes.ground_indices.hits == 0);
    };
    const auto warmed = [&]() {
        compare();
        compare();
        compare();
        OA_CHECK(fixture.scene.passes.ground_indices.hits == 1);
        OA_CHECK(fixture.scene.passes.ground_indices.builds == 0);
        OA_CHECK(fixture.scene.passes.ground_indices.triangles == 0);
        OA_CHECK(fixture.scene.ground_index_cache.valid);
    };
    warmed();
    // The index lies along world x and z: turning the camera keeps it.
    const auto retained = fixture.scene.ground_index_cache.key;
    fixture.inputs.view_direction = {0.5F, 1, 0.5F};
    compare();
    OA_CHECK(fixture.scene.passes.ground_indices.builds == 0);
    OA_CHECK(fixture.scene.passes.ground_indices.hits == 1);
    OA_CHECK(fixture.scene.ground_index_cache.key == retained);
    warmed();
    const auto before_height = fixture.scene.ground_index_cache.key.revision;
    fixture.map.attributes[3 * 8 + 3].height = 12;
    compare();
    OA_CHECK(fixture.scene.passes.ground_indices.builds == 1);
    warmed();
    OA_CHECK(fixture.scene.ground_index_cache.key.revision != before_height);
    coverage[15] = 0;
    compare();
    OA_CHECK(fixture.scene.passes.ground_indices.builds == 1);
    warmed();
    fixture.palette[alternate_index * oa::palette_entry_bytes] += 3;
    compare();
    OA_CHECK(fixture.scene.passes.ground_indices.builds == 1);
    warmed();
    oa::Unit building{};
    building.flags = OA_UNIT_FLAG_BUILDING;
    building.footprint_x = building.footprint_z = 2;
    building.position = {48 * 65536, 8 * 65536, 48 * 65536};
    fixture.draws.models.resize(1);
    fixture.draws.models[0].model.unit = &building;
    fixture.draws.models[0].plan.linked.drawn = true;
    compare();
    OA_CHECK(fixture.scene.passes.ground_indices.builds == 1);
    OA_CHECK(!fixture.scene.ground_index_cache.valid);
    warmed();
    const auto cut = fixture.scene.ground_index_cache.key.revision;
    building.position.x += 16 * 65536;
    compare();
    OA_CHECK(fixture.scene.passes.ground_indices.builds == 1);
    OA_CHECK(!fixture.scene.ground_index_cache.valid);
    warmed();
    OA_CHECK(fixture.scene.ground_index_cache.key.revision != cut);
    const int rounding = std::fegetround();
    if (rounding != -1 && std::fesetround(FE_UPWARD) == 0) {
        compare();
        OA_CHECK(fixture.scene.passes.ground_indices.builds == 1);
        warmed();
        const auto altered_control = fixture.scene.ground_index_cache.key.float_control;
        OA_CHECK(std::fesetround(rounding) == 0);
        compare();
        OA_CHECK(fixture.scene.passes.ground_indices.builds == 1);
        warmed();
        OA_CHECK(fixture.scene.ground_index_cache.key.float_control != altered_control);
    }
    // Copying or moving a Scene retains owned buffers, never a GroundIndex
    // pointing at the other Scene's memory.
    auto copied = fixture.scene;
    OA_CHECK(live::build(fixture.inputs, copied, fixture.error));
    OA_CHECK(copied.passes.ground_indices.hits == 1);
    same_effect_picture(copied, fixture.scene);
    fixture.scene = std::move(copied);
    compare();
    OA_CHECK(fixture.scene.passes.ground_indices.hits == 1);
    // The same indices are safe when sprite bands execute on pool workers.
    oa::platform::job_pool::Pool pool{3};
    fixture.inputs.pool = &pool;
    warmed();
    const auto totals = timers::timers.totals;
    OA_CHECK(totals.ground_index_builds > 0 && totals.ground_index_hits > 0);
    OA_CHECK(totals.ground_index_triangles > 0 && totals.ground_index_wall_ms > 0);
    const auto delta = timers::totals_since(totals, timers::Totals{});
    timers::Totals summed{};
    timers::add_totals(summed, delta);
    OA_CHECK(summed.ground_index_builds == totals.ground_index_builds);
    OA_CHECK(summed.ground_index_hits == totals.ground_index_hits);
    OA_CHECK(summed.ground_index_triangles == totals.ground_index_triangles);
    OA_CHECK(summed.ground_index_wall_ms == totals.ground_index_wall_ms);
    // A failed nonfinite rebuild cannot expose a previously valid index.
    auto clean = fixture.scene;
    fixture.inputs.pool = nullptr;
    OA_CHECK(!fixture.scene.cut_ground.empty());
    if (!fixture.scene.cut_ground.empty()) {
        ++fixture.scene.ground_index_cache.key.revision;
        const auto before = fixture.scene.ground_index_cache;
        discard_ground_points(fixture.scene);
        fixture.scene.cut_ground[0].x = std::numeric_limits<float>::quiet_NaN();
        std::ignore = live::build(fixture.inputs, fixture.scene, fixture.error);
        OA_CHECK(!fixture.scene.ground_index_cache.valid);
        OA_CHECK(fixture.scene.ground_index_cache.attempts == before.attempts + 1);
        OA_CHECK(fixture.scene.ground_index_cache.key == before.key);
        const auto& records = fixture.scene.passes.ground_indices.diagnostics;
        OA_CHECK(records.size == 1 && records.dropped == 0);
        if (records.size == 1) {
            const auto& record = records.records[0];
            OA_CHECK(record.was_valid && !record.completed);
            OA_CHECK(record.before == before.key && record.previous_attempts == before.attempts);
            OA_CHECK(record.requested.revision + 1 == before.key.revision);
            OA_CHECK(record.requested.vertices == fixture.scene.cut_ground.size());
            OA_CHECK(
                record.reasons == static_cast<uint32_t>(live::GroundIndexMiss::index_revision)
            );
            OA_CHECK(record.world_nanoseconds == 0);
            OA_CHECK(record.total_nanoseconds == record.bounds_nanoseconds);
        }
    }
    fixture.scene = std::move(clean);
    timers::reset(true);

    Fixture empty;
    empty.map.attribute_width = empty.map.attribute_height = 1;
    empty.map.attributes.resize(1);
    empty.inputs.right = empty.inputs.bottom = 0;
    empty.inputs.clip_projection = {1, 0, 0, 0, 0, -0.5F, 1, 0, 0, 1, 0, 0};
    empty.inputs.clip_width = empty.inputs.clip_height = 32;
    empty.draws.sprites.push_back({&art, {4, 4}});
    empty.draws.sprites[0].world_position = oa::present::scene::FixedPoint{4 * 65536, 0, 8 * 65536};
    empty.draws.sprites[0].surface_effect = true;
    for (uint32_t frame = 0; frame < 3; ++frame) {
        timers::clear_ground_index_builds();
        OA_CHECK(live::build(empty.inputs, empty.scene, empty.error));
        const auto& work = empty.scene.passes.ground_indices;
        OA_CHECK(work.diagnostics.dropped == 0);
        if (frame < 2) {
            OA_CHECK(work.diagnostics.size == 1 && work.builds == 1);
            if (work.diagnostics.size == 1) {
                const auto& record = work.diagnostics.records[0];
                OA_CHECK(record.completed && record.requested.vertices == 0);
                OA_CHECK(record.previous_attempts == frame);
                OA_CHECK(record.total_nanoseconds == work.build_nanoseconds);
            }
            OA_CHECK(timers::timers.ground_index_builds.size == 1);
        } else {
            OA_CHECK(work.diagnostics.size == 0 && work.builds == 0 && work.hits == 1);
            OA_CHECK(timers::timers.ground_index_builds.size == 0);
        }
    }
    OA_CHECK(empty.scene.terrain_vertex_count == 0);
    OA_CHECK(empty.scene.passes.ground_indices.hits == 1);
    OA_CHECK(empty.scene.ground_index_cache.layout.columns == 0);
    OA_CHECK(empty.scene.ground_index_cache.layout.rows == 0);
    OA_CHECK(empty.scene.ground_index_cache.attempts == 2);
    timers::reset(false);
}

/// Tells whether two scenes built the same frame: the same vertices in the
/// same order, unit ranges, counts and atlas, and the same share of the
/// next kept ground sent to the card.
///
/// @param a one scene
/// @param b the other
/// @return true when they are the same
bool same_frame(const live::Scene& a, const live::Scene& b) {
    const auto same_vertices = [](const std::vector<oa::app::renderer_live_gpu::Vertex>& x,
                                  const std::vector<oa::app::renderer_live_gpu::Vertex>& y) {
        return x.size() == y.size() &&
               (x.empty() || std::memcmp(x.data(), y.data(), x.size() * sizeof(x[0])) == 0);
    };
    const auto same_ranges = [](const std::vector<live::UnitRange>& x,
                                const std::vector<live::UnitRange>& y) {
        return std::equal(
            x.begin(), x.end(), y.begin(), y.end(), [](const auto& left, const auto& right) {
                return left.unit_id == right.unit_id && left.first_vertex == right.first_vertex &&
                       left.vertex_count == right.vertex_count;
            }
        );
    };
    const auto& card = a.card_ground;
    const auto& other_card = b.card_ground;
    const bool same_card_ground =
        card.vertex_count == other_card.vertex_count &&
        (card.revision == 0) == (other_card.revision == 0) &&
        (card.next_revision == 0) == (other_card.next_revision == 0) &&
        card.next_first == other_card.next_first && card.next_count == other_card.next_count &&
        card.next.size() == other_card.next.size() &&
        (card.next.empty() ||
         std::memcmp(card.next.data(), other_card.next.data(), card.next.size_bytes()) == 0);
    const auto& update = a.atlas_update;
    const auto& other = b.atlas_update;
    return same_card_ground && same_vertices(a.vertices, b.vertices) &&
           same_ranges(a.unit_ranges, b.unit_ranges) &&
           same_vertices(a.translucent_vertices, b.translucent_vertices) &&
           same_ranges(a.translucent_ranges, b.translucent_ranges) &&
           a.terrain_vertex_count == b.terrain_vertex_count && a.model_count == b.model_count &&
           a.sprite_count == b.sprite_count && a.shadow_count == b.shadow_count &&
           a.particle_count == b.particle_count && a.nano_particle_count == b.nano_particle_count &&
           a.texture_rgba == b.texture_rgba && a.texture_width == b.texture_width &&
           a.texture_height == b.texture_height && a.texture_revision == b.texture_revision &&
           update.previous_revision == other.previous_revision &&
           update.first_row == other.first_row && update.end_row == other.end_row &&
           update.frame_first_row == other.frame_first_row &&
           update.frame_end_row == other.frame_end_row &&
           update.regions.size() == other.regions.size() && a.frame_rows == b.frame_rows &&
           a.frame.order == b.frame.order && a.materials.size() == b.materials.size();
}

/// Deferred ground queries distinguish first cache use from a later key mismatch.
void ground_index_build_diagnostics() {
    namespace timers = oa::app::bench_timers;
    Fixture fixture;
    auto& in = fixture.inputs;
    in.sight.mapping = in.sight.line_of_sight = false;
    in.clip_width = in.clip_height = 32;
    in.clip_projection = {1, 0, 0, 0, 0, -0.5F, 1, 0, 0, 1, 0, 0};
    in.view_direction = {0, 1, 0.5F};
    oa::formats::gaf::RenderedFrame art{};
    art.width = art.height = 8;
    art.origin_x = 4;
    art.origin_y = 8;
    art.pixels.assign(64, alternate_index);
    art.coverage.assign(64, 1);
    fixture.draws.sprites.push_back({&art, {8, 8}});
    fixture.draws.sprites[0].world_position =
        oa::present::scene::FixedPoint{8 * 65536, 0, 8 * 65536};
    live::Scene ordinary;
    const auto compare = [&] {
        timers::reset(false);
        OA_CHECK(live::build(in, ordinary, fixture.error));
        timers::reset(true);
        OA_CHECK(live::build(in, fixture.scene, fixture.error));
        OA_CHECK(fixture.error.empty());
        OA_CHECK(same_frame(fixture.scene, ordinary));
    };
    // Ordinary standing sprites never request these ground indices. The
    // cache stays unused while the scene and material atlas become warm.
    for (uint32_t frame = 0; frame < 5; ++frame) {
        compare();
        const auto& work = fixture.scene.passes.ground_indices;
        OA_CHECK(work.builds == 0 && work.hits == 0 && work.diagnostics.size == 0);
        OA_CHECK(fixture.scene.ground_index_cache.attempts == 0);
        OA_CHECK(!fixture.scene.ground_index_cache.valid);
        OA_CHECK(timers::timers.ground_index_builds.size == 0);
    }
    fixture.draws.sprites[0].surface_effect = true;
    compare();
    const auto& first_work = fixture.scene.passes.ground_indices;
    OA_CHECK(first_work.builds == 1 && first_work.hits == 0);
    OA_CHECK(first_work.diagnostics.size == 1 && first_work.diagnostics.dropped == 0);
    if (first_work.diagnostics.size == 1) {
        const auto& record = first_work.diagnostics.records[0];
        OA_CHECK(!record.was_valid && record.completed && record.previous_attempts == 0);
        OA_CHECK(record.before == live::GroundIndexKey{});
        OA_CHECK(record.requested == fixture.scene.ground_index_cache.key);
        OA_CHECK(record.requested.revision != 0 && record.requested.vertices != 0);
        constexpr auto invalid = static_cast<uint32_t>(live::GroundIndexMiss::index_invalid);
        constexpr auto uncached = static_cast<uint32_t>(live::GroundIndexMiss::index_uncached);
        OA_CHECK((record.reasons & invalid) != 0 && (record.reasons & uncached) == 0);
        OA_CHECK(record.total_nanoseconds == record.bounds_nanoseconds + record.world_nanoseconds);
        OA_CHECK(record.total_nanoseconds == first_work.build_nanoseconds);
        const auto& global = timers::timers.ground_index_builds;
        OA_CHECK(global.size == 1 && global.dropped == 0);
        if (global.size == 1) {
            OA_CHECK(global.records[0].before == record.before);
            OA_CHECK(global.records[0].requested == record.requested);
            OA_CHECK(global.records[0].total_nanoseconds == record.total_nanoseconds);
        }
    }
    const auto first_key = fixture.scene.ground_index_cache.key;
    compare();
    OA_CHECK(fixture.scene.passes.ground_indices.builds == 0);
    OA_CHECK(fixture.scene.passes.ground_indices.hits == 1);
    OA_CHECK(fixture.scene.passes.ground_indices.diagnostics.size == 0);
    OA_CHECK(timers::timers.ground_index_builds.size == 0);
    OA_CHECK(fixture.scene.ground_index_cache.attempts == 1);
    // Turning the camera keeps the index along world x and z.
    in.view_direction = {0.5F, 1, 0.5F};
    compare();
    OA_CHECK(fixture.scene.passes.ground_indices.builds == 0);
    OA_CHECK(fixture.scene.passes.ground_indices.hits == 1);
    OA_CHECK(fixture.scene.passes.ground_indices.diagnostics.size == 0);
    OA_CHECK(fixture.scene.ground_index_cache.key == first_key);
    // A copied Scene owns its index buffers and its cache-local history.
    // Clearing the benchmark's records never resets either cache's history.
    auto copied = fixture.scene;
    const auto old_key = fixture.scene.ground_index_cache.key;
    const auto old_attempts = fixture.scene.ground_index_cache.attempts;
    ++copied.ground_index_cache.key.revision;
    timers::clear_ground_index_builds();
    OA_CHECK(live::build(in, copied, fixture.error));
    OA_CHECK(copied.ground_index_cache.attempts == old_attempts + 1);
    const auto& changed = copied.passes.ground_indices.diagnostics;
    OA_CHECK(changed.size == 1 && changed.dropped == 0);
    if (changed.size == 1) {
        const auto& record = changed.records[0];
        OA_CHECK(record.was_valid && record.completed && record.previous_attempts == 1);
        OA_CHECK(record.requested == first_key);
        OA_CHECK(record.reasons == static_cast<uint32_t>(live::GroundIndexMiss::index_revision));
    }
    OA_CHECK(fixture.scene.ground_index_cache.attempts == old_attempts);
    OA_CHECK(fixture.scene.ground_index_cache.key == old_key);
    fixture.scene = std::move(copied);
    compare();
    OA_CHECK(fixture.scene.ground_index_cache.attempts == old_attempts + 1);
    OA_CHECK(fixture.scene.passes.ground_indices.hits == 1);
    OA_CHECK(fixture.scene.passes.ground_indices.diagnostics.size == 0);
    // Disabled timing changes neither the result nor cache bookkeeping,
    // while avoiding records and phase-clock reads for a forced rebuild.
    const auto before_disabled = fixture.scene.ground_index_cache.attempts;
    fixture.scene.ground_index_cache.valid = false;
    timers::reset(false);
    OA_CHECK(live::build(in, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.ground_index_cache.attempts == before_disabled + 1);
    OA_CHECK(fixture.scene.passes.ground_indices.builds == 1);
    OA_CHECK(fixture.scene.passes.ground_indices.build_nanoseconds == 0);
    OA_CHECK(fixture.scene.passes.ground_indices.diagnostics.size == 0);
    OA_CHECK(timers::timers.ground_index_builds.size == 0);
    OA_CHECK(same_frame(fixture.scene, ordinary));
}

/// Ground-build records retain their bounded prefix and count overflow without allocation.
void ground_index_build_record_storage() {
    namespace timers = oa::app::bench_timers;
    live::GroundIndexBuilds more{};
    more.size = more.capacity;
    more.dropped = 3;
    for (std::size_t index = 0; index < more.size; ++index) {
        more.records[index].requested.revision = index + 1;
        more.records[index].previous_attempts = index;
    }
    timers::reset(true);
    timers::count_ground_index_builds(more);
    OA_CHECK(timers::timers.ground_index_builds.size == more.capacity);
    OA_CHECK(timers::timers.ground_index_builds.dropped == more.dropped);
    timers::count_ground_index_builds(more);
    OA_CHECK(timers::timers.ground_index_builds.size == more.capacity);
    OA_CHECK(timers::timers.ground_index_builds.dropped == more.capacity + more.dropped * 2);
    for (std::size_t index = 0; index < more.capacity; ++index) {
        const auto& record = timers::timers.ground_index_builds.records[index];
        OA_CHECK(record.requested.revision == index + 1 && record.previous_attempts == index);
    }
    timers::count_ground_indices(1, 2, 3, 4);
    const auto counted = timers::timers.totals;
    timers::clear_ground_index_builds();
    OA_CHECK(timers::timers.ground_index_builds.size == 0);
    OA_CHECK(timers::timers.ground_index_builds.dropped == 0);
    OA_CHECK(timers::timers.totals.ground_index_builds == counted.ground_index_builds);
    OA_CHECK(timers::timers.totals.ground_index_hits == counted.ground_index_hits);
    timers::reset(false);
    timers::count_ground_index_builds(more);
    OA_CHECK(timers::timers.ground_index_builds.size == 0);
    OA_CHECK(timers::timers.ground_index_builds.dropped == 0);
}

/// A repeatable stream of numbers for the ground-query checks.
struct QueryRandom {
    uint64_t state{};

    /// @return the next number, at least 0 and below 1
    double next() {
        state += 0x9e3779b97f4a7c15ULL;
        uint64_t mixed = state;
        mixed = (mixed ^ (mixed >> 30)) * 0xbf58476d1ce4e5b9ULL;
        mixed = (mixed ^ (mixed >> 27)) * 0x94d049bb133111ebULL;
        mixed ^= mixed >> 31;
        return static_cast<double>(mixed >> 11) * 0x1p-53;
    }

    /// @param low the least number
    /// @param high the number every one is below
    /// @return the next number between them
    double between(double low, double high) { return low + (high - low) * next(); }
};

/// The ground of a ground-query check: every triangle's corners, in drawing order.
using QueryGround = std::vector<live::GroundCoordinate>;

/// Lists a ground's triangles along two axes as an index along them lists
/// them: each corner's places worked out in doubles, in corner order, and
/// the least and greatest rounded to floats.
///
/// @param ground the triangles
/// @param axes the axes
/// @return each triangle's least and greatest place along the first axis, then the second
std::vector<std::array<float, 4>>
query_bounds(const QueryGround& ground, const live::GroundIndex::Axes& axes) {
    constexpr double none = std::numeric_limits<double>::infinity();
    std::vector<std::array<float, 4>> bounds(ground.size() / 3);
    for (std::size_t triangle = 0; triangle < bounds.size(); ++triangle) {
        std::array<double, 4> bound{none, -none, none, -none};
        for (std::size_t corner = 0; corner < 3; ++corner) {
            const auto& vertex = ground[triangle * 3 + corner];
            const double first = axes[0] * vertex.x + axes[1] * vertex.z;
            const double second = axes[2] * vertex.x + axes[3] * vertex.z;
            bound = {
                std::min(bound[0], first),
                std::max(bound[1], first),
                std::min(bound[2], second),
                std::max(bound[3], second)
            };
        }
        bounds[triangle] = {
            static_cast<float>(bound[0]),
            static_cast<float>(bound[1]),
            static_cast<float>(bound[2]),
            static_cast<float>(bound[3])
        };
    }
    return bounds;
}

/// Checks a standing card's ground queries over one ground: the index
/// along world x and z offers, of the triangles whose bounds along the
/// card's axes overlap its area, every one once and none other once its
/// offers are tested along the axes, just as an index along the card's own
/// axes lists them, for cameras turned every way round.
///
/// @param ground the triangles
/// @param random the numbers the cameras and cards are drawn from
/// @param queries how many cards to query
/// @param edge the ground's extent along world x and z, in map pixels
void check_card_queries(
    const QueryGround& ground, QueryRandom& random, uint32_t queries, double edge
) {
    constexpr float none = std::numeric_limits<float>::infinity();
    live::GroundIndexMemory world_memory;
    world_memory.bounds.resize(ground.size() / 3);
    double reach{};
    for (std::size_t triangle = 0; triangle < world_memory.bounds.size(); ++triangle) {
        std::array<float, 4> bound{none, -none, none, -none};
        for (std::size_t corner = 0; corner < 3; ++corner) {
            const auto& vertex = ground[triangle * 3 + corner];
            bound = {
                std::min(bound[0], vertex.x),
                std::max(bound[1], vertex.x),
                std::min(bound[2], vertex.z),
                std::max(bound[3], vertex.z)
            };
        }
        reach = std::max(
            {reach,
             std::abs(double{bound[0]}),
             std::abs(double{bound[1]}),
             std::abs(double{bound[2]}),
             std::abs(double{bound[3]})}
        );
        world_memory.bounds[triangle] = bound;
    }
    const live::GroundIndex world({1, 0, 0, 1}, world_memory, reach);
    constexpr double pi = 3.14159265358979323846;
    uint32_t checked{};
    for (uint32_t query = 0; query < queries; ++query) {
        // A standing card's axes, as a camera turned any way round gives
        // them, from just above the horizon to straight down, or axes no
        // camera gives, some with no inverse at all.
        live::GroundIndex::Axes axes{};
        const uint32_t kind = query % 8;
        if (kind < 6) {
            const double yaw = random.between(0, 2 * pi);
            const double lean =
                kind == 0 ? random.between(0.000001, 0.001) : random.between(0.05, 1);
            const auto right_x = static_cast<float>(std::cos(yaw));
            const auto right_z = static_cast<float>(std::sin(yaw));
            const auto up_x = static_cast<float>(lean * std::sin(yaw));
            const auto up_z = static_cast<float>(-lean * std::cos(yaw));
            const float determinant = right_x * up_z - right_z * up_x;
            if (std::abs(determinant) < 0.000001F)
                continue;
            const double inverse = 1.0 / static_cast<double>(determinant);
            axes = {up_z * inverse, -up_x * inverse, -right_z * inverse, right_x * inverse};
        } else if (kind == 6) {
            for (auto& axis : axes)
                axis = random.between(-4, 4);
        } else {
            axes = {1, 2, 2, 4};
        }
        const auto x = static_cast<float>(random.between(-200, edge + 200));
        const auto z = static_cast<float>(random.between(-200, edge + 200));
        const auto min_across = static_cast<float>(random.between(-64, 0));
        const auto max_across = min_across + static_cast<float>(random.between(0, 128));
        const auto min_above = static_cast<float>(random.between(-16, 0));
        const auto max_above = min_above + static_cast<float>(random.between(0, 128));
        // The area as a card's query widens it.
        const double card_reach = std::max({reach, std::abs(double{x}), std::abs(double{z})});
        const double across_margin =
            (std::abs(axes[0]) + std::abs(axes[1])) * card_reach * 0x1p-16 + 0x1p-8;
        const double above_margin =
            (std::abs(axes[2]) + std::abs(axes[3])) * card_reach * 0x1p-16 + 0x1p-8;
        const double origin_across = axes[0] * double{x} + axes[1] * double{z};
        const double origin_above = axes[2] * double{x} + axes[3] * double{z};
        const std::array<double, 4> area{
            origin_across + min_across - across_margin,
            origin_across + max_across + across_margin,
            origin_above + min_above - above_margin,
            origin_above + max_above + above_margin
        };
        const auto bounds = query_bounds(ground, axes);
        const auto overlaps = [&](uint32_t triangle) {
            const auto& bound = bounds[triangle];
            return bound[1] >= area[0] && bound[0] <= area[1] && bound[3] >= area[2] &&
                   bound[2] <= area[3];
        };
        std::vector<uint32_t> expected;
        for (uint32_t triangle = 0; triangle < bounds.size(); ++triangle)
            if (overlaps(triangle))
                expected.push_back(triangle);
        live::GroundIndexMemory card_memory;
        card_memory.bounds = bounds;
        const live::GroundIndex card(axes, card_memory, reach);
        std::vector<uint32_t> listed;
        card.visit(area[0], area[1], area[2], area[3], [&](std::size_t first) {
            listed.push_back(static_cast<uint32_t>(first / 3));
        });
        std::sort(listed.begin(), listed.end());
        OA_CHECK(listed == expected);
        std::vector<uint32_t> offered;
        world.visit_along(axes, area[0], area[1], area[2], area[3], [&](std::size_t first) {
            OA_CHECK(first % 3 == 0 && first < ground.size());
            const auto triangle = static_cast<uint32_t>(first / 3);
            if (overlaps(triangle))
                offered.push_back(triangle);
        });
        std::sort(offered.begin(), offered.end());
        OA_CHECK(offered == expected);
        ++checked;
    }
    OA_CHECK(checked * 2 > queries);
}

/// A standing card's ground query, answered from the index along world x
/// and z, tests just the triangles an index along the card's own axes
/// listed, over terrain, foundation cuts, oversized and degenerate triangles.
void ground_index_card_queries() {
    QueryRandom random{0x6f61};
    constexpr uint32_t cells = 48;
    constexpr float cell = 16;
    constexpr double edge = cells * cell;
    QueryGround terrain;
    const auto add = [](QueryGround& ground,
                        live::GroundCoordinate a,
                        live::GroundCoordinate b,
                        live::GroundCoordinate c) {
        ground.push_back(a);
        ground.push_back(b);
        ground.push_back(c);
    };
    const auto point = [&](float x, float z) {
        return live::GroundCoordinate{x, z, static_cast<float>(random.between(0, 64))};
    };
    for (uint32_t row = 0; row < cells; ++row)
        for (uint32_t column = 0; column < cells; ++column) {
            const float x = column * cell, z = row * cell;
            const auto a = point(x, z), b = point(x + cell, z), c = point(x, z + cell),
                       d = point(x + cell, z + cell);
            add(terrain, a, b, c);
            add(terrain, c, b, d);
        }
    check_card_queries(terrain, random, 400, edge);
    // Foundations cut the ground into smaller, uneven triangles, some lying
    // over others, at their leveled heights.
    auto cut = terrain;
    for (uint32_t plot = 0; plot < 40; ++plot) {
        const auto x = static_cast<float>(std::floor(random.between(0, edge - 64)));
        const auto z = static_cast<float>(std::floor(random.between(0, edge - 64)));
        const auto width = static_cast<float>(random.between(8, 64));
        const auto depth = static_cast<float>(random.between(8, 64));
        const live::GroundCoordinate middle{
            x + width * static_cast<float>(random.next()),
            z + depth * static_cast<float>(random.next()),
            40
        };
        const std::array<live::GroundCoordinate, 4> corners{
            live::GroundCoordinate{x, z, 40},
            live::GroundCoordinate{x + width, z, 40},
            live::GroundCoordinate{x + width, z + depth, 40},
            live::GroundCoordinate{x, z + depth, 40}
        };
        for (std::size_t side = 0; side < corners.size(); ++side)
            add(cut, corners[side], corners[(side + 1) % corners.size()], middle);
    }
    check_card_queries(cut, random, 400, edge);
    // Triangles reaching across much of the ground: more than an index lists
    // in its buckets, so that some are tested by every query.
    auto oversized = terrain;
    for (uint32_t sliver = 0; sliver < 48; ++sliver) {
        const auto a = point(
            static_cast<float>(random.between(0, edge)), static_cast<float>(random.between(0, edge))
        );
        const auto b = point(
            static_cast<float>(random.between(0, edge)), static_cast<float>(random.between(0, edge))
        );
        const auto c = point(a.x + static_cast<float>(random.between(-4, 4)), a.z + 2);
        add(oversized, a, b, c);
    }
    check_card_queries(oversized, random, 400, edge);
    // Triangles of no area, with signed zeros and negative places, and a
    // ground of a few scattered triangles.
    QueryGround degenerate;
    for (uint32_t triangle = 0; triangle < 64; ++triangle) {
        const auto a = point(
            static_cast<float>(random.between(-edge, edge)),
            static_cast<float>(random.between(-edge, edge))
        );
        const auto b = point(a.x + 16, a.z - 8);
        const auto c = point(a.x + 32, a.z - 16);
        add(degenerate, a, b, c);
        add(degenerate, a, a, a);
    }
    add(degenerate, {-0.0F, -0.0F, 0}, {0.0F, -0.0F, 0}, {-0.0F, 0.0F, 0});
    check_card_queries(degenerate, random, 400, edge);
    check_card_queries({}, random, 16, edge);
}

/// Keeps a real saddle-shaped map large enough for several bounds bands, using one tile's art.
struct GroundIndexThreadsFixture {
    Fixture fixture{};
    live::Scene ordinary{};
    oa::formats::gaf::RenderedFrame art{};
    oa::platform::job_pool::Pool one{1}, four{4};

    /// Presents the whole map in a small target without reducing its ground detail.
    /// @param tiles the map's width and height in terrain tiles
    explicit GroundIndexThreadsFixture(uint32_t tiles = 96) {
        const int32_t pixels = static_cast<int32_t>(tiles) * tile_edge;
        const int32_t center = pixels / 2;
        auto& map = fixture.map;
        map.attribute_width = map.attribute_height = tiles * 2;
        map.tile_width = map.tile_height = tiles;
        map.tile_indices.assign(tiles * tiles, 0);
        map.attributes.resize(map.attribute_width * map.attribute_height);
        for (uint32_t y = 0; y < map.attribute_height; ++y)
            for (uint32_t x = 0; x < map.attribute_width; ++x)
                map.attributes[y * map.attribute_width + x].height = ((x + y) & 1U) * 32;
        auto& in = fixture.inputs;
        in.sight.mapping = in.sight.line_of_sight = false;
        in.right = in.bottom = pixels;
        in.clip_width = in.clip_height = 128;
        in.detail_scale = 1;
        // The ground listed before the passes, as an Enhanced game lists it.
        in.ground_index_before_passes = true;
        const float scale = 128.0F / pixels;
        in.clip_projection = {scale, 0, 0, 0, 0, -0.5F * scale, scale, 0, 0, 1, 0, 0};
        in.view_direction = {0.25F, 1, 0.5F};
        art.width = art.height = 8;
        art.origin_x = 4;
        art.origin_y = 8;
        art.pixels.assign(64, alternate_index);
        art.coverage.assign(64, 1);
        fixture.draws.sprites.push_back({&art, {center, center}});
        fixture.draws.sprites[0].world_position =
            oa::present::scene::FixedPoint{center * 65536, 0, center * 65536};
    }

    /// Compares complete rendered frames on one and four drawing threads.
    void build() {
        discard_ground_points(ordinary);
        fixture.inputs.pool = &one;
        OA_CHECK(live::build(fixture.inputs, ordinary, fixture.error));
        OA_CHECK(fixture.error.empty());
        fixture.inputs.pool = &four;
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(fixture.error.empty());
        OA_CHECK(same_frame(fixture.scene, ordinary));
        if (fixture.scene.ground_points_revision == fixture.scene.ground_revision &&
            fixture.scene.ground_points.size() == fixture.scene.terrain_vertex_count)
            check_ground_points(fixture.scene);
    }

    /// Keeps each build's phases additive: its bounds, then its index.
    void check_build_times() const {
        const auto check = [](const live::Scene& scene) {
            const auto& work = scene.passes.ground_indices;
            OA_CHECK(work.builds != 0 && work.diagnostics.size == work.builds);
            OA_CHECK(work.diagnostics.dropped == 0);
            uint64_t total{};
            for (std::size_t index = 0; index < work.diagnostics.size; ++index) {
                const auto& record = work.diagnostics.records[index];
                OA_CHECK(record.completed);
                OA_CHECK(
                    record.bounds_nanoseconds + record.world_nanoseconds == record.total_nanoseconds
                );
                total += record.total_nanoseconds;
            }
            OA_CHECK(total == work.build_nanoseconds);
        };
        check(ordinary);
        check(fixture.scene);
    }

    /// Requires the same owned bounds, bucket order and restored scalar layout.
    void check_indices() const {
        const auto& actual = fixture.scene;
        OA_CHECK(actual.ground_index_cache.valid && ordinary.ground_index_cache.valid);
        OA_CHECK(
            actual.ground_index_cache.key.vertices == ordinary.ground_index_cache.key.vertices
        );
        const auto& a = actual.ground_index_memory;
        const auto& b = ordinary.ground_index_memory;
        OA_CHECK(a.bounds.size() == b.bounds.size());
        if (a.bounds.size() == b.bounds.size() && !a.bounds.empty())
            OA_CHECK(
                std::memcmp(
                    a.bounds.data(), b.bounds.data(), a.bounds.size() * sizeof(a.bounds[0])
                ) == 0
            );
        OA_CHECK(a.starts == b.starts && a.triangles == b.triangles && a.oversized == b.oversized);
        OA_CHECK(
            std::equal(
                a.buckets.begin(),
                a.buckets.end(),
                b.buckets.begin(),
                b.buckets.end(),
                [](const auto& left, const auto& right) {
                    return left.bucket == right.bucket && left.columns == right.columns &&
                           left.rows == right.rows;
                }
            )
        );
        const auto& layout = actual.ground_index_cache.layout;
        const auto& other = ordinary.ground_index_cache.layout;
        OA_CHECK(
            layout.low == other.low && layout.high == other.high && layout.reach == other.reach
        );
        OA_CHECK(layout.edge == other.edge && layout.inverse_edge == other.inverse_edge);
        OA_CHECK(
            layout.columns == other.columns && layout.rows == other.rows &&
            layout.listed_reach == other.listed_reach && layout.listed_extent == other.listed_extent
        );
    }
};

/// Compact coordinates retain exact queries across ownership, fallback and ground generations.
void ground_points_preserve_queries() {
    namespace timers = oa::app::bench_timers;
    timers::reset(true);
    GroundIndexThreadsFixture pair{4};
    auto& fixture = pair.fixture;
    auto& scene = fixture.scene;
    auto& in = fixture.inputs;
    const auto compare = [&] {
        scene.ground_index_cache.valid = pair.ordinary.ground_index_cache.valid = false;
        pair.build();
        pair.check_indices();
        OA_CHECK(scene.passes.ground_indices.builds == 1);
    };
    const auto publish = [&](bool remembered) {
        fixture.draws.sprites[0].surface_effect = false;
        for (uint32_t frame = 0; frame < 3; ++frame)
            pair.build();
        fixture.draws.sprites[0].surface_effect = true;
        compare();
        if (remembered) {
            OA_CHECK(scene.ground_points_revision != 0);
            OA_CHECK(scene.ground_points_revision == scene.ground_index_cache.key.revision);
            check_ground_points(scene);
        }
    };
    publish(true);
    const auto points = scene.ground_points;
    const auto revision = scene.ground_points_revision;
    OA_CHECK(!points.empty() && points.size() == scene.terrain_vertex_count);
    if (points.empty()) {
        timers::reset(false);
        return;
    }
    const auto restore = [&] {
        scene.ground_points = points;
        scene.ground_points_revision = revision;
    };
    // Poisoned optional data must remain unread when any selection key is
    // absent or stale. Every reference query reads original retained vertices.
    for (uint32_t fallback = 0; fallback < 4; ++fallback) {
        restore();
        scene.ground_points[0].x = std::numeric_limits<float>::quiet_NaN();
        if (fallback == 0)
            scene.ground_points_revision = 0;
        else if (fallback == 1)
            ++scene.ground_points_revision;
        else if (fallback == 2)
            scene.ground_points.pop_back();
        else
            scene.ground_points.clear();
        compare();
    }
    restore();
    auto copied = scene;
    OA_CHECK(copied.ground_points.data() != scene.ground_points.data());
    copied.ground_points[0].x = std::numeric_limits<float>::quiet_NaN();
    OA_CHECK(
        std::bit_cast<uint32_t>(scene.ground_points[0].x) == std::bit_cast<uint32_t>(points[0].x)
    );
    copied.ground_points[0] = points[0];
    const auto* owned = copied.ground_points.data();
    auto moved = std::move(copied);
    OA_CHECK(moved.ground_points.data() == owned);
    scene = std::move(moved);
    compare();
    // The selected payload's nonfinite point cannot leave an older valid
    // bundle published, even when its original GPU vertex is still finite.
    const auto attempts = scene.ground_index_cache.attempts;
    scene.ground_points[0].x = std::numeric_limits<float>::quiet_NaN();
    scene.ground_index_cache.valid = false;
    in.pool = &pair.four;
    OA_CHECK(live::build(in, scene, fixture.error));
    OA_CHECK(!scene.ground_index_cache.valid);
    OA_CHECK(scene.ground_index_cache.attempts == attempts + 1);
    const auto& diagnostics = scene.passes.ground_indices.diagnostics;
    OA_CHECK(diagnostics.size == 1 && diagnostics.dropped == 0);
    if (diagnostics.size == 1)
        OA_CHECK(!diagnostics.records[0].completed);
    restore();
    compare();
    // Matching source and compact signed zeros preserve the bounds' raw
    // bits, including the ordered min/max choice among equal corners.
    bool signed_zero = false;
    for (std::size_t index = 0; index < points.size(); ++index) {
        if (points[index].x != 0)
            continue;
        for (auto* current : {&scene, &pair.ordinary}) {
            current->ground_vertices[index].x = -0.0F;
            current->listed_ground_revision = 0;
        }
        scene.ground_points[index].x = -0.0F;
        compare();
        OA_CHECK(std::bit_cast<uint32_t>(scene.ground_points[index].x) == uint32_t{0x80000000});
        for (auto* current : {&scene, &pair.ordinary}) {
            current->ground_vertices[index].x = points[index].x;
            current->listed_ground_revision = 0;
        }
        restore();
        compare();
        signed_zero = true;
        break;
    }
    OA_CHECK(signed_zero);
    // Editing the same map object replaces its generation. Foundation
    // cuts and later uncut ground must each match the original query path.
    fixture.map.attributes[3].height = 12;
    publish(true);
    OA_CHECK(scene.ground_points_revision != revision);
    oa::Unit building{};
    building.flags = OA_UNIT_FLAG_BUILDING;
    building.footprint_x = building.footprint_z = 2;
    building.position = {64 * 65536, 8 * 65536, 64 * 65536};
    fixture.draws.models.resize(1);
    fixture.draws.models[0].model.unit = &building;
    fixture.draws.models[0].plan.linked.drawn = true;
    publish(true);
    OA_CHECK(scene.cut_source != 0);
    const auto cut = scene.ground_points_revision;
    building.position.x += cell_edge * 65536;
    publish(true);
    OA_CHECK(scene.ground_points_revision != cut);
    fixture.draws.models.clear();
    publish(false);
    in.clip_projection[3] += 1;
    publish(false);
    timers::reset(false);
}

/// Cold bounds workers preserve actual demand, material replay and exact index contents.
void ground_index_bounds_on_threads() {
    namespace timers = oa::app::bench_timers;
    timers::reset(true);
    GroundIndexThreadsFixture pair;
    auto& fixture = pair.fixture;
    auto& in = fixture.inputs;
    auto& sprite = fixture.draws.sprites[0];
    for (uint32_t frame = 0; frame < 3; ++frame)
        pair.build();
    OA_CHECK(fixture.scene.terrain_vertex_count >= 3 * 32768);
    OA_CHECK(fixture.scene.ground_kept && pair.ordinary.ground_kept);
    OA_CHECK(pair.four.threads() >= 2);
    const auto unused = [&] {
        pair.build();
        OA_CHECK(fixture.scene.ground_index_cache.attempts == 0);
        OA_CHECK(pair.ordinary.ground_index_cache.attempts == 0);
        OA_CHECK(fixture.scene.passes.ground_indices.builds == 0);
        OA_CHECK(fixture.scene.passes.ground_indices.diagnostics.size == 0);
    };
    sprite.surface_effect = true;
    sprite.world_position->y = -65536;
    unused();
    sprite.world_position->y = 0;
    sprite.terrain_decal = true;
    unused();
    sprite.terrain_decal = false;
    const auto* art = sprite.frame;
    sprite.frame = nullptr;
    unused();
    sprite.frame = art;
    in.sight.mapping = in.sight.line_of_sight = true;
    fixture.coverage[0] = fixture.mapped[0] = 0;
    unused();
    in.sight.mapping = in.sight.line_of_sight = false;
    fixture.coverage[0] = fixture.mapped[0] = viewer_bit;
    sprite.surface_effect = false;
    sprite.on_map = true;
    for (uint32_t frame = 0; frame < 3; ++frame)
        unused();
    // A malformed scenery material fails before its surface query. Frame
    // effect packing deliberately leaves this on-map sprite to its pass.
    sprite.surface_effect = true;
    pair.art.pixels.clear();
    in.pool = &pair.one;
    OA_CHECK(!live::build(in, pair.ordinary, fixture.error));
    const auto ordinary_error = fixture.error;
    in.pool = &pair.four;
    OA_CHECK(!live::build(in, fixture.scene, fixture.error));
    OA_CHECK(!ordinary_error.empty() && fixture.error == ordinary_error);
    OA_CHECK(fixture.scene.ground_index_cache.attempts == 0);
    OA_CHECK(pair.ordinary.ground_index_cache.attempts == 0);
    // A repaired new material must replay packing before its first query.
    pair.art.pixels.assign(64, ground_index);
    pair.build();
    OA_CHECK(fixture.scene.passes.ground_indices.builds == 1);
    OA_CHECK(fixture.scene.ground_index_cache.attempts == 1);
    pair.check_indices();
    pair.check_build_times();
    sprite.on_map = false;
    for (uint32_t frame = 0; frame < 2; ++frame) {
        fixture.scene.ground_index_cache.valid = false;
        pair.ordinary.ground_index_cache.valid = false;
        pair.build();
        OA_CHECK(fixture.scene.passes.ground_indices.builds == 1);
        OA_CHECK(fixture.scene.passes.ground_indices.diagnostics.size == 1);
        pair.check_indices();
        pair.check_build_times();
    }
    pair.build();
    OA_CHECK(fixture.scene.passes.ground_indices.hits == 1);
    OA_CHECK(fixture.scene.passes.ground_indices.diagnostics.size == 0);
    // A late eligible sprite crosses a card-band boundary. Reversing the
    // list changes drawing order without changing the resulting index.
    const auto surface = sprite;
    fixture.draws.sprites.assign(70, surface);
    for (auto& draw : fixture.draws.sprites)
        draw.surface_effect = false;
    fixture.draws.sprites[65].surface_effect = true;
    for (uint32_t order = 0; order < 2; ++order) {
        fixture.scene.ground_index_cache.valid = false;
        pair.ordinary.ground_index_cache.valid = false;
        pair.build();
        OA_CHECK(fixture.scene.passes.ground_indices.builds == 1);
        pair.check_indices();
        std::reverse(fixture.draws.sprites.begin(), fixture.draws.sprites.end());
    }
    fixture.draws.sprites.assign(1, surface);
    // These cards still request the index before their height/coverage
    // early exits, even when they cannot contribute visible ground lift.
    fixture.draws.sprites[0].world_position->y = 1000 * 65536;
    fixture.scene.ground_index_cache.valid = pair.ordinary.ground_index_cache.valid = false;
    pair.build();
    OA_CHECK(fixture.scene.passes.ground_indices.builds == 1);
    fixture.draws.sprites[0] = surface;
    std::fill(pair.art.coverage.begin(), pair.art.coverage.end(), 0);
    fixture.scene.ground_index_cache.valid = pair.ordinary.ground_index_cache.valid = false;
    pair.build();
    OA_CHECK(fixture.scene.passes.ground_indices.builds == 1);
    std::fill(pair.art.coverage.begin(), pair.art.coverage.end(), 1);
    pair.build();
    // Only one outer band owns the Scene, while the other reserves the
    // pool. Every nested bounds job must finish on its actual caller.
    fixture.scene.ground_index_cache.valid = pair.ordinary.ground_index_cache.valid = false;
    in.pool = &pair.one;
    OA_CHECK(live::build(in, pair.ordinary, fixture.error));
    in.pool = &pair.four;
    bool busy_built = false;
    oa::platform::job_pool::run_bands(&pair.four, 2, [&](uint32_t band) noexcept {
        if (band == 0)
            busy_built = live::build(in, fixture.scene, fixture.error);
    });
    OA_CHECK(busy_built && fixture.error.empty());
    OA_CHECK(same_frame(fixture.scene, pair.ordinary));
    OA_CHECK(fixture.scene.passes.ground_indices.builds == 1);
    pair.check_indices();
    pair.check_build_times();
    // A nonfinite point in a later bounds band leaves the bundle invalid
    // and listed. The actual sprite query must not retry that same failure.
    constexpr std::size_t broken_vertex = 3 * 16384 + 1;
    OA_CHECK(fixture.scene.ground_vertices.size() > broken_vertex);
    OA_CHECK(pair.ordinary.ground_vertices.size() > broken_vertex);
    if (fixture.scene.ground_vertices.size() > broken_vertex &&
        pair.ordinary.ground_vertices.size() > broken_vertex) {
        const auto x = fixture.scene.ground_vertices[broken_vertex].x;
        const auto other_x = pair.ordinary.ground_vertices[broken_vertex].x;
        const auto before = fixture.scene.ground_index_cache.attempts;
        const auto other_before = pair.ordinary.ground_index_cache.attempts;
        discard_ground_points(fixture.scene);
        discard_ground_points(pair.ordinary);
        fixture.scene.ground_vertices[broken_vertex].x = std::numeric_limits<float>::quiet_NaN();
        pair.ordinary.ground_vertices[broken_vertex].x = std::numeric_limits<float>::quiet_NaN();
        fixture.scene.ground_index_cache.valid = pair.ordinary.ground_index_cache.valid = false;
        in.pool = &pair.one;
        const bool ordinary_built = live::build(in, pair.ordinary, fixture.error);
        const auto ordinary_failure = fixture.error;
        in.pool = &pair.four;
        const bool parallel_built = live::build(in, fixture.scene, fixture.error);
        OA_CHECK(parallel_built == ordinary_built && fixture.error == ordinary_failure);
        OA_CHECK(!fixture.scene.ground_index_cache.valid);
        OA_CHECK(!pair.ordinary.ground_index_cache.valid);
        OA_CHECK(fixture.scene.ground_index_cache.attempts == before + 1);
        OA_CHECK(pair.ordinary.ground_index_cache.attempts == other_before + 1);
        OA_CHECK(fixture.scene.passes.ground_indices.builds == 1);
        const auto& records = fixture.scene.passes.ground_indices.diagnostics;
        OA_CHECK(records.size == 1);
        if (records.size == 1)
            OA_CHECK(!records.records[0].completed);
        fixture.scene.ground_vertices[broken_vertex].x = x;
        pair.ordinary.ground_vertices[broken_vertex].x = other_x;
        pair.build();
        pair.check_indices();
    }
    // A busy pool's actual caller may be a worker. Give that caller the
    // same nondefault environment as the reference and restore it afterward.
    std::fenv_t original{};
    if (std::fegetenv(&original) == 0) {
        if (std::fesetround(FE_UPWARD) == 0) {
            std::fenv_t requested{};
            if (std::fegetenv(&requested) == 0) {
                fixture.scene.ground_index_cache.valid = pair.ordinary.ground_index_cache.valid =
                    false;
                in.pool = &pair.one;
                OA_CHECK(live::build(in, pair.ordinary, fixture.error));
                const auto expected_control = pair.ordinary.ground_index_cache.key.float_control;
                OA_CHECK(std::fesetenv(&original) == 0);
                in.pool = &pair.four;
                bool built = false, retained = false, restored = false;
                oa::platform::job_pool::run_bands(&pair.four, 2, [&](uint32_t band) noexcept {
                    if (band != 0)
                        return;
                    std::fenv_t worker_before{};
                    if (std::fegetenv(&worker_before) != 0)
                        return;
                    if (std::fesetenv(&requested) == 0) {
                        built = live::build(in, fixture.scene, fixture.error);
                        retained = std::fegetround() == FE_UPWARD;
                    }
                    restored = std::fesetenv(&worker_before) == 0;
                });
                OA_CHECK(built && retained && restored);
                OA_CHECK(same_frame(fixture.scene, pair.ordinary));
                OA_CHECK(fixture.scene.ground_index_cache.key.float_control == expected_control);
                pair.check_indices();
                pair.check_build_times();
            }
        }
        OA_CHECK(std::fesetenv(&original) == 0);
    }
    // A null pool preserves the serial phase sum while producing the
    // same bounds, buckets, layout and picture as both constructor jobs.
    fixture.scene.ground_index_cache.valid = pair.ordinary.ground_index_cache.valid = false;
    in.pool = nullptr;
    OA_CHECK(live::build(in, pair.ordinary, fixture.error));
    OA_CHECK(fixture.error.empty());
    in.pool = &pair.four;
    OA_CHECK(live::build(in, fixture.scene, fixture.error));
    OA_CHECK(fixture.error.empty());
    OA_CHECK(same_frame(fixture.scene, pair.ordinary));
    pair.check_indices();
    pair.check_build_times();
    // A card parallel to world height queries the same index.
    in.view_direction = {0, 0, 1};
    pair.build();
    OA_CHECK(fixture.scene.passes.ground_indices.hits == 1);
    pair.check_indices();
    timers::reset(false);
}

/// Revision labels reuse indices only after ordered bounds, reach and query context match exactly.
void ground_index_bounds_revision_reuse() {
    namespace timers = oa::app::bench_timers;
    timers::reset(true);
    GroundIndexThreadsFixture pair;
    auto& fixture = pair.fixture;
    for (uint32_t frame = 0; frame < 3; ++frame)
        pair.build();
    fixture.draws.sprites[0].surface_effect = true;
    pair.build();
    pair.check_indices();
    OA_CHECK(fixture.scene.terrain_vertex_count >= 3 * 32768);
    auto& cache = fixture.scene.ground_index_cache;
    const auto revision_miss = [&] {
        OA_CHECK(cache.valid && cache.key.revision != 0);
        ++cache.key.revision;
    };
    const auto compare = [&](bool reused) {
        const auto before = cache.attempts;
        // The reference always constructs its index afresh, even when its
        // recomputed bounds happen to equal its old ones.
        pair.ordinary.ground_index_cache.valid = false;
        pair.build();
        pair.check_indices();
        OA_CHECK(cache.attempts == before + 1);
        const auto& work = fixture.scene.passes.ground_indices;
        const auto& records = work.diagnostics;
        OA_CHECK(work.builds == 1 && work.hits == 0);
        OA_CHECK(records.size == 1 && records.dropped == 0);
        if (records.size == 1) {
            const auto& record = records.records[0];
            OA_CHECK(record.completed && record.requested == cache.key);
            if (reused) {
                OA_CHECK(record.was_valid);
                OA_CHECK(
                    record.reasons == static_cast<uint32_t>(live::GroundIndexMiss::index_revision)
                );
                OA_CHECK(record.world_nanoseconds == 0);
                OA_CHECK(record.bounds_nanoseconds == record.total_nanoseconds);
            } else {
                OA_CHECK(record.world_nanoseconds != 0);
            }
        }
        const auto& full = pair.ordinary.passes.ground_indices.diagnostics;
        OA_CHECK(full.size == 1);
        if (full.size == 1)
            OA_CHECK(full.records[0].world_nanoseconds != 0);
    };
    for (uint32_t frame = 0; frame < 2; ++frame) {
        revision_miss();
        compare(true);
    }
    // Indices hold horizontal bounds, not copies of terrain heights.
    // Equal bounds must still query the current, raised triangles.
    const auto effect_first = fixture.scene.terrain_vertex_count;
    OA_CHECK(effect_first < fixture.scene.vertices.size());
    if (effect_first < fixture.scene.vertices.size()) {
        const auto old_height = fixture.scene.vertices[effect_first].height;
        for (auto* scene : {&fixture.scene, &pair.ordinary}) {
            discard_ground_points(*scene);
            for (auto& vertex : scene->ground_vertices)
                vertex.height += 4;
            scene->listed_ground_revision = 0;
        }
        revision_miss();
        compare(true);
        OA_CHECK(
            fixture.scene.vertices[fixture.scene.terrain_vertex_count].height > old_height + 3.9F
        );
    }
    // Moving an extreme vertex changes a bound while preserving the
    // triangle order. The repaired index must match a complete rebuild.
    for (const bool along_z : {false, true}) {
        const auto old = pair.ordinary.ground_index_memory.bounds[0];
        for (auto* scene : {&fixture.scene, &pair.ordinary}) {
            discard_ground_points(*scene);
            if (along_z)
                scene->ground_vertices[0].z -= 4 * cell_edge;
            else
                scene->ground_vertices[0].x -= 4 * cell_edge;
            scene->listed_ground_revision = 0;
        }
        revision_miss();
        compare(false);
        const auto now = pair.ordinary.ground_index_memory.bounds[0];
        OA_CHECK(std::memcmp(old.data(), now.data(), sizeof(old)) != 0);
    }
    const auto reject = [&](auto change) {
        revision_miss();
        change();
        compare(false);
    };
    reject([&] { cache.valid = false; });
    reject([&] { cache.key.revision = 0; });
    reject([&] { cache.key.vertices -= 3; });
    reject([&] { cache.key.float_control[0] ^= uint64_t{1}; });
    reject([&] { fixture.scene.ground_index_memory.bounds.pop_back(); });
    reject([&] {
        cache.layout.reach =
            std::nextafter(cache.layout.reach, std::numeric_limits<double>::infinity());
    });
    // Numerically equal signed zero still names different stored bounds.
    auto& bounds = fixture.scene.ground_index_memory.bounds;
    bool tested_zero = false;
    for (auto& bound : bounds) {
        for (auto& value : bound) {
            if (value != 0)
                continue;
            const auto original = std::bit_cast<uint32_t>(value);
            reject([&] { value = std::bit_cast<float>(original ^ uint32_t{0x80000000}); });
            tested_zero = true;
            break;
        }
        if (tested_zero)
            break;
    }
    OA_CHECK(tested_zero);
    // A turned view restores the same bounds: the index lies along world
    // x and z, whatever the cards' axes.
    fixture.inputs.view_direction = {-0.25F, 1, 0.5F};
    revision_miss();
    compare(true);
    pair.build();
    OA_CHECK(fixture.scene.passes.ground_indices.hits == 1);
    OA_CHECK(fixture.scene.passes.ground_indices.diagnostics.size == 0);
    // The last fixed-point value below this sea rounds onto its surface
    // in one environment and remains submerged in the other. Its actual
    // caller keeps that choice, including whether it queries the ground.
    std::fenv_t original{};
    if (std::fegetenv(&original) == 0) {
        fixture.inputs.sea_level = 512;
        fixture.draws.sprites[0].world_position->y = 512 * 65536 - 1;
        for (const auto rounding : {FE_TONEAREST, FE_DOWNWARD}) {
            if (std::fesetround(rounding) != 0)
                continue;
            std::fenv_t requested{};
            if (std::fegetenv(&requested) != 0)
                continue;
            cache.valid = pair.ordinary.ground_index_cache.valid = false;
            fixture.inputs.pool = &pair.one;
            OA_CHECK(live::build(fixture.inputs, pair.ordinary, fixture.error));
            fixture.inputs.pool = &pair.four;
            bool built = false, restored = false;
            oa::platform::job_pool::run_bands(&pair.four, 2, [&](uint32_t band) noexcept {
                if (band != 0)
                    return;
                std::fenv_t before{};
                if (std::fegetenv(&before) != 0)
                    return;
                if (std::fesetenv(&requested) == 0)
                    built = live::build(fixture.inputs, fixture.scene, fixture.error);
                restored = std::fesetenv(&before) == 0;
            });
            OA_CHECK(built && restored && fixture.error.empty());
            OA_CHECK(same_frame(fixture.scene, pair.ordinary));
            const uint64_t expected_builds = rounding == FE_TONEAREST ? 1 : 0;
            OA_CHECK(fixture.scene.passes.ground_indices.builds == expected_builds);
            OA_CHECK(pair.ordinary.passes.ground_indices.builds == expected_builds);
        }
        OA_CHECK(std::fesetenv(&original) == 0);
    }
    timers::reset(false);
}

/// Builds matching scene histories while the reference surveys afresh on every frame.
struct TerrainDemandPair {
    Fixture fixture{};
    live::Scene ordinary{};
    std::vector<uint16_t> coverage{};
    std::vector<uint16_t> mapped{};
    oa::Unit marker{};

    /// Prepares a wide view whose tiles require the full terrain survey.
    TerrainDemandPair() {
        constexpr uint32_t tiles = 80;
        constexpr uint32_t pixels = 512;
        constexpr int32_t center = static_cast<int32_t>(tiles) * tile_edge / 2;
        constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
        wide_terrain(fixture, tiles, tiles);
        coverage.assign(tiles * tiles, viewer_bit);
        mapped.assign(coverage.size(), viewer_bit);
        fixture.inputs.sight.coverage = coverage;
        fixture.inputs.sight.player_bits = mapped;
        fixture.inputs.sight.width = fixture.inputs.sight.height = tiles;
        fixture.inputs.sight.mapping = true;
        fixture.inputs.sight.line_of_sight = true;
        fixture.inputs.clip_width = fixture.inputs.clip_height = pixels;
        fixture.inputs.unit_marker_pixels = 5;
        fixture.inputs.owner_colors[0] = {255, 80, 20};
        OA_CHECK(
            oa::app::renderer_live_camera::projection(
                {}, {center, 0, center, pixels, pixels, 0.15F}, fixture.inputs.clip_projection
            )
        );
        marker.id = 17;
        marker.position = {center * fixed, 0, center * fixed};
        fixture.draws.unit_markers = {oa::app::unit_marker_draw(&marker, marker.position)};
    }

    /// Compares all emitted geometry, texels, picking ranges and upload rectangles.
    std::size_t build() {
        ordinary.terrain_demand_cache = {};
        std::string ordinary_error;
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(live::build(fixture.inputs, ordinary, ordinary_error));
        OA_CHECK(fixture.error.empty() && ordinary_error.empty());
        OA_CHECK(same_frame(fixture.scene, ordinary));
        OA_CHECK(
            std::equal(
                fixture.scene.atlas_update.regions.begin(),
                fixture.scene.atlas_update.regions.end(),
                ordinary.atlas_update.regions.begin(),
                ordinary.atlas_update.regions.end(),
                [](const auto& a, const auto& b) {
                    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
                }
            )
        );
        OA_CHECK(ordinary.terrain_demand_hits == 0);
        OA_CHECK(
            fixture.scene.terrain_demand_cache.storage_bytes() <=
            live::TerrainDemandCache::storage_limit
        );
        return fixture.scene.terrain_demand_hits;
    }
};

/// Repeated surveys reuse only exact source bytes, including edits to the same map.
void terrain_demand_exact_sources() {
    TerrainDemandPair pair;
    auto& fixture = pair.fixture;
    OA_CHECK(pair.build() == 0);
    OA_CHECK(fixture.scene.terrain_demand_cache.valid);
    OA_CHECK(!fixture.scene.terrain_demand_cache.demand.empty());
    OA_CHECK(fixture.scene.unit_ranges.size() == 1);
    OA_CHECK(pair.build() == 1);

    const auto height_cell = fixture.map.attribute_width * 80 + 80;
    fixture.map.attributes[height_cell].height = 28;
    OA_CHECK(pair.build() == 0);
    fixture.map.attributes[height_cell].height = 0;
    OA_CHECK(pair.build() == 0);
    const auto tile = fixture.map.tile_width * 40 + 40;
    fixture.map.tile_indices[tile] = static_cast<uint16_t>(tile + 1);
    OA_CHECK(pair.build() == 0);
    fixture.map.tile_indices[tile] = static_cast<uint16_t>(tile);
    OA_CHECK(pair.build() == 0);

    fixture.inputs.clip_projection[8] += 0.125F;
    OA_CHECK(pair.build() == 0);
    fixture.inputs.left = cell_edge;
    fixture.inputs.right -= cell_edge + 1;
    OA_CHECK(pair.build() == 0);

    // The memo owns its source bytes; a replacement map does not borrow the old map's buffers.
    {
        auto replacement = fixture.map;
        fixture.inputs.map = &replacement;
        OA_CHECK(pair.build() == 0);
        replacement.attributes[height_cell].height = 31;
        OA_CHECK(pair.build() == 0);
    }
    fixture.inputs.map = &fixture.map;
    OA_CHECK(pair.build() == 0);
    fixture.scene = {};
    pair.ordinary = {};
    OA_CHECK(pair.build() == 0);
    OA_CHECK(pair.build() == 1);
}

/// Only a change between black and known fog changes the survey's tile keys.
void terrain_demand_fog_sources() {
    TerrainDemandPair pair;
    auto& fixture = pair.fixture;
    // The marker's tile is black all over only when none beside it is known.
    const auto map_about = [&](uint16_t players) {
        for (uint32_t row = 39; row <= 41; ++row)
            for (uint32_t column = 39; column <= 41; ++column)
                pair.mapped[fixture.map.tile_width * row + column] = players;
    };
    OA_CHECK(pair.build() == 0);
    OA_CHECK(pair.build() == 1);
    std::fill(pair.coverage.begin(), pair.coverage.end(), 0);
    OA_CHECK(pair.build() == 1);
    OA_CHECK(fixture.scene.unit_ranges.size() == 1);
    if (!fixture.scene.unit_ranges.empty())
        OA_CHECK(fixture.scene.vertices[fixture.scene.unit_ranges[0].first_vertex].brightness < 1);
    std::fill(pair.coverage.begin(), pair.coverage.end(), viewer_bit);
    OA_CHECK(pair.build() == 1);

    map_about(0);
    OA_CHECK(pair.build() == 0);
    OA_CHECK(fixture.scene.unit_ranges.empty());
    OA_CHECK(pair.build() == 1);
    constexpr uint16_t ally_bit = 2;
    map_about(ally_bit);
    OA_CHECK(pair.build() == 1);
    fixture.inputs.sight.shared_bits = ally_bit;
    fixture.inputs.sight.mapped_bits = viewer_bit | ally_bit;
    OA_CHECK(pair.build() == 0);
    OA_CHECK(fixture.scene.unit_ranges.size() == 1);
    OA_CHECK(pair.build() == 1);
    map_about(viewer_bit);
    fixture.inputs.sight.shared_bits = 0;
    fixture.inputs.sight.mapped_bits = viewer_bit;
    OA_CHECK(pair.build() == 1);

    --fixture.inputs.sight.width;
    OA_CHECK(pair.build() == 0);
    ++fixture.inputs.sight.width;
    OA_CHECK(pair.build() == 0);
    map_about(0);
    OA_CHECK(pair.build() == 0);
    fixture.inputs.sight.mapping = false;
    OA_CHECK(pair.build() == 0);
    fixture.inputs.sight.mapping = true;
    OA_CHECK(pair.build() == 0);
}

/// Palette, art, water and screen-only camera changes still build their current frame.
void terrain_demand_other_frame_inputs() {
    TerrainDemandPair pair;
    auto& fixture = pair.fixture;
    OA_CHECK(pair.build() == 0);
    OA_CHECK(pair.build() == 1);
    fixture.palette[wide_first_colour * oa::palette_entry_bytes] = 99;
    OA_CHECK(pair.build() == 1);
    fixture.map.tile_palette_indices[0] = alternate_index;
    OA_CHECK(pair.build() == 1);
    fixture.inputs.sea_level = 6;
    fixture.inputs.water.seconds = 3;
    OA_CHECK(pair.build() == 1);
    fixture.inputs.water.seconds = 5;
    OA_CHECK(pair.build() == 1);

    fixture.inputs.tiles_hold_while_moving = true;
    fixture.inputs.clip_projection[3] += 5;
    OA_CHECK(pair.build() == 1);
    // The last held frame and the settled frame use the same exact source survey.
    fixture.scene.camera_settling_frames = pair.ordinary.camera_settling_frames = 1;
    OA_CHECK(pair.build() == 1);
    OA_CHECK(fixture.scene.camera_settling_frames == 0);
    OA_CHECK(pair.build() == 1);
}

/// A different rounding mode cannot reuse a survey completed under the old mode.
void terrain_demand_rounding_control() {
    const int saved = std::fegetround();
    OA_CHECK(saved != -1);
    if (saved == -1)
        return;

    struct RestoreRounding {
        int mode{};

        ~RestoreRounding() { std::fesetround(mode); }
    } restore{saved};

    const bool nearest = std::fesetround(FE_TONEAREST) == 0;
    OA_CHECK(nearest);
    if (!nearest)
        return;
    TerrainDemandPair pair;
    OA_CHECK(pair.build() == 0);
    const bool upward = std::fesetround(FE_UPWARD) == 0;
    OA_CHECK(upward);
    if (!upward)
        return;
    OA_CHECK(pair.build() == 0);
    OA_CHECK(pair.build() == 1);
    OA_CHECK(std::fesetround(FE_TONEAREST) == 0);
    OA_CHECK(pair.build() == 0);
}

/// Fast empty surveys and atlas-room changes retain the ordinary planning decisions.
void terrain_demand_room_and_empty_views() {
    TerrainDemandPair pair;
    auto& fixture = pair.fixture;
    const auto whole_right = fixture.inputs.right;
    const auto whole_bottom = fixture.inputs.bottom;
    fixture.inputs.right = fixture.inputs.bottom = 40 * tile_edge;
    OA_CHECK(pair.build() == 0);
    OA_CHECK(!fixture.scene.terrain_demand_cache.valid);
    // Full squares no longer fit in the room left by the other materials.
    constexpr uint64_t material_area = 8U * 1024U * 1024U;
    fixture.scene.material_area = pair.ordinary.material_area = material_area;
    OA_CHECK(pair.build() == 0);
    OA_CHECK(fixture.scene.terrain_demand_cache.valid);
    fixture.scene.material_area = pair.ordinary.material_area = 0;
    OA_CHECK(pair.build() == 0);
    fixture.scene.material_area = pair.ordinary.material_area = material_area;
    OA_CHECK(pair.build() == 1);
    fixture.scene.material_area = pair.ordinary.material_area = 0;
    fixture.inputs.right = whole_right;
    fixture.inputs.bottom = whole_bottom;
    OA_CHECK(pair.build() == 0);
    OA_CHECK(pair.build() == 1);
    fixture.inputs.left = fixture.inputs.right;
    OA_CHECK(pair.build() == 0);
    fixture.inputs.left = 0;
    OA_CHECK(pair.build() == 1);
}

/// A declared tile grid beyond the memo's fixed storage keeps the ordinary survey path.
void terrain_demand_storage_fallback() {
    TerrainDemandPair pair;
    auto& map = pair.fixture.map;
    constexpr uint32_t declared_tiles = 1020;
    map.tile_width = map.tile_height = declared_tiles;
    map.tile_count = 1;
    map.tile_indices.assign(static_cast<std::size_t>(declared_tiles) * declared_tiles, 0);
    map.tile_palette_indices.assign(tile_edge * tile_edge, ground_index);
    OA_CHECK(pair.build() == 0);
    OA_CHECK(!pair.fixture.scene.terrain_demand_cache.valid);
    OA_CHECK(pair.build() == 0);
    OA_CHECK(!pair.fixture.scene.terrain_demand_cache.valid);
}

/// A battle's passes build the same frames on any number of drawing threads
/// as on none, frame after frame: the same vertices in the same order, unit
/// ranges, counts and atlas. Each frame brings new materials to the cards
/// on the ground, the models, the standing cards and the particles, which
/// stop those passes for the thread building the frame to finish; units
/// cast shadows, a few too tall for the rows kept for them, aircraft soft
/// ones; structures level the ground under cards and shadows, and an
/// explosion near the ground stands clear of the levelled ground.
void passes_on_threads() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    constexpr std::size_t unit_count = 72;
    constexpr std::size_t colour_count = 12;
    constexpr int32_t frames = 8;
    Fixture battle;
    auto& map = battle.map;
    map.attribute_width = map.attribute_height = 16;
    map.tile_width = map.tile_height = 8;
    map.tile_indices.assign(64, 0);
    map.attributes.resize(256);
    for (std::size_t i = 0; i < map.attributes.size(); ++i)
        map.attributes[i].height = static_cast<uint8_t>((i * 7 % 13) * 3);
    battle.inputs.right = battle.inputs.bottom = 256;
    battle.inputs.sight.mapping = battle.inputs.sight.line_of_sight = false;
    battle.inputs.graphics_flags = drawing::graphics_shadows | drawing::graphics_vehicle_shadows;
    // Every unit is one triangle, in a colour of its own each frame.
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    source->objects[0].vertices = {{0, 0, 0}, {4 * fixed, 0, 0}, {0, 4 * fixed, 0}};
    source->objects[0].primitives.resize(1);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2};
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    std::array<drawing::PreparedModel, colour_count> colours{};
    for (std::size_t colour = 0; colour < colours.size(); ++colour) {
        colours[colour].objects.resize(1);
        colours[colour].objects[0].primitives.resize(1);
        colours[colour].objects[0].primitives[0].flags = drawing::primitive_colored;
        colours[colour].objects[0].primitives[0].color = static_cast<uint8_t>(100 + colour);
    }
    // Pictures of several sizes, the last two taller than the rows kept.
    std::array<drawing::ModelState, 6> pictures{};
    for (std::size_t picture = 0; picture < pictures.size(); ++picture) {
        auto& image = pictures[picture].image;
        image = oa::present::create_sprite(
            static_cast<uint16_t>(6 + 3 * picture), static_cast<uint16_t>(5 + 4 * picture)
        );
        image.sprite.key = 1;
        for (std::size_t pixel = 0; pixel < image.pixels.size(); ++pixel)
            image.pixels[pixel] = (pixel + picture) % 5 == 0 ? 1 : 0;
    }
    std::array<oa::UnitDef, 3> definitions{};
    definitions[1].flags = OA_UNIT_DEF_FLAG_CAN_FLY;
    std::vector<oa::Unit> units(unit_count);
    battle.draws.models.resize(unit_count);
    for (std::size_t index = 0; index < unit_count; ++index) {
        auto& unit = units[index];
        unit.id = static_cast<uint16_t>(index + 1);
        unit.position = {
            static_cast<int32_t>(8 + index * 37 % 236) * fixed,
            0,
            static_cast<int32_t>(12 + index * 53 % 232) * fixed
        };
        auto& draw = battle.draws.models[index];
        draw.model.unit = &unit;
        draw.model.instance = &instance;
        draw.model.state = &pictures[index % pictures.size()];
        draw.model.def = &definitions[0];
        draw.plan.linked.drawn = true;
        draw.plan.model.from_image = true;
        if (index % 9 == 4) {
            // A structure, levelling the ground.
            unit.flags = OA_UNIT_FLAG_BUILDING;
            unit.footprint_x = unit.footprint_z = 2;
            unit.position.y = 20 * fixed;
        } else if (index % 11 == 5) {
            // An aircraft, its shadow soft on the ground far below.
            draw.model.def = &definitions[1];
            unit.position.y = 120 * fixed;
        } else if (index % 13 == 6) {
            unit.state_flags = OA_UNIT_STATE_CLOAKED;
        }
    }
    // Cards: on the ground, a feature's shadow, standing effects, and
    // explosions near the ground.
    std::array<oa::formats::gaf::RenderedFrame, 8> cards{};
    for (std::size_t card = 0; card < cards.size(); ++card) {
        auto& frame = cards[card];
        frame.width = static_cast<uint16_t>(6 + card * 2);
        frame.height = static_cast<uint16_t>(4 + card * 3);
        frame.origin_x = frame.width / 2;
        frame.origin_y = frame.height / 2;
        const auto count = static_cast<std::size_t>(frame.width) * frame.height;
        frame.pixels.assign(count, static_cast<uint8_t>(ground_index + card % 2));
        frame.coverage.assign(count, 1);
    }
    // Enough cards for several bands of each card pass (64 cards a band),
    // the bands of the cards standing up sharing their ground's indices.
    for (int32_t card = 0; card < 200; ++card) {
        oa::app::SpriteDraw sprite{};
        sprite.frame = &cards[static_cast<std::size_t>(card) % cards.size()];
        sprite.place = {16 + card * 29 % 224, 16 + card * 41 % 224};
        switch (card % 4) {
        case 0:
            sprite.terrain_decal = true;
            sprite.on_map = true;
            break;
        case 1:
            sprite.shadow = true;
            sprite.terrain_decal = true;
            break;
        case 2:
            sprite.world_position = oa::present::scene::FixedPoint{
                sprite.place.x * fixed, 30 * fixed, sprite.place.y * fixed
            };
            break;
        default:
            sprite.world_position = oa::present::scene::FixedPoint{
                sprite.place.x * fixed, 2 * fixed, sprite.place.y * fixed
            };
            sprite.surface_effect = true;
            break;
        }
        battle.draws.sprites.push_back(sprite);
    }
    oa::app::ProjectileDraw shot{};
    shot.body = oa::app::object_part(source->objects[0], colours[0].objects[0], {});
    shot.position = {120 * fixed, 30 * fixed, 120 * fixed};
    oa::app::add_projectile(battle.draws, shot, {{}, &colours[0].objects[0]});
    // The scenes: none, two, three and eight drawing threads.
    std::array<std::unique_ptr<oa::platform::job_pool::Pool>, 4> pools{};
    pools[1] = std::make_unique<oa::platform::job_pool::Pool>(2);
    pools[2] = std::make_unique<oa::platform::job_pool::Pool>(3);
    pools[3] = std::make_unique<oa::platform::job_pool::Pool>(8);
    std::array<live::Scene, 4> scenes{};
    for (auto& scene : scenes) {
        scene.texture_width = scene.texture_height = 4096;
        scene.frame_rows = 16;
    }
    for (int32_t frame = 0; frame < frames; ++frame) {
        // New colours, new pictures, new cards and new particles.
        for (std::size_t index = 0; index < unit_count; ++index) {
            battle.draws.models[index].model.prepared =
                &colours[(index + static_cast<std::size_t>(frame)) % colours.size()];
            units[index].position.x += fixed / 2;
        }
        pictures[static_cast<std::size_t>(frame) % pictures.size()].image.pixels[1] ^= 1;
        cards[static_cast<std::size_t>(frame) % cards.size()].pixels[0] =
            static_cast<uint8_t>(frame + 3);
        if (frame == 5)
            units[4].position.x += 8 * fixed;
        battle.draws.spatial_particles.clear();
        for (int32_t particle = 0; particle < 30; ++particle)
            battle.draws.spatial_particles.push_back(
                {{(20 + particle * 7) * fixed, 10 * fixed, (30 + particle * 5) * fixed},
                 {static_cast<uint8_t>(frame * 20 + particle), 90, 40},
                 particle % 3 == 0}
            );
        for (std::size_t scene = 0; scene < scenes.size(); ++scene) {
            battle.inputs.pool = pools[scene].get();
            OA_CHECK(live::build(battle.inputs, scenes[scene], battle.error));
        }
        const auto& alone = scenes[0];
        OA_CHECK(alone.shadow_count > 0);
        OA_CHECK(alone.model_count > unit_count / 2);
        OA_CHECK(alone.sprite_count > 0);
        OA_CHECK(alone.particle_count == 30);
        OA_CHECK(!alone.translucent_vertices.empty());
        OA_CHECK(!alone.unit_ranges.empty());
        OA_CHECK(!alone.frame.aircraft_shadows.empty());
        for (std::size_t scene = 1; scene < scenes.size(); ++scene)
            OA_CHECK(same_frame(alone, scenes[scene]));
    }
    // A shadow too tall for the rows kept went with the other materials,
    // and the rows grew for it.
    OA_CHECK(scenes[0].frame_rows > 16);
}

/// A camera panning steadily takes the ground drawn ahead of it on the
/// drawing threads before the kept ground's margin runs out, rather than
/// drawing it again in the frame that passes the margin: every frame's
/// ground holds the picture's own, the frames are the same on any number of
/// threads as on none, and fewer frames change the ground than the margin
/// alone would. Panning slower, so that the kept ground's margin outlasts
/// the frames the ground ahead takes to be drawn, packed, cut and sent, the
/// ground taken was sent to the card whole in the frames before, slice
/// after slice, the very vertices the frame that takes it begins with.
void ground_drawn_ahead_on_threads() {
    constexpr uint32_t across = 15;
    constexpr uint32_t picture_width = 200;
    constexpr uint32_t picture_height = 150;
    constexpr float pan_a_frame = 4;
    constexpr int frames = 40;
    constexpr float slow_pan_a_frame = 1;
    constexpr int slow_frames = 40;
    constexpr std::array<float, 12> projection{2, 0, -2, 0, 1, -1, 1, 0, 0, 1, 0, 0};
    const auto make = [&](Fixture& fixture, float pan) {
        auto& map = fixture.map;
        map.tile_width = map.tile_height = across;
        map.attribute_width = map.attribute_height = across * 2;
        map.tile_count = 3;
        map.tile_indices.resize(static_cast<std::size_t>(across) * across);
        for (std::size_t tile = 0; tile < map.tile_indices.size(); ++tile)
            map.tile_indices[tile] = static_cast<uint16_t>(tile % 3);
        map.tile_palette_indices.resize(3 * tile_edge * tile_edge);
        for (std::size_t pixel = 0; pixel < map.tile_palette_indices.size(); ++pixel)
            map.tile_palette_indices[pixel] = static_cast<uint8_t>(pixel * 7 / tile_edge % 5);
        map.attributes.assign(
            static_cast<std::size_t>(map.attribute_width) * map.attribute_height, {}
        );
        for (uint32_t row = 0; row < map.attribute_height; ++row)
            for (uint32_t column = 0; column < map.attribute_width; ++column)
                map.attributes[static_cast<std::size_t>(row) * map.attribute_width + column]
                    .height = static_cast<uint8_t>((column * 3 + row * 5) % 40);
        fixture.inputs.sight.mapping = false;
        fixture.inputs.sight.line_of_sight = false;
        fixture.inputs.right = static_cast<int32_t>(across) * tile_edge;
        fixture.inputs.bottom = static_cast<int32_t>(across) * tile_edge;
        fixture.inputs.clip_projection = projection;
        fixture.inputs.clip_projection[3] = pan;
        fixture.inputs.clip_width = picture_width;
        fixture.inputs.clip_height = picture_height;
        fixture.inputs.tiles_hold_while_moving = true;
    };
    using Corners = std::array<float, 9>;
    const auto triangles = [](const live::Scene& scene) {
        std::vector<Corners> result;
        const auto& ground = scene.ground_kept ? scene.ground_vertices : scene.vertices;
        const std::size_t count = scene.ground_kept ? ground.size() : scene.terrain_vertex_count;
        for (std::size_t first = 0; first + 2 < count; first += 3) {
            Corners corners{};
            for (std::size_t corner = 0; corner < 3; ++corner) {
                const auto& vertex = ground[first + corner];
                corners[corner * 3] = vertex.x;
                corners[corner * 3 + 1] = vertex.height;
                corners[corner * 3 + 2] = vertex.z;
            }
            result.push_back(corners);
        }
        std::sort(result.begin(), result.end());
        return result;
    };
    // The triangles a new scene draws for the picture panned so far.
    const auto pictured = [&](float pan) {
        Fixture fresh;
        make(fresh, pan);
        OA_CHECK(live::build(fresh.inputs, fresh.scene, fresh.error));
        return triangles(fresh.scene);
    };
    Fixture moving;
    make(moving, 0);
    std::vector<std::unique_ptr<oa::platform::job_pool::Pool>> pools;
    pools.push_back(nullptr);
    for (const uint32_t threads : {2U, 3U, 8U})
        pools.push_back(std::make_unique<oa::platform::job_pool::Pool>(threads));
    std::vector<live::Scene> scenes(pools.size());
    const auto build_all = [&] {
        for (std::size_t scene = 0; scene < scenes.size(); ++scene) {
            moving.inputs.pool = pools[scene].get();
            OA_CHECK(live::build(moving.inputs, scenes[scene], moving.error));
            check_ground_points(scenes[scene]);
        }
        for (std::size_t scene = 1; scene < scenes.size(); ++scene)
            OA_CHECK(same_frame(scenes[0], scenes[scene]));
    };
    build_all();
    build_all();
    uint64_t revision = scenes[0].ground_revision;
    int changes = 0;
    int taken_ahead = 0;
    int taken_sent = 0;
    bool drawn_ahead = false;
    // The next kept ground as the card would have it, slice after slice.
    std::vector<oa::app::renderer_live_gpu::Vertex> sent;
    uint64_t sent_revision = 0;
    float pan = 0;
    for (int frame = 1; frame <= frames + slow_frames; ++frame) {
        pan += frame <= frames ? pan_a_frame : slow_pan_a_frame;
        moving.inputs.clip_projection[3] = pan;
        const bool ahead_done =
            scenes[0].ground_ahead.active &&
            scenes[0].ground_ahead.bands_drawn == scenes[0].ground_ahead.bands.size();
        build_all();
        const auto& scene = scenes[0];
        drawn_ahead = drawn_ahead || scene.ground_ahead.active;
        if (scene.ground_revision != revision) {
            changes += frame <= frames ? 1 : 0;
            taken_ahead += ahead_done ? 1 : 0;
            revision = scene.ground_revision;
            const auto& card = scene.card_ground;
            if (card.revision == sent_revision && sent.size() == card.vertex_count &&
                card.vertex_count <= scene.vertices.size()) {
                OA_CHECK(
                    std::memcmp(
                        sent.data(), scene.vertices.data(), sent.size() * sizeof(sent[0])
                    ) == 0
                );
                ++taken_sent;
            }
        }
        const auto& card = scene.card_ground;
        if (card.next_revision != 0) {
            if (card.next_first == 0 || card.next_revision != sent_revision) {
                sent.clear();
                sent_revision = card.next_revision;
            }
            OA_CHECK(card.next_first == sent.size());
            sent.insert(
                sent.end(),
                card.next.begin() + static_cast<std::ptrdiff_t>(card.next_first),
                card.next.begin() + static_cast<std::ptrdiff_t>(card.next_first + card.next_count)
            );
        }
        // The ground drawn, ahead or not, holds the picture's own.
        const auto drawn = triangles(scene);
        const auto own = pictured(pan);
        OA_CHECK(std::includes(drawn.begin(), drawn.end(), own.begin(), own.end()));
    }
    // The margin is a tenth of the picture's width, 20 pixels: drawn again
    // each time the picture moves past it, the ground would change every
    // five frames.
    OA_CHECK(drawn_ahead);
    OA_CHECK(taken_ahead > 0);
    OA_CHECK(taken_sent > 0);
    OA_CHECK(changes < frames / 5);
    // Standing still, the camera settles, and the ground is the picture's
    // own on every number of threads.
    for (int frame = 0; frame < 11; ++frame)
        build_all();
    OA_CHECK(!scenes[0].ground_ahead.active);
    OA_CHECK(triangles(scenes[0]) == pictured(pan));
}

/// A camera that moves on over ground it has not shown, then comes back,
/// shows the tiles it showed at the detail it showed them while the atlas
/// has room: only the ground coming into view takes the moving camera's
/// smaller squares, so every triangle of the picture it left is drawn
/// again from the same square, byte for byte.
void moving_camera_comes_back_to_its_picture() {
    constexpr uint32_t across = 24;
    constexpr uint32_t picture_width = 200;
    constexpr uint32_t picture_height = 150;
    constexpr std::array<float, 12> projection{2, 0, -2, 0, 1, -1, 1, 0, 0, 1, 0, 0};
    Fixture fixture;
    auto& map = fixture.map;
    map.tile_width = map.tile_height = across;
    map.attribute_width = map.attribute_height = across * 2;
    // Every tile its own, so that each step brings new tiles to pack.
    map.tile_count = across * across;
    map.tile_indices.resize(static_cast<std::size_t>(across) * across);
    for (std::size_t tile = 0; tile < map.tile_indices.size(); ++tile)
        map.tile_indices[tile] = static_cast<uint16_t>(tile);
    map.tile_palette_indices.resize(map.tile_indices.size() * tile_edge * tile_edge);
    for (std::size_t pixel = 0; pixel < map.tile_palette_indices.size(); ++pixel)
        map.tile_palette_indices[pixel] =
            static_cast<uint8_t>((pixel / (tile_edge * tile_edge) + pixel % 7) % 5);
    map.attributes.assign(static_cast<std::size_t>(map.attribute_width) * map.attribute_height, {});
    for (uint32_t row = 0; row < map.attribute_height; ++row)
        for (uint32_t column = 0; column < map.attribute_width; ++column)
            map.attributes[static_cast<std::size_t>(row) * map.attribute_width + column].height =
                static_cast<uint8_t>((column * 3 + row * 5) % 40);
    auto& inputs = fixture.inputs;
    inputs.sight.mapping = false;
    inputs.sight.line_of_sight = false;
    inputs.right = static_cast<int32_t>(across) * tile_edge;
    inputs.bottom = static_cast<int32_t>(across) * tile_edge;
    inputs.clip_projection = projection;
    inputs.clip_width = picture_width;
    inputs.clip_height = picture_height;
    inputs.tiles_hold_while_moving = true;
    using Corners = std::array<float, 9>;
    using Triangle = std::array<oa::app::renderer_live_gpu::Vertex, 3>;
    // The ground's triangles by their corners.
    const auto ground = [](const live::Scene& scene) {
        std::vector<std::pair<Corners, Triangle>> result;
        const auto& vertices = scene.ground_kept ? scene.ground_vertices : scene.vertices;
        const std::size_t count = scene.ground_kept ? vertices.size() : scene.terrain_vertex_count;
        for (std::size_t first = 0; first + 2 < count; first += 3) {
            Corners corners{};
            Triangle triangle{};
            for (std::size_t corner = 0; corner < 3; ++corner) {
                triangle[corner] = vertices[first + corner];
                corners[corner * 3] = triangle[corner].x;
                corners[corner * 3 + 1] = triangle[corner].height;
                corners[corner * 3 + 2] = triangle[corner].z;
            }
            result.emplace_back(corners, triangle);
        }
        std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
            return a.first < b.first;
        });
        return result;
    };
    const auto build = [&](float pan) {
        inputs.clip_projection[3] = pan;
        OA_CHECK(live::build(inputs, fixture.scene, fixture.error));
    };
    build(0);
    build(0);
    const auto still = ground(fixture.scene);
    const std::size_t tiles_shown = fixture.scene.terrain_materials.size();
    // Six steps along, bringing new tiles into view, and straight back.
    for (int step = 1; step <= 6; ++step)
        build(-6.0F * static_cast<float>(step));
    OA_CHECK(fixture.scene.terrain_materials.size() > tiles_shown);
    build(0);
    const auto back = ground(fixture.scene);
    std::size_t found = 0;
    std::size_t same = 0;
    for (const auto& [corners, triangle] : still) {
        const auto match = std::lower_bound(
            back.begin(), back.end(), corners, [](const auto& entry, const Corners& wanted) {
                return entry.first < wanted;
            }
        );
        if (match == back.end() || match->first != corners)
            continue;
        ++found;
        same += std::memcmp(match->second.data(), triangle.data(), sizeof(Triangle)) == 0 ? 1 : 0;
    }
    OA_CHECK(found == still.size());
    OA_CHECK(same == found);
}

/// The vertices a frame with models on the card draws: its own, with each
/// card draw's triangles where it is drawn among them, as the card gives
/// them to the fragment stage; and each vertex's unit, by the scene's
/// ranges and the card draws.
struct CardFrame {
    std::vector<oa::app::renderer_live_gpu::Vertex> vertices{};
    std::vector<uint16_t> units{};
};

/// Returns the frame a scene with models on the card draws (CardFrame).
/// A card draw's triangle corners as indices name them: a listed draw's
/// from its type, every face of the pieces it draws; another's, its indices.
std::vector<uint32_t> unit_corners(
    const live::CardTypes& types, const live::ModelCards& cards, const live::CardUnit& drawn
) {
    std::vector<uint32_t> corners;
    if (drawn.listed)
        live::card_unit_corners(types, cards, drawn, corners);
    else {
        const auto indices =
            std::span<const uint32_t>(cards.indices).subspan(drawn.first_index, drawn.index_count);
        corners.assign(indices.begin(), indices.end());
    }
    return corners;
}

/// The triangle corners a card draw draws, as indices name them: a listed
/// draw's from its type, less, given a view, the polygons whose corners face
/// away from it as the vertices' back-face test finds them, which the card
/// culls; another draw's, its indices.
std::vector<uint32_t> drawn_corners(
    const live::Scene& scene,
    const live::CardUnit& drawn,
    const std::array<float, 3>* view = nullptr
) {
    auto corners = unit_corners(scene.card_types, scene.cards, drawn);
    if (!drawn.listed || view == nullptr || *view == std::array<float, 3>{})
        return corners;
    std::unordered_map<uint32_t, uint32_t> polygon_corners;
    for (const auto& polygon : scene.card_types.types[drawn.type].polygons)
        polygon_corners[polygon.record] = polygon.corners;
    std::vector<uint32_t> facing;
    for (std::size_t first = 0; first < corners.size();) {
        // A fan's corners: its first triangle's, then each later one's third.
        const uint32_t count = polygon_corners.at(corners[first]);
        const std::size_t span = std::size_t{count - 2} * 3;
        std::vector<live::CardCorner> polygon;
        for (std::size_t corner = 0; corner < count; ++corner)
            polygon.push_back(
                live::card_corner(
                    scene.card_types,
                    scene.cards,
                    drawn,
                    corners[first + (corner < 3 ? corner : (corner - 2) * 3 + 2)]
                )
            );
        std::array<float, 3> normal{};
        for (std::size_t index = 0; index < polygon.size(); ++index) {
            const auto& a = polygon[index];
            const auto& b = polygon[(index + 1) % polygon.size()];
            normal[0] += (a.height - b.height) * (a.z + b.z);
            normal[1] += (a.z - b.z) * (a.x + b.x);
            normal[2] += (a.x - b.x) * (a.height + b.height);
        }
        if (!(normal[0] * (*view)[0] + normal[1] * (*view)[1] + normal[2] * (*view)[2] >= 0))
            facing.insert(
                facing.end(),
                corners.begin() + static_cast<std::ptrdiff_t>(first),
                corners.begin() + static_cast<std::ptrdiff_t>(first + span)
            );
        first += span;
    }
    return facing;
}

CardFrame card_frame(const live::Scene& scene, const std::array<float, 3>* view = nullptr) {
    std::vector<uint16_t> units(scene.vertices.size(), 0);
    for (const auto& range : scene.unit_ranges)
        std::fill_n(
            units.begin() + static_cast<std::ptrdiff_t>(range.first_vertex),
            range.vertex_count,
            range.unit_id
        );
    CardFrame frame;
    std::size_t next = 0;
    const auto take_to = [&](std::size_t end) {
        for (; next < end; ++next) {
            frame.vertices.push_back(scene.vertices[next]);
            frame.units.push_back(units[next]);
        }
    };
    for (const auto& drawn : scene.cards.units) {
        take_to(drawn.vertex);
        for (const uint32_t index : drawn_corners(scene, drawn, view)) {
            frame.vertices.push_back(
                live::card_vertex(scene.card_types, scene.cards, drawn, index)
            );
            frame.units.push_back(drawn.unit_id);
        }
    }
    take_to(scene.vertices.size());
    return frame;
}

/// Whether a scene with models on the card draws what one without them
/// draws (same_frame): the same vertices, unit by unit, once its card
/// draws are in their places, and the same atlas; and whether each card
/// draw's bounds are its corners' through the frame's camera.
bool same_on_card(
    const live::Scene& on_card, const live::Scene& vertices, const live::TestInputs& in
) {
    const auto frame = card_frame(on_card, &in.view_direction);
    std::vector<uint16_t> units(vertices.vertices.size(), 0);
    for (const auto& range : vertices.unit_ranges)
        std::fill_n(
            units.begin() + static_cast<std::ptrdiff_t>(range.first_vertex),
            range.vertex_count,
            range.unit_id
        );
    bool bounds = true;
    const auto& m = in.clip_projection;
    for (const auto& drawn : on_card.cards.units) {
        float left = std::numeric_limits<float>::infinity();
        float top = left;
        float right = -left;
        float bottom = -left;
        for (const uint32_t index : drawn_corners(on_card, drawn, &in.view_direction)) {
            const auto corner = live::card_corner(on_card.card_types, on_card.cards, drawn, index);
            const float x = m[0] * corner.x + m[1] * corner.height + m[2] * corner.z + m[3];
            const float y = m[4] * corner.x + m[5] * corner.height + m[6] * corner.z + m[7];
            left = std::min(left, x);
            top = std::min(top, y);
            right = std::max(right, x);
            bottom = std::max(bottom, y);
        }
        // A listed draw's bounds are its drawn pieces' vertices', which
        // hold its corners.
        bounds = bounds && (drawn.index_count == 0 ? drawn.left > drawn.right
                            : drawn.listed ? drawn.left <= left && drawn.top <= top &&
                                                 drawn.right >= right && drawn.bottom >= bottom
                                           : drawn.left == left && drawn.top == top &&
                                                 drawn.right == right && drawn.bottom == bottom);
    }
    return bounds && frame.vertices.size() == vertices.vertices.size() &&
           (frame.vertices.empty() || std::memcmp(
                                          frame.vertices.data(),
                                          vertices.vertices.data(),
                                          frame.vertices.size() * sizeof(frame.vertices[0])
                                      ) == 0) &&
           frame.units == units && on_card.model_count == vertices.model_count &&
           on_card.terrain_vertex_count == vertices.terrain_vertex_count &&
           on_card.texture_rgba == vertices.texture_rgba &&
           on_card.texture_revision == vertices.texture_revision &&
           on_card.materials.size() == vertices.materials.size();
}

/// Strategic markers use presented positions and fixed screen bounds without
/// any model instances, including above water and through a turned camera.
void strategic_unit_markers_without_models() {
    namespace camera = oa::app::renderer_live_camera;
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    constexpr float marker_side = 5;
    Fixture fixture;
    fixture.inputs.sight.mapping = fixture.inputs.sight.line_of_sight = false;
    fixture.inputs.clip_width = fixture.inputs.clip_height = 128;
    fixture.inputs.unit_marker_pixels = marker_side;
    fixture.inputs.owner_colors[1] = {20, 120, 240};
    fixture.inputs.sea_level = 6;
    for (auto& cell : fixture.map.attributes)
        cell.height = 4;
    oa::Unit unit{};
    unit.id = 7;
    unit.owner_index = 1;
    unit.flags = OA_UNIT_FLAG_BUILDING | OA_UNIT_FLAG_SELECTED;
    unit.state_flags = OA_UNIT_STATE_CLOAKED;
    unit.build_remaining = 0.5F;
    unit.position = {24 * fixed, -12 * fixed, 24 * fixed};
    const auto canonical = unit;
    for (const auto angles :
         {camera::State{},
          camera::State{20, -53, true},
          camera::State{-90, 20, true},
          camera::State{145, -50, true}}) {
        for (const int32_t altitude : {-8, 0, 20}) {
            const int32_t anchor = std::max(altitude, int32_t{6});
            OA_CHECK(
                camera::projection(
                    angles,
                    {8, static_cast<float>(anchor), 16, 64, 64, 0.25F},
                    fixture.inputs.clip_projection
                )
            );
            fixture.draws.unit_markers = {
                oa::app::unit_marker_draw(&unit, {8 * fixed, altitude * fixed, 16 * fixed})
            };
            OA_CHECK(fixture.draws.models.empty());
            OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
            OA_CHECK(fixture.scene.cards.units.empty());
            OA_CHECK(fixture.scene.unit_ranges.size() == 1);
            OA_CHECK(fixture.scene.shadow_count == 0);
            if (fixture.scene.unit_ranges.size() != 1)
                continue;
            const auto range = fixture.scene.unit_ranges[0];
            OA_CHECK(range.unit_id == unit.id && range.vertex_count == 6);
            OA_CHECK(range.first_vertex + range.vertex_count <= fixture.scene.vertices.size());
            if (range.first_vertex + range.vertex_count > fixture.scene.vertices.size())
                continue;
            std::array<float, 4> bounds{
                std::numeric_limits<float>::infinity(),
                std::numeric_limits<float>::infinity(),
                -std::numeric_limits<float>::infinity(),
                -std::numeric_limits<float>::infinity()
            };
            std::array<std::array<float, 3>, 6> projected{};
            std::array<float, 3> center{};
            const auto& projection = fixture.inputs.clip_projection;
            for (std::size_t corner = 0; corner < range.vertex_count; ++corner) {
                const auto& vertex = fixture.scene.vertices[range.first_vertex + corner];
                OA_CHECK(
                    std::isfinite(vertex.x) && std::isfinite(vertex.height) &&
                    std::isfinite(vertex.z)
                );
                OA_CHECK(vertex.height > anchor);
                OA_CHECK(
                    vertex.red == 20 / 255.0F && vertex.green == 120 / 255.0F &&
                    vertex.blue == 240 / 255.0F && vertex.opacity == 1
                );
                center[0] += vertex.x / 6;
                center[1] += vertex.height / 6;
                center[2] += vertex.z / 6;
                auto& point = projected[corner];
                for (std::size_t row = 0; row < point.size(); ++row)
                    point[row] = projection[row * 4] * vertex.x +
                                 projection[row * 4 + 1] * vertex.height +
                                 projection[row * 4 + 2] * vertex.z + projection[row * 4 + 3];
                bounds = {
                    std::min(bounds[0], point[0]),
                    std::min(bounds[1], point[1]),
                    std::max(bounds[2], point[0]),
                    std::max(bounds[3], point[1])
                };
            }
            OA_CHECK(std::abs(center[0] - 8) < tolerance);
            OA_CHECK(std::abs(center[2] - 16) < tolerance);
            OA_CHECK(std::abs(bounds[2] - bounds[0] - marker_side) < tolerance);
            OA_CHECK(std::abs(bounds[3] - bounds[1] - marker_side) < tolerance);
            const float across = (bounds[0] + bounds[2]) * 0.5F;
            const float down = (bounds[1] + bounds[3]) * 0.5F;
            std::array<float, 3> weights{};
            float depth{};
            OA_CHECK(
                camera::triangle_hit(
                    {projected[0], projected[1], projected[2]}, across, down, weights, depth
                ) ||
                camera::triangle_hit(
                    {projected[3], projected[4], projected[5]}, across, down, weights, depth
                )
            );
            OA_CHECK(std::isfinite(depth));
            OA_CHECK(std::memcmp(&canonical, &unit, sizeof(unit)) == 0);
        }
    }
    // Ground above the sea wins over an underwater unit's altitude.
    fixture.inputs.sea_level = 2;
    for (auto& cell : fixture.map.attributes)
        cell.height = 12;
    OA_CHECK(camera::projection({}, {8, 12, 16, 64, 64, 0.25F}, fixture.inputs.clip_projection));
    fixture.draws.unit_markers = {
        oa::app::unit_marker_draw(&unit, {8 * fixed, -8 * fixed, 16 * fixed})
    };
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.unit_ranges.size() == 1);
    for (const auto& range : fixture.scene.unit_ranges)
        for (std::size_t corner = 0; corner < range.vertex_count; ++corner)
            OA_CHECK(fixture.scene.vertices[range.first_vertex + corner].height > 12);
    OA_CHECK(std::memcmp(&canonical, &unit, sizeof(unit)) == 0);
}

/// Visibility, invalid identities, attachments and the viewport bound the
/// explicit marker list before any triangle can become a picking target.
void strategic_unit_marker_visibility() {
    namespace camera = oa::app::renderer_live_camera;
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    Fixture fixture;
    fixture.inputs.clip_width = fixture.inputs.clip_height = 128;
    fixture.inputs.unit_marker_pixels = 5;
    OA_CHECK(camera::projection({}, {16, 0, 16, 64, 64, 1}, fixture.inputs.clip_projection));
    fixture.inputs.owner_colors[0] = {255, 80, 20};
    oa::Unit unit{};
    unit.id = 7;
    unit.position = {16 * fixed, 0, 16 * fixed};
    oa::Unit child = unit;
    child.id = 8;
    child.attach_parent = unit.id;
    oa::Unit unnamed = unit;
    unnamed.id = 0;
    fixture.draws.unit_markers = {
        oa::app::unit_marker_draw(nullptr, unit.position),
        oa::app::unit_marker_draw(&unnamed, unit.position),
        oa::app::unit_marker_draw(&child, child.position),
        oa::app::unit_marker_draw(&unit, {30000 * fixed, 0, 30000 * fixed}),
        oa::app::unit_marker_draw(&unit, unit.position)
    };
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.unit_ranges.size() == 1);
    if (fixture.scene.unit_ranges.empty())
        return;
    const auto first = fixture.scene.unit_ranges[0].first_vertex;
    const float seen = fixture.scene.vertices[first].brightness;
    fixture.coverage[0] = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.unit_ranges.size() == 1);
    if (!fixture.scene.unit_ranges.empty()) {
        const float grey =
            fixture.scene.vertices[fixture.scene.unit_ranges[0].first_vertex].brightness;
        OA_CHECK(grey > 0 && grey < seen);
    }
    fixture.mapped[0] = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.unit_ranges.empty());
    fixture.mapped[0] = viewer_bit;
    fixture.coverage[0] = viewer_bit;
    fixture.inputs.clip_projection[0] = std::numeric_limits<float>::quiet_NaN();
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.unit_ranges.empty());
}

/// Mapping and line of sight independently restrict strategic markers, while
/// an unrestricted view remains fully bright even without sight cells.
void strategic_unit_marker_visibility_controls() {
    namespace camera = oa::app::renderer_live_camera;
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;

    struct Visibility {
        bool mapping{}, line_of_sight{};
        uint16_t mapped{}, coverage{};
        bool drawable{}, grey{};
    };

    constexpr std::array<Visibility, 8> cases{
        {{false, false, 0, 0, true, false},
         {false, true, 0, 0, true, true},
         {false, true, 0, 1, true, false},
         {true, false, 0, 1, false, false},
         {true, false, 1, 0, true, false},
         {true, true, 1, 0, true, true},
         {true, true, 1, 1, true, false},
         {true, true, 0, 1, false, false}}
    };
    Fixture fixture;
    auto& in = fixture.inputs;
    in.clip_width = in.clip_height = 128;
    in.unit_marker_pixels = 5;
    OA_CHECK(camera::projection({}, {16, 0, 16, 64, 64, 1}, in.clip_projection));
    oa::Unit unit{};
    unit.id = 7;
    fixture.draws.unit_markers = {oa::app::unit_marker_draw(&unit, {16 * fixed, 0, 16 * fixed})};
    const auto check_marker = [&](bool drawable, float brightness) {
        OA_CHECK(fixture.scene.unit_ranges.size() == (drawable ? 1U : 0U));
        if (!drawable || fixture.scene.unit_ranges.size() != 1)
            return;
        const auto& range = fixture.scene.unit_ranges[0];
        OA_CHECK(range.unit_id == unit.id && range.vertex_count == 6);
        const auto& vertices = fixture.scene.vertices;
        const bool bounded = range.first_vertex <= vertices.size() &&
                             range.vertex_count <= vertices.size() - range.first_vertex;
        OA_CHECK(bounded);
        if (!bounded)
            return;
        for (std::size_t corner = 0; corner < range.vertex_count; ++corner) {
            const auto& vertex = vertices[range.first_vertex + corner];
            OA_CHECK(
                std::bit_cast<uint32_t>(vertex.brightness) == std::bit_cast<uint32_t>(brightness)
            );
            for (std::size_t row = 0; row < 2; ++row) {
                const auto at = row * 4;
                const float projected =
                    in.clip_projection[at] * vertex.x + in.clip_projection[at + 1] * vertex.height +
                    in.clip_projection[at + 2] * vertex.z + in.clip_projection[at + 3];
                const auto edge = row == 0 ? in.clip_width : in.clip_height;
                OA_CHECK(std::isfinite(projected) && projected >= 0 && projected <= edge);
            }
        }
    };
    for (const auto& visibility : cases)
        for (const bool dithered : {false, true}) {
            in.sight.mapping = visibility.mapping;
            in.sight.line_of_sight = visibility.line_of_sight;
            in.sight.dithered = dithered;
            fixture.mapped[0] = visibility.mapped;
            fixture.coverage[0] = visibility.coverage;
            OA_CHECK(live::build(in, fixture.scene, fixture.error));
            const float expected = visibility.grey ? (dithered ? 0.5F : 0.35F) : 1.0F;
            check_marker(visibility.drawable, expected);
        }
    in.sight.mapping = in.sight.line_of_sight = false;
    in.sight.player_bits = {};
    in.sight.coverage = {};
    // Empty sight grids do not restrict a view with both controls off;
    // an elevated unit's painted fog point can lie beyond either grid edge.
    for (const oa::FixedVec3 position :
         {oa::FixedVec3{16 * fixed, 0, 16 * fixed},
          oa::FixedVec3{-8 * fixed, 0, 16 * fixed},
          oa::FixedVec3{16 * fixed, 96 * fixed, 16 * fixed},
          oa::FixedVec3{48 * fixed, 0, 16 * fixed}}) {
        fixture.draws.unit_markers[0].position = oa::app::scene_position(position);
        // Keep the marker inside the viewport while its fog point moves.
        OA_CHECK(
            camera::projection(
                {},
                {static_cast<float>(position.x) / fixed,
                 static_cast<float>(position.y) / fixed,
                 static_cast<float>(position.z) / fixed,
                 64,
                 64,
                 1},
                in.clip_projection
            )
        );
        OA_CHECK(live::build(in, fixture.scene, fixture.error));
        check_marker(true, 1.0F);
    }
}

/// Twenty thousand canonical units need only bounded billboard geometry,
/// retain every picking identity and leave no markers after the list clears.
void strategic_unit_marker_population() {
    namespace camera = oa::app::renderer_live_camera;
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    constexpr uint32_t population = 20000;
    Fixture fixture;
    fixture.inputs.sight.mapping = fixture.inputs.sight.line_of_sight = false;
    fixture.inputs.clip_width = fixture.inputs.clip_height = 128;
    fixture.inputs.unit_marker_pixels = 5;
    OA_CHECK(
        camera::projection(
            {20, -53, true}, {16, 0, 16, 64, 64, 0.25F}, fixture.inputs.clip_projection
        )
    );
    std::vector<oa::Unit> units(population);
    fixture.draws.unit_markers.reserve(population);
    for (uint32_t index = 0; index < population; ++index) {
        auto& unit = units[index];
        unit.id = static_cast<uint16_t>(index + 1);
        unit.owner_index = static_cast<uint8_t>(index % fixture.inputs.owner_colors.size());
        unit.position = {
            static_cast<int32_t>(8 + index % 16) * fixed,
            0,
            static_cast<int32_t>(8 + (index / 16) % 16) * fixed
        };
        fixture.draws.unit_markers.push_back(oa::app::unit_marker_draw(&unit, unit.position));
    }
    for (const bool on_card : {false, true}) {
        fixture.inputs.models_on_card = on_card;
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(fixture.draws.models.empty() && fixture.scene.cards.units.empty());
        OA_CHECK(fixture.scene.unit_ranges.size() == population);
        OA_CHECK(fixture.scene.shadow_count == 0);
        OA_CHECK(
            fixture.scene.vertices.size() ==
            fixture.scene.terrain_vertex_count + std::size_t{population} * 6
        );
        OA_CHECK(fixture.scene.vertices.size() < oa::app::renderer_live_gpu::largest_vertex_count);
        for (std::size_t index = 0; index < fixture.scene.unit_ranges.size(); ++index) {
            const auto& range = fixture.scene.unit_ranges[index];
            OA_CHECK(range.unit_id == units[index].id && range.vertex_count == 6);
            OA_CHECK(range.first_vertex == fixture.scene.terrain_vertex_count + index * 6);
        }
    }
    const auto vertices = fixture.scene.vertices;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(vertices.size() == fixture.scene.vertices.size());
    if (vertices.size() == fixture.scene.vertices.size())
        OA_CHECK(
            std::memcmp(
                vertices.data(),
                fixture.scene.vertices.data(),
                vertices.size() * sizeof(vertices[0])
            ) == 0
        );
    fixture.draws.unit_markers.clear();
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.unit_ranges.empty());
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count);
    const auto empty = fixture.scene.vertices;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(empty.size() == fixture.scene.vertices.size());
    if (empty.size() == fixture.scene.vertices.size())
        OA_CHECK(
            std::memcmp(
                empty.data(), fixture.scene.vertices.data(), empty.size() * sizeof(empty[0])
            ) == 0
        );
}

/// Compares marker frames, including upload rectangles and geometry drawn on the card.
/// @param actual the scene drawn with marker bands
/// @param expected the scene drawn on one thread
void check_marker_frames(const live::Scene& actual, const live::Scene& expected) {
    OA_CHECK(same_frame(actual, expected));
    OA_CHECK(
        std::equal(
            actual.atlas_update.regions.begin(),
            actual.atlas_update.regions.end(),
            expected.atlas_update.regions.begin(),
            expected.atlas_update.regions.end(),
            [](const auto& a, const auto& b) {
                return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
            }
        )
    );
    OA_CHECK(same_card_points(actual.cards, expected.cards));
    OA_CHECK(actual.cards.indices == expected.cards.indices);
    OA_CHECK(actual.cards.piece_frames == expected.cards.piece_frames);
    OA_CHECK(actual.cards.textures == expected.cards.textures);
    OA_CHECK(
        std::equal(
            actual.cards.units.begin(),
            actual.cards.units.end(),
            expected.cards.units.begin(),
            expected.cards.units.end(),
            [](const live::CardUnit& a, const live::CardUnit& b) {
                return a.unit_id == b.unit_id && a.vertex == b.vertex && a.instance == b.instance &&
                       a.type == b.type && a.first_index == b.first_index &&
                       a.index_count == b.index_count && a.left == b.left && a.top == b.top &&
                       a.right == b.right && a.bottom == b.bottom && a.bounded == b.bounded &&
                       a.body_lod == b.body_lod;
            }
        )
    );
    if (!actual.cards.units.empty() || !expected.cards.units.empty()) {
        const auto a = card_frame(actual);
        const auto b = card_frame(expected);
        OA_CHECK(a.units == b.units);
        OA_CHECK(a.vertices.size() == b.vertices.size());
        if (a.vertices.size() == b.vertices.size() && !a.vertices.empty())
            OA_CHECK(
                std::memcmp(
                    a.vertices.data(), b.vertices.data(), a.vertices.size() * sizeof(a.vertices[0])
                ) == 0
            );
    }
}

/// Compact markers reconstruct the same ordered triangles, picking identities
/// and atlas as the ordinary path, including full models between card draws.
void check_marker_card_frame(const live::Scene& actual, const live::Scene& expected) {
    const auto drawn = card_frame(actual);
    const auto ordinary = card_frame(expected);
    OA_CHECK(drawn.units == ordinary.units);
    OA_CHECK(drawn.vertices.size() == ordinary.vertices.size());
    if (drawn.vertices.size() == ordinary.vertices.size() && !drawn.vertices.empty())
        OA_CHECK(
            std::memcmp(
                drawn.vertices.data(),
                ordinary.vertices.data(),
                drawn.vertices.size() * sizeof(drawn.vertices[0])
            ) == 0
        );
    OA_CHECK(
        actual.vertices.size() + actual.cards.vertices ==
        expected.vertices.size() + expected.cards.vertices
    );
    OA_CHECK(actual.model_count == expected.model_count);
    OA_CHECK(actual.shadow_count == expected.shadow_count);
    OA_CHECK(actual.sprite_count == expected.sprite_count);
    OA_CHECK(actual.particle_count == expected.particle_count);
    OA_CHECK(actual.nano_particle_count == expected.nano_particle_count);
    OA_CHECK(actual.terrain_vertex_count == expected.terrain_vertex_count);
    OA_CHECK(actual.texture_rgba == expected.texture_rgba);
    OA_CHECK(actual.texture_width == expected.texture_width);
    OA_CHECK(actual.texture_height == expected.texture_height);
    OA_CHECK(actual.texture_revision == expected.texture_revision);
    OA_CHECK(actual.frame_rows == expected.frame_rows);
    OA_CHECK(actual.frame.order == expected.frame.order);
    OA_CHECK(actual.materials.size() == expected.materials.size());
    const auto& update = actual.atlas_update;
    const auto& other = expected.atlas_update;
    OA_CHECK(update.previous_revision == other.previous_revision);
    OA_CHECK(update.first_row == other.first_row && update.end_row == other.end_row);
    OA_CHECK(
        update.frame_first_row == other.frame_first_row &&
        update.frame_end_row == other.frame_end_row
    );
    OA_CHECK(
        std::equal(
            update.regions.begin(),
            update.regions.end(),
            other.regions.begin(),
            other.regions.end(),
            [](const auto& a, const auto& b) {
                return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
            }
        )
    );
    constexpr std::array<uint32_t, 6> fan{0, 1, 2, 0, 2, 3};
    std::size_t markers{};
    for (const auto& unit : actual.cards.units) {
        if (!unit.marker)
            continue;
        ++markers;
        OA_CHECK(unit.index_count == fan.size());
        OA_CHECK(unit.instance < actual.cards.markers.size());
        OA_CHECK(
            unit.first_index <= actual.cards.indices.size() &&
            fan.size() <= actual.cards.indices.size() - unit.first_index
        );
        if (unit.instance >= actual.cards.markers.size() ||
            unit.first_index > actual.cards.indices.size() ||
            fan.size() > actual.cards.indices.size() - unit.first_index)
            continue;
        const auto& marker = actual.cards.markers[unit.instance];
        for (std::size_t at = 0; at < fan.size(); ++at) {
            const auto index = actual.cards.indices[unit.first_index + at];
            OA_CHECK(index == fan[at]);
            const auto vertex = live::card_vertex(actual.card_types, actual.cards, unit, index);
            const auto& corner = marker.corners[fan[at]];
            OA_CHECK(vertex.x == corner[0] && vertex.height == corner[1] && vertex.z == corner[2]);
            OA_CHECK(vertex.brightness == marker.brightness);
            OA_CHECK(
                vertex.red == marker.color[0] && vertex.green == marker.color[1] &&
                vertex.blue == marker.color[2]
            );
        }
    }
    OA_CHECK(markers == actual.cards.markers.size());
    std::size_t next_marker{};
    for (const auto& run : actual.cards.marker_runs) {
        OA_CHECK(run.first_instance == next_marker && run.instance_count != 0);
        OA_CHECK(run.vertex <= actual.vertices.size());
        next_marker += run.instance_count;
    }
    OA_CHECK(next_marker == markers);
    const auto card_draws = live::card_draws(actual.card_types, actual.cards);
    OA_CHECK(card_draws.markers.size() == markers);
    OA_CHECK(card_draws.marker_runs.size() == actual.cards.marker_runs.size());
    OA_CHECK(card_draws.marker_uv == actual.cards.marker_uv);
}

/// One retained ground and marker, compared against the ordinary lazy query path.
struct GroundPreparationFixture {
    GroundIndexThreadsFixture pair{4};
    oa::Unit marker{};

    GroundPreparationFixture() {
        constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
        marker.id = 7;
        marker.type_index = 1;
        marker.position = {64 * fixed, 32 * fixed, 64 * fixed};
        auto& in = pair.fixture.inputs;
        in.unit_marker_pixels = 5;
        in.markers_on_card = true;
        in.owner_colors[0] = {240, 30, 90};
        pair.fixture.draws.unit_markers.push_back(
            oa::app::unit_marker_draw(&marker, marker.position)
        );
    }

    /// Builds real frames with and without a surface effect, retaining their own camera bounds.
    /// @param effect whether the standing sprite queries the rendered ground
    /// @param pool the candidate's drawing pool; the reference stays on its caller
    void build(bool effect, oa::platform::job_pool::Pool* pool = nullptr) {
        auto& fixture = pair.fixture;
        fixture.draws.sprites[0].surface_effect = effect;
        fixture.inputs.pool = nullptr;
        OA_CHECK(live::build(fixture.inputs, pair.ordinary, fixture.error));
        fixture.inputs.pool = pool;
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(fixture.error.empty());
        OA_CHECK(same_frame(fixture.scene, pair.ordinary));
        check_marker_frames(fixture.scene, pair.ordinary);
        OA_CHECK(!fixture.scene.cards.units.empty());
    }

    /// Produces real retained geometry without requesting or preparing any query index.
    void retain() {
        for (unsigned frame = 0; frame < 3; ++frame)
            build(false);
        OA_CHECK(pair.fixture.scene.ground_kept);
        OA_CHECK(pair.fixture.scene.ground_revision != 0);
    }
};

/// Requires preparation to leave every emitted input and exact ground descriptor unchanged.
/// @param actual the prepared Scene
/// @param before the same Scene immediately before preparation
void check_prepared_frame(const live::Scene& actual, const live::Scene& before) {
    OA_CHECK(same_frame(actual, before));
    check_marker_frames(actual, before);
    OA_CHECK(actual.ground_revision == before.ground_revision);
    OA_CHECK(actual.kept_ground_revision == before.kept_ground_revision);
    OA_CHECK(actual.ground_points_revision == before.ground_points_revision);
    OA_CHECK(actual.card_ground.revision == before.card_ground.revision);
    OA_CHECK(actual.card_ground.next_revision == before.card_ground.next_revision);
}

/// Explicit preparation relocates one build; later ordinary query-free frames do no index work.
void ground_query_preparation() {
    namespace timers = oa::app::bench_timers;
    timers::reset(false);
    GroundPreparationFixture fixture;
    auto& pair = fixture.pair;
    auto& scene = pair.fixture.scene;
    auto& in = pair.fixture.inputs;
    fixture.build(false);
    OA_CHECK(scene.ground_revision != 0 && !scene.ground_kept);
    OA_CHECK(!live::prepare_ground_queries(scene));
    OA_CHECK(scene.ground_index_cache.attempts == 0);
    fixture.retain();
    OA_CHECK(!scene.ground_index_cache.valid && scene.ground_index_cache.attempts == 0);
    const auto before = scene;
    const auto canonical = fixture.marker;
    OA_CHECK(live::prepare_ground_queries(scene, &pair.four));
    check_prepared_frame(scene, before);
    OA_CHECK(scene.ground_index_cache.valid && scene.ground_index_cache.attempts == 1);
    OA_CHECK(scene.passes.ground_indices.builds == 1);
    const auto ready = scene.ground_index_cache.key;
    OA_CHECK(
        ready.revision == scene.ground_revision && ready.vertices == scene.terrain_vertex_count
    );
    OA_CHECK(live::prepare_ground_queries(scene));
    OA_CHECK(scene.ground_index_cache.attempts == 1);
    for (unsigned frame = 0; frame < 5; ++frame) {
        fixture.build(false);
        OA_CHECK(scene.passes.ground_indices.builds == 0 && scene.passes.ground_indices.hits == 0);
        OA_CHECK(pair.ordinary.ground_index_cache.attempts == 0);
        OA_CHECK(scene.ground_index_cache.attempts == 1 && scene.ground_index_cache.key == ready);
    }
    // The first real ground query, including its lifted effect vertices and
    // the marker's nonempty picking records, must match a cold lazy build.
    fixture.build(true);
    pair.check_indices();
    OA_CHECK(scene.passes.ground_indices.builds == 0 && scene.passes.ground_indices.hits == 1);
    OA_CHECK(pair.ordinary.passes.ground_indices.builds == 1);
    OA_CHECK(std::memcmp(&fixture.marker, &canonical, sizeof(canonical)) == 0);
    // Turning the camera keeps the prepared index for the next real query.
    in.view_direction = {-0.25F, 1, 0.5F};
    fixture.build(false);
    OA_CHECK(scene.ground_index_cache.key == ready && scene.passes.ground_indices.builds == 0);
    fixture.build(true);
    pair.check_indices();
    OA_CHECK(scene.passes.ground_indices.builds == 0 && scene.passes.ground_indices.hits == 1);
    OA_CHECK(scene.ground_index_cache.key == ready);
}

/// Readiness is tied to the final retained base or cut, with ordinary key invalidation.
void ground_query_preparation_sources() {
    GroundPreparationFixture fixture;
    auto& pair = fixture.pair;
    auto& scene = pair.fixture.scene;
    auto& in = pair.fixture.inputs;
    fixture.retain();
    const auto unprepared = scene;
    const auto reject = [&](auto change) {
        auto invalid = unprepared;
        change(invalid);
        const auto attempts = invalid.ground_index_cache.attempts;
        OA_CHECK(!live::prepare_ground_queries(invalid));
        OA_CHECK(invalid.ground_index_cache.attempts == attempts);
    };
    reject([&](auto& value) { value.frame_palette = &pair.fixture.palette; });
    reject([](auto& value) { value.ground_kept = false; });
    reject([](auto& value) { value.kept_ground_revision = 0; });
    reject([](auto& value) { value.ground_revision = 0; });
    reject([](auto& value) { ++value.ground_revision; });
    reject([](auto& value) { ++value.card_ground.revision; });
    reject([](auto& value) { --value.card_ground.vertex_count; });
    reject([](auto& value) { ++value.terrain_vertex_count; });
    reject([](auto& value) { value.vertices.resize(value.terrain_vertex_count - 1); });
    reject([](auto& value) { value.ground_vertices.clear(); });
    OA_CHECK(scene.ground_index_cache.attempts == 0);
    OA_CHECK(live::prepare_ground_queries(scene));
    for (unsigned stale = 0; stale < 3; ++stale) {
        auto copied = scene;
        if (stale == 0)
            ++copied.ground_index_cache.key.revision;
        else if (stale == 1)
            copied.ground_index_cache.key.vertices -= 3;
        else
            copied.ground_index_cache.key.float_control[0] ^= uint64_t{1};
        const auto attempts = copied.ground_index_cache.attempts;
        OA_CHECK(live::prepare_ground_queries(copied));
        OA_CHECK(copied.ground_index_cache.attempts == attempts + 1);
        OA_CHECK(copied.ground_index_cache.key == scene.ground_index_cache.key);
        OA_CHECK(same_frame(copied, scene));
    }
    // A changed height produces a new retained generation before explicit preparation.
    pair.fixture.map.attributes[3].height = 12;
    fixture.retain();
    OA_CHECK(live::prepare_ground_queries(scene));
    fixture.build(true);
    pair.check_indices();
    OA_CHECK(scene.passes.ground_indices.builds == 0);
    // A fresh foundation cut publishes its final revision only after all passes.
    oa::Unit building{};
    building.flags = OA_UNIT_FLAG_BUILDING;
    building.footprint_x = building.footprint_z = 2;
    building.position = {64 * 65536, 8 * 65536, 64 * 65536};
    pair.fixture.draws.models.resize(1);
    pair.fixture.draws.models[0].model.unit = &building;
    pair.fixture.draws.models[0].plan.linked.drawn = true;
    fixture.retain();
    OA_CHECK(scene.cut_source == scene.kept_ground_revision);
    OA_CHECK(scene.cut_revision == scene.ground_revision);
    OA_CHECK(live::prepare_ground_queries(scene));
    fixture.build(true);
    pair.check_indices();
    OA_CHECK(scene.passes.ground_indices.builds == 0);
    pair.fixture.draws.models.clear();
    fixture.retain();
    discard_ground_points(scene);
    OA_CHECK(live::prepare_ground_queries(scene));
    fixture.build(true);
    pair.check_indices();
    OA_CHECK(scene.passes.ground_indices.builds == 0);
    // A real query under another FP key rebuilds lazily, rather than using
    // bounds prepared under a different caller's arithmetic environment.
    const int rounding = std::fegetround();
    const int altered_rounding = rounding == FE_UPWARD ? FE_DOWNWARD : FE_UPWARD;
    if (rounding != -1 && std::fesetround(altered_rounding) == 0) {
        OA_CHECK(live::prepare_ground_queries(scene));
        const auto controls = scene.ground_index_cache.key.float_control;
        OA_CHECK(std::fesetround(rounding) == 0);
        fixture.build(true);
        pair.check_indices();
        OA_CHECK(scene.passes.ground_indices.builds == 1);
        OA_CHECK(scene.ground_index_cache.key.float_control != controls);
    }
    // A vertical card without projected ground axes queries the same index.
    in.view_direction = {0, 0, 1};
    OA_CHECK(live::prepare_ground_queries(scene));
    fixture.build(true);
    pair.check_indices();
    OA_CHECK(scene.passes.ground_indices.builds == 0);
    // Selected nonfinite compact data cannot publish an old valid bundle.
    auto invalid = scene;
    invalid.ground_index_cache.valid = false;
    invalid.ground_points.resize(invalid.terrain_vertex_count);
    for (std::size_t index = 0; index < invalid.ground_points.size(); ++index) {
        const auto& vertex = invalid.vertices[index];
        invalid.ground_points[index] = {vertex.x, vertex.z, vertex.height};
    }
    invalid.ground_points_revision = invalid.ground_revision;
    invalid.ground_points[0].x = std::numeric_limits<float>::quiet_NaN();
    OA_CHECK(!live::prepare_ground_queries(invalid));
    OA_CHECK(!invalid.ground_index_cache.valid);
    live::Scene empty;
    OA_CHECK(!live::prepare_ground_queries(empty));
}

/// Preparation consumes owned Scene geometry after all original frame inputs are gone.
void ground_query_preparation_owns_sources() {
    live::Scene detached;
    {
        GroundPreparationFixture fixture;
        fixture.retain();
        detached = std::move(fixture.pair.fixture.scene);
    }
    const auto before = detached;
    OA_CHECK(live::prepare_ground_queries(detached));
    check_prepared_frame(detached, before);
    OA_CHECK(detached.ground_index_cache.valid);
}

/// A partial optional allocation never publishes indices or changes the Scene's picture.
void ground_query_preparation_allocation_recovery() {
    GroundPreparationFixture fixture;
    fixture.retain();
    auto& pair = fixture.pair;
    const auto unprepared = pair.fixture.scene;
    auto counted = unprepared;
    ground_allocations = 0;
    ground_allocation_to_refuse = std::numeric_limits<std::size_t>::max();
    watch_ground_allocations = true;
    const bool ready = live::prepare_ground_queries(counted);
    watch_ground_allocations = false;
    const auto allocations = ground_allocations;
    constexpr std::size_t maximum_failure_probes = 64;
    OA_CHECK(ready && allocations != 0 && allocations <= maximum_failure_probes);
    for (std::size_t fail = 0; fail < std::min(allocations, maximum_failure_probes); ++fail) {
        // Fresh baseline buffers preserve each probe's allocation sequence.
        auto candidate = unprepared;
        auto ordinary = unprepared;
        pair.fixture.scene = std::move(candidate);
        pair.ordinary = std::move(ordinary);
        ground_allocations = refused_ground_allocations = 0;
        ground_allocation_to_refuse = fail;
        watch_ground_allocations = true;
        const bool prepared = live::prepare_ground_queries(pair.fixture.scene);
        watch_ground_allocations = false;
        OA_CHECK(!prepared && refused_ground_allocations == 1);
        OA_CHECK(!pair.fixture.scene.ground_index_cache.valid);
        check_prepared_frame(pair.fixture.scene, unprepared);
        fixture.build(true);
        pair.check_indices();
        OA_CHECK(pair.fixture.scene.passes.ground_indices.builds == 1);
    }
    ground_allocation_to_refuse = std::numeric_limits<std::size_t>::max();
}

/// Marker workers keep exact geometry, atlas updates and picking identities through moving armies.
void strategic_unit_markers_on_threads() {
    namespace camera = oa::app::renderer_live_camera;
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    constexpr uint32_t population = 20000;
    Fixture battle;
    auto& in = battle.inputs;
    in.sight.mapping = in.sight.line_of_sight = false;
    in.clip_width = in.clip_height = 128;
    in.unit_marker_pixels = 5;
    in.sea_level = 3;
    OA_CHECK(camera::projection({20, -53, true}, {16, 0, 16, 64, 64, 0.25F}, in.clip_projection));
    for (std::size_t owner = 0; owner < in.owner_colors.size(); ++owner)
        in.owner_colors[owner] = {
            static_cast<uint8_t>(20 + owner * 7),
            static_cast<uint8_t>(220 - owner * 3),
            static_cast<uint8_t>(40 + owner * 5)
        };
    std::vector<oa::Unit> units(population);
    for (uint32_t index = 0; index < population; ++index) {
        auto& unit = units[index];
        unit.id = static_cast<uint16_t>(index + 1);
        unit.owner_index = static_cast<uint8_t>(index % in.owner_colors.size());
        unit.position = {
            static_cast<int32_t>(8 + index % 16) * fixed,
            static_cast<int32_t>(index % 7) * fixed / 3 - 2 * fixed,
            static_cast<int32_t>(8 + (index / 16) % 16) * fixed
        };
        if (index % 7 == 0)
            unit.state_flags = OA_UNIT_STATE_CLOAKED;
        battle.draws.unit_markers.push_back(oa::app::unit_marker_draw(&unit, unit.position));
    }
    const auto canonical = units;
    oa::platform::job_pool::Pool one{1}, four{4};
    live::Scene ordinary;
    const auto compare = [&](bool banded) {
        in.pool = &one;
        OA_CHECK(live::build(in, ordinary, battle.error));
        OA_CHECK(battle.error.empty());
        in.pool = &four;
        OA_CHECK(live::build(in, battle.scene, battle.error));
        OA_CHECK(battle.error.empty());
        OA_CHECK(!ordinary.unit_detail_active && !battle.scene.unit_detail_active);
        OA_CHECK(ordinary.passes.marker_bands.empty());
        OA_CHECK(battle.scene.passes.marker_bands.empty() != banded);
        check_marker_frames(battle.scene, ordinary);
    };
    // A missing white material keeps the original packing order. Its next
    // frame uses real worker bands, rather than comparing two serial paths.
    compare(false);
    compare(true);
    OA_CHECK(battle.scene.passes.marker_bands.size() == 4);
    OA_CHECK(battle.scene.unit_ranges.size() == population);
    OA_CHECK(battle.scene.model_count == population);
    OA_CHECK(battle.scene.vertices.size() == battle.scene.terrain_vertex_count + population * 6);
    for (std::size_t index = 0; index < std::min(battle.scene.unit_ranges.size(), units.size());
         ++index) {
        const auto& range = battle.scene.unit_ranges[index];
        OA_CHECK(range.unit_id == units[index].id && range.vertex_count == 6);
        OA_CHECK(range.first_vertex == battle.scene.terrain_vertex_count + index * 6);
    }
    for (const bool on_card : {true, false}) {
        in.models_on_card = on_card;
        for (auto& marker : battle.draws.unit_markers) {
            marker.position.x += fixed / 7;
            marker.position.z -= fixed / 11;
        }
        in.owner_colors[1] = {240, 30, 120};
        battle.palette[alternate_index * oa::palette_entry_bytes] += 1;
        compare(true);
        OA_CHECK(battle.scene.cards.units.empty());
    }
    const int rounding = std::fegetround();
    if (rounding != -1 && std::fesetround(FE_UPWARD) == 0) {
        compare(true);
        OA_CHECK(std::fesetround(rounding) == 0);
        compare(true);
    }
    // Every copied band owns its buffers; neither a copy nor a move may
    // retain a pointer into the source Scene's lists.
    {
        auto copied = battle.scene;
        in.pool = &four;
        OA_CHECK(live::build(in, copied, battle.error));
        in.pool = &one;
        OA_CHECK(live::build(in, ordinary, battle.error));
        check_marker_frames(copied, ordinary);
        battle.scene = std::move(copied);
    }
    compare(true);
    const auto all = battle.draws.unit_markers;
    oa::Unit unnamed{}, attached{};
    attached.id = 60000;
    attached.attach_parent = units[0].id;
    battle.draws.unit_markers[0] = oa::app::unit_marker_draw(nullptr, units[0].position);
    battle.draws.unit_markers[4999] = oa::app::unit_marker_draw(&unnamed, units[4999].position);
    battle.draws.unit_markers[5000] = oa::app::unit_marker_draw(&attached, units[5000].position);
    battle.draws.unit_markers[9999].position = {30000 * fixed, 0, 30000 * fixed};
    compare(true);
    OA_CHECK(battle.scene.unit_ranges.size() == population - 4);
    in.sight.mapping = in.sight.line_of_sight = true;
    battle.coverage[0] = 0;
    compare(true);
    battle.mapped[0] = 0;
    compare(true);
    OA_CHECK(battle.scene.unit_ranges.empty() && battle.scene.model_count == 0);
    battle.mapped[0] = battle.coverage[0] = viewer_bit;
    battle.draws.unit_markers = all;
    compare(true);
    // A cold material cache, a small tail and an empty tail all clear the
    // retained worker lists before the next full army uses them again.
    ordinary.materials.clear();
    battle.scene.materials.clear();
    compare(false);
    compare(true);
    battle.draws.unit_markers.resize(1023);
    compare(false);
    battle.draws.unit_markers.resize(1024);
    battle.draws.unit_markers.back() = all[1023];
    compare(true);
    OA_CHECK(battle.scene.passes.marker_bands.size() == 2);
    battle.draws.unit_markers.clear();
    compare(false);
    OA_CHECK(battle.scene.unit_ranges.empty());
    OA_CHECK(battle.scene.vertices.size() == battle.scene.terrain_vertex_count);
    battle.draws.unit_markers = all;
    compare(true);
    const auto projection = in.clip_projection;
    in.clip_projection[0] = std::numeric_limits<float>::quiet_NaN();
    compare(false);
    OA_CHECK(battle.scene.unit_ranges.empty());
    in.clip_projection = projection;
    compare(true);
    OA_CHECK(std::memcmp(units.data(), canonical.data(), units.size() * sizeof(units[0])) == 0);
}

/// Compact marker instances preserve the ordinary six-corner stream through
/// army movement, visibility changes, different drawing threads and reuse.
void strategic_unit_markers_on_card() {
    namespace camera = oa::app::renderer_live_camera;
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    constexpr uint32_t population = 20000;
    Fixture battle;
    auto& in = battle.inputs;
    in.sight.mapping = in.sight.line_of_sight = false;
    in.clip_width = in.clip_height = 128;
    in.unit_marker_pixels = 5;
    in.sea_level = 6;
    for (auto& cell : battle.map.attributes)
        cell.height = 4;
    OA_CHECK(camera::projection({20, -53, true}, {16, 6, 16, 64, 64, 0.25F}, in.clip_projection));
    for (std::size_t owner = 0; owner < in.owner_colors.size(); ++owner)
        in.owner_colors[owner] = {
            static_cast<uint8_t>(20 + owner * 7),
            static_cast<uint8_t>(220 - owner * 3),
            static_cast<uint8_t>(40 + owner * 5)
        };
    std::vector<oa::Unit> units(population);
    for (uint32_t index = 0; index < population; ++index) {
        auto& unit = units[index];
        unit.id = static_cast<uint16_t>(index + 1);
        unit.owner_index = static_cast<uint8_t>(index % in.owner_colors.size());
        unit.position = {24 * fixed, -12 * fixed, 24 * fixed};
        battle.draws.unit_markers.push_back(
            oa::app::unit_marker_draw(
                &unit,
                {static_cast<int32_t>(8 + index % 16) * fixed,
                 static_cast<int32_t>(index % 7) * 4 * fixed - 8 * fixed,
                 static_cast<int32_t>(8 + (index / 16) % 16) * fixed}
            )
        );
    }
    const auto canonical = units;
    const auto all = battle.draws.unit_markers;
    oa::platform::job_pool::Pool one{1}, four{4};
    live::Scene ordinary;
    const auto compare = [&](oa::platform::job_pool::Pool& pool, bool compact) {
        in.pool = &one;
        in.markers_on_card = false;
        const bool reference_built = live::build(in, ordinary, battle.error);
        OA_CHECK(reference_built);
        in.pool = &pool;
        in.markers_on_card = compact;
        const bool actual_built = live::build(in, battle.scene, battle.error);
        OA_CHECK(actual_built);
        if (!reference_built || !actual_built)
            return;
        OA_CHECK(battle.error.empty());
        check_marker_card_frame(battle.scene, ordinary);
        OA_CHECK(
            battle.scene.vertices.size() + battle.scene.cards.vertices <=
            oa::app::renderer_live_gpu::largest_vertex_count
        );
        if (!compact) {
            OA_CHECK(battle.scene.cards.markers.empty() && battle.scene.cards.marker_runs.empty());
            check_marker_frames(battle.scene, ordinary);
        }
    };
    compare(one, true);
    compare(four, true);
    OA_CHECK(battle.scene.cards.markers.size() == population);
    OA_CHECK(battle.scene.cards.vertices == population * 6);
    OA_CHECK(battle.scene.unit_ranges.empty());
    OA_CHECK(battle.scene.cards.instances.empty() && card_points(battle.scene.cards) == 0);
    OA_CHECK(battle.scene.vertices.size() == battle.scene.terrain_vertex_count);
    OA_CHECK(same_on_card(battle.scene, ordinary, in));
    for (std::size_t index = 0; index < battle.scene.cards.units.size(); ++index)
        OA_CHECK(battle.scene.cards.units[index].unit_id == units[index].id);
    for (const bool models_on_card : {true, false}) {
        in.models_on_card = models_on_card;
        for (auto& marker : battle.draws.unit_markers) {
            marker.position.x += fixed / 7;
            marker.position.z -= fixed / 11;
        }
        in.owner_colors[1] = {240, 30, 120};
        battle.palette[alternate_index * oa::palette_entry_bytes] += 1;
        compare(four, true);
    }
    const int rounding = std::fegetround();
    if (rounding != -1 && std::fesetround(FE_UPWARD) == 0) {
        compare(four, true);
        OA_CHECK(std::fegetround() == FE_UPWARD);
        OA_CHECK(std::fesetround(rounding) == 0);
        compare(four, true);
    }
    auto copied = battle.scene;
    battle.scene = {};
    battle.scene = std::move(copied);
    compare(four, true);
    compare(four, false);
    compare(four, true);
    oa::Unit unnamed{}, attached{};
    attached.id = 60000;
    attached.attach_parent = units[0].id;
    battle.draws.unit_markers[0] = oa::app::unit_marker_draw(nullptr, units[0].position);
    battle.draws.unit_markers[4999] = oa::app::unit_marker_draw(&unnamed, units[4999].position);
    battle.draws.unit_markers[5000] = oa::app::unit_marker_draw(&attached, units[5000].position);
    battle.draws.unit_markers[9999].position = {30000 * fixed, 0, 30000 * fixed};
    compare(four, true);
    OA_CHECK(battle.scene.cards.markers.size() == population - 4);
    in.sight.mapping = in.sight.line_of_sight = true;
    battle.coverage[0] = 0;
    compare(four, true);
    battle.mapped[0] = 0;
    compare(four, true);
    OA_CHECK(battle.scene.cards.markers.empty() && battle.scene.model_count == 0);
    battle.mapped[0] = battle.coverage[0] = viewer_bit;
    battle.draws.unit_markers = all;
    in.sea_level = 2;
    for (auto& cell : battle.map.attributes)
        cell.height = 12;
    compare(four, true);
    battle.draws.unit_markers.resize(1);
    compare(one, true);
    battle.draws.unit_markers.clear();
    compare(four, true);
    OA_CHECK(battle.scene.cards.markers.empty() && battle.scene.cards.marker_runs.empty());
    battle.draws.unit_markers = all;
    const auto projection = in.clip_projection;
    in.clip_projection[0] = std::numeric_limits<float>::quiet_NaN();
    compare(four, true);
    OA_CHECK(battle.scene.cards.markers.empty());
    in.clip_projection = projection;
    compare(four, true);
    OA_CHECK(std::memcmp(units.data(), canonical.data(), units.size() * sizeof(units[0])) == 0);
}

/// Real model geometry stays before marker bands and projectile geometry stays after them.
void strategic_unit_marker_mixed_passes() {
    namespace camera = oa::app::renderer_live_camera;
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    constexpr std::size_t population = 2048;
    Fixture battle;
    auto& in = battle.inputs;
    in.sight.mapping = in.sight.line_of_sight = false;
    in.clip_width = in.clip_height = 128;
    in.unit_marker_pixels = 5;
    in.owner_colors[0] = {255, 80, 20};
    OA_CHECK(camera::projection({}, {16, 0, 16, 64, 64, 1}, in.clip_projection));
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    source->objects[0].vertices = {{0, 0, 0}, {4 * fixed, 0, 0}, {0, 4 * fixed, 0}};
    source->objects[0].primitives.resize(1);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2};
    drawing::PreparedModel prepared;
    prepared.objects.resize(1);
    prepared.objects[0].primitives.resize(1);
    prepared.objects[0].primitives[0].flags = drawing::primitive_colored;
    prepared.objects[0].primitives[0].color = alternate_index;
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    oa::Unit model_unit{};
    model_unit.id = 60000;
    model_unit.flags = OA_UNIT_FLAG_BUILDING;
    model_unit.position = {8 * fixed, 0, 12 * fixed};
    battle.draws.models.resize(1);
    auto& model = battle.draws.models[0];
    model.model.unit = &model_unit;
    model.model.instance = &instance;
    model.model.prepared = &prepared;
    model.plan.linked.drawn = true;
    std::vector<oa::Unit> units(population);
    for (std::size_t index = 0; index < population; ++index) {
        auto& unit = units[index];
        unit.id = static_cast<uint16_t>(index + 1);
        unit.position = {
            static_cast<int32_t>(8 + index % 16) * fixed,
            0,
            static_cast<int32_t>(8 + index / 16 % 16) * fixed
        };
        battle.draws.unit_markers.push_back(oa::app::unit_marker_draw(&unit, unit.position));
    }
    oa::app::ProjectileDraw shot{};
    shot.body = shot.child = oa::app::object_part(source->objects[0], prepared.objects[0], {});
    shot.position = {4 * fixed, 4 * fixed, 12 * fixed};
    oa::app::add_projectile(battle.draws, shot, {{}, &prepared.objects[0], &prepared.objects[0]});
    oa::platform::job_pool::Pool one{1}, four{4};
    for (const bool marker_cards : {false, true}) {
        live::Scene ordinary;
        battle.scene = {};
        for (const bool on_card : {false, true}) {
            in.models_on_card = on_card;
            for (uint32_t frame = 0; frame < 3; ++frame) {
                if (frame == 2) {
                    model.shown_position = oa::FixedVec3{9 * fixed, 0, 13 * fixed};
                    battle.palette[alternate_index * oa::palette_entry_bytes] += 1;
                }
                in.pool = &one;
                in.markers_on_card = false;
                OA_CHECK(live::build(in, ordinary, battle.error));
                in.pool = &four;
                in.markers_on_card = marker_cards;
                OA_CHECK(live::build(in, battle.scene, battle.error));
                OA_CHECK(!ordinary.unit_detail_active && !battle.scene.unit_detail_active);
                if (marker_cards)
                    check_marker_card_frame(battle.scene, ordinary);
                else
                    check_marker_frames(battle.scene, ordinary);
                OA_CHECK(
                    std::count_if(
                        battle.scene.cards.units.begin(),
                        battle.scene.cards.units.end(),
                        [](const live::CardUnit& unit) { return !unit.marker; }
                    ) == (on_card ? 1 : 0)
                );
                if (frame != 0) {
                    if (marker_cards)
                        OA_CHECK(battle.scene.cards.markers.size() == population);
                    else
                        OA_CHECK(battle.scene.passes.marker_bands.size() == 4);
                    OA_CHECK(battle.scene.model_count == population + 1);
                    const auto expanded = card_frame(battle.scene);
                    const auto expected =
                        battle.scene.terrain_vertex_count + 3 + population * 6 + 6;
                    OA_CHECK(
                        expanded.vertices.size() == expected && expanded.units.size() == expected
                    );
                    if (expanded.vertices.size() != expected || expanded.units.size() != expected)
                        continue;
                    OA_CHECK(expanded.units[battle.scene.terrain_vertex_count] == model_unit.id);
                    const auto first_marker = battle.scene.terrain_vertex_count + 3;
                    for (std::size_t index = 0; index < population; ++index)
                        OA_CHECK(expanded.units[first_marker + index * 6] == units[index].id);
                    for (std::size_t vertex = expanded.vertices.size() - 6;
                         vertex < expanded.vertices.size();
                         ++vertex)
                        OA_CHECK(expanded.units[vertex] == 0);
                }
            }
        }
    }
}

/// Water and ripples count the markers' virtual triangles against the same
/// frame limit, including when most geometry is shared model draws.
void strategic_unit_marker_water_budget() {
    namespace camera = oa::app::renderer_live_camera;
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    constexpr std::size_t polygons = 128;
    constexpr std::size_t population =
        oa::app::renderer_live_gpu::largest_vertex_count / (polygons * 3) - 1;
    Fixture battle;
    auto& in = battle.inputs;
    in.sight.mapping = in.sight.line_of_sight = false;
    in.clip_width = in.clip_height = 128;
    // The models fill the frame's vertices, which a card draw would not.
    in.models_on_card = false;
    in.sea_level = 6;
    in.water.detail = 1;
    in.water.ripples = in.water.coastal_waves = 0;
    in.tick = 8;
    OA_CHECK(camera::projection({}, {16, 0, 16, 64, 64, 1}, in.clip_projection));
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    auto& object = source->objects[0];
    object.vertices = {{0, 0, 0}, {4 * fixed, 0, 0}, {0, 4 * fixed, 0}};
    object.primitives.resize(polygons);
    drawing::PreparedModel prepared;
    prepared.objects.resize(1);
    prepared.objects[0].primitives.resize(polygons);
    for (std::size_t index = 0; index < polygons; ++index) {
        object.primitives[index].vertex_indices = {0, 1, 2};
        auto& primitive = prepared.objects[0].primitives[index];
        primitive.source_index = static_cast<uint32_t>(index);
        primitive.flags = drawing::primitive_colored;
        primitive.color = alternate_index;
    }
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    std::vector<oa::Unit> units(population);
    battle.draws.models.resize(population);
    for (std::size_t index = 0; index < population; ++index) {
        auto& unit = units[index];
        unit.id = static_cast<uint16_t>(index + 1);
        unit.flags = OA_UNIT_FLAG_BUILDING;
        unit.position = {16 * fixed, 20 * fixed, 16 * fixed};
        auto& draw = battle.draws.models[index];
        draw.model.unit = &unit;
        draw.model.instance = &instance;
        draw.model.prepared = &prepared;
        draw.plan.linked.drawn = true;
    }
    const bool initial = live::build(in, battle.scene, battle.error);
    OA_CHECK(initial);
    if (!initial)
        return;
    OA_CHECK(!battle.scene.unit_detail_active);
    OA_CHECK(battle.scene.model_count >= population);
    OA_CHECK(
        battle.scene.vertices.size() - battle.scene.terrain_vertex_count >=
        population * polygons * 3
    );
    const auto budget = oa::app::renderer_live_gpu::largest_vertex_count;
    const auto occupied = battle.scene.vertices.size() + battle.scene.cards.vertices;
    OA_CHECK(occupied + 12 <= budget);
    if (occupied + 12 > budget)
        return;
    const auto marker_count = (budget - occupied) / 6 - 1;
    std::vector<oa::Unit> markers(marker_count);
    for (std::size_t index = 0; index < marker_count; ++index) {
        auto& unit = markers[index];
        unit.id = static_cast<uint16_t>(60000 + index);
        unit.position = {16 * fixed, 0, 16 * fixed};
        battle.draws.unit_markers.push_back(oa::app::unit_marker_draw(&unit, unit.position));
    }
    const std::array events{oa::app::renderer_water::Disturbance{
        16, 16, 0, 1, oa::app::renderer_water::Kind::water_impact
    }};
    in.water_disturbances = events;
    std::size_t expected_vertices{};
    for (const bool compact : {false, true}) {
        in.markers_on_card = compact;
        in.water.ripples = in.water.coastal_waves = 0;
        const bool fits = live::build(in, battle.scene, battle.error);
        OA_CHECK(fits);
        if (!fits)
            continue;
        OA_CHECK(!battle.scene.unit_detail_active);
        OA_CHECK(battle.scene.cards.markers.size() == (compact ? marker_count : 0));
        const auto logical = battle.scene.vertices.size() + battle.scene.cards.vertices;
        OA_CHECK(logical <= budget && budget - logical < 12);
        if (!compact)
            expected_vertices = logical;
        OA_CHECK(logical == expected_vertices);
        for (const bool ripples : {false, true}) {
            in.water.coastal_waves = ripples ? 0.0F : 1.0F;
            in.water.ripples = ripples ? 1.0F : 0.0F;
            OA_CHECK(!live::build(in, battle.scene, battle.error));
            OA_CHECK(battle.scene.out_of_room);
            OA_CHECK(battle.error.find("geometry budget") != std::string::npos);
        }
        in.water.ripples = in.water.coastal_waves = 0;
        OA_CHECK(live::build(in, battle.scene, battle.error));
        OA_CHECK(battle.scene.vertices.size() + battle.scene.cards.vertices == expected_vertices);
    }
}

/// Shared posed vertices preserve exact source values, retries and bounded memory.
void shared_model_positions() {
    namespace models = oa::formats::objects3d;
    namespace runtime = oa::sim::model_runtime;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    live::ModelCards cards;
    live::clear_cards(cards);
    live::CardType type;
    type.piece_vertices = {0, 3, 5};
    std::array<runtime::PieceState, 2> pieces;
    pieces[0].transformed_vertices = {
        {fixed / 3, -fixed / 7, fixed / 11}, {0, 0, 0}, {-fixed, fixed, -fixed}
    };
    pieces[1].transformed_vertices = {
        {fixed * 3, -fixed * 2, fixed * 5}, {-fixed * 4, fixed / 13, 0}
    };
    const auto first = live::card_positions(cards, 0, type, pieces, {});
    OA_CHECK(first == 0);
    const auto original = cards.positions;
    constexpr uint32_t population = 20000;
    for (uint32_t unit = 1; unit < population; ++unit)
        OA_CHECK(live::card_positions(cards, 0, type, pieces, {}) == first);
    OA_CHECK(cards.positions == original);
    OA_CHECK(cards.positions.size() == 15 && cards.pose_points.size() == 5);
    OA_CHECK(cards.poses.size() == 1);
    // Different types never borrow a range even when their vertices match.
    OA_CHECK(live::card_positions(cards, 1, type, pieces, {}) == 5);
    // An interpolated source replaces only the pieces it supplies.
    std::vector<std::vector<models::FixedVector3>> shown{pieces[0].transformed_vertices};
    ++shown[0][0].x;
    const auto interpolated = live::card_positions(cards, 0, type, pieces, shown);
    OA_CHECK(interpolated == 10);
    OA_CHECK(cards.positions[3 * interpolated] == shown[0][0].x / float{fixed});
    OA_CHECK(live::card_positions(cards, 0, type, pieces, shown) == interpolated);
    const auto size = cards.positions.size();
    shown[0].clear();
    OA_CHECK(live::card_positions(cards, 0, type, pieces, shown) == -1);
    OA_CHECK(cards.positions.size() == size);
    // A matching digest alone is never enough: simulate a collision naming
    // a different source range and require the complete exact comparison.
    live::ModelCards other;
    live::clear_cards(other);
    ++pieces[0].transformed_vertices[0].y;
    OA_CHECK(live::card_positions(other, 0, type, pieces, {}) == 0);
    const auto occupied =
        std::find_if(other.pose_slots.begin(), other.pose_slots.end(), [&](const auto& slot) {
            return slot.epoch == other.pose_epoch;
        });
    OA_CHECK(occupied != other.pose_slots.end());
    if (occupied != other.pose_slots.end()) {
        const auto slot = std::size_t(occupied - other.pose_slots.begin());
        cards.pose_slots[slot] = {occupied->digest, 0, cards.pose_epoch};
        const auto distinct = live::card_positions(cards, 0, type, pieces, {});
        OA_CHECK(distinct == static_cast<int64_t>(size / 3));
        OA_CHECK(
            cards.positions[3 * distinct + 1] == pieces[0].transformed_vertices[0].y / float{fixed}
        );
    }
    // A material retry can remove a newly listed pose. No stale lookup may
    // return that truncated range when the following draw begins.
    live::mark_cards(cards);
    const auto marked = cards.positions.size();
    ++pieces[1].transformed_vertices[0].x;
    OA_CHECK(live::card_positions(cards, 0, type, pieces, {}) >= 0);
    live::unmark_cards(cards);
    OA_CHECK(cards.positions.size() == marked);
    OA_CHECK(cards.poses.empty() && cards.pose_points.empty());
    OA_CHECK(live::card_positions(cards, 0, type, pieces, {}) == static_cast<int64_t>(marked / 3));
    const auto point_capacity = cards.pose_points.capacity();
    const auto slot_capacity = cards.pose_slots.capacity();
    cards.pose_epoch = std::numeric_limits<uint32_t>::max();
    live::clear_cards(cards);
    OA_CHECK(cards.pose_epoch == 1 && cards.positions.empty());
    OA_CHECK(
        cards.pose_points.capacity() == point_capacity &&
        cards.pose_slots.capacity() == slot_capacity
    );
    OA_CHECK(live::card_positions(cards, 0, type, pieces, {}) == 0);

    // Distinct poses exhaust only the bounded lookup memory. Their geometry
    // is still listed, and a completely occupied hash table cannot loop.
    live::clear_cards(cards);
    type.piece_vertices = {0, 128};
    std::array<runtime::PieceState, 1> varied;
    varied[0].transformed_vertices.resize(128);
    for (uint32_t pose = 0; pose < 1200; ++pose) {
        varied[0].transformed_vertices[0].x = static_cast<int32_t>(pose);
        const auto at = live::card_positions(cards, 2, type, varied, {});
        OA_CHECK(at == static_cast<int64_t>(pose) * 128);
        OA_CHECK(cards.positions[3 * at] == pose / float{fixed});
    }
    OA_CHECK(cards.poses.size() <= 1024 && cards.pose_points.size() <= 131072);
    OA_CHECK(cards.pose_slots.size() == 2048 && cards.recent_poses.size() == 1024);
    for (auto& slot : cards.pose_slots)
        slot = {0, 0, cards.pose_epoch};
    varied[0].transformed_vertices[0].x = fixed;
    OA_CHECK(live::card_positions(cards, 3, type, varied, {}) == 1200 * 128);
}

/// Relative posed coordinates keep the old world addition's exact float rounding.
void shared_model_coordinate_rounding() {
    namespace models = oa::formats::objects3d;
    namespace runtime = oa::sim::model_runtime;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    constexpr int32_t maximum = std::numeric_limits<int32_t>::max();
    constexpr int32_t minimum = std::numeric_limits<int32_t>::min();
    constexpr std::array<models::FixedVector3, 7> origins{
        {{0, 0, 0},
         {1, -1, 1},
         {-fixed / 3, fixed / 7, -fixed / 13},
         {fixed * 30000 + 1, -fixed * 20000 + 17, fixed * 25000 - 1},
         {-fixed * 30000 - 1, fixed * 20000 - 17, -fixed * 25000 + 1},
         {maximum, minimum, maximum - fixed},
         {minimum, maximum, minimum + fixed}}
    };
    std::array<runtime::PieceState, 1> pieces;
    pieces[0].transformed_vertices = {
        {0, 0, 0},
        {1, -1, 1},
        {-fixed / 3, fixed / 7, -fixed / 13},
        {fixed * 23 + 1, -fixed * 17 + 17, fixed * 13 - 1},
        {maximum, minimum, minimum},
        {minimum, maximum, maximum}
    };
    live::CardType type;
    type.piece_vertices = {0, static_cast<uint32_t>(pieces[0].transformed_vertices.size())};
    live::CardTypes types;
    for (uint32_t vertex = 0; vertex < type.piece_vertices.back(); ++vertex)
        types.records.insert(types.records.end(), {vertex, 0});
    live::ModelCards cards;
    live::clear_cards(cards);
    cards.piece_frames = {1};
    cards.textures = {0, 0, 1, 1};
    const auto first = live::card_positions(cards, 0, type, pieces, {});
    OA_CHECK(first == 0);
    for (const auto& origin : origins) {
        oa::app::renderer_live_gpu::ModelInstance instance;
        instance.positions = static_cast<uint32_t>(first);
        instance.origin = {
            origin.x / float{fixed}, origin.y / float{fixed}, origin.z / float{fixed}
        };
        cards.instances = {instance};
        for (uint32_t vertex = 0; vertex < pieces[0].transformed_vertices.size(); ++vertex) {
            const auto& point = pieces[0].transformed_vertices[vertex];
            const std::array old_world{
                origin.x / float{fixed} + point.x / float{fixed},
                origin.y / float{fixed} + point.y / float{fixed},
                origin.z / float{fixed} - point.z / float{fixed}
            };
            const auto corner = live::card_corner(types, cards, {}, vertex);
            const std::array shared_world{corner.x, corner.height, corner.z};
            for (std::size_t axis = 0; axis < old_world.size(); ++axis)
                OA_CHECK(
                    std::bit_cast<uint32_t>(old_world[axis]) ==
                    std::bit_cast<uint32_t>(shared_world[axis])
                );
        }
    }
}

/// Whether two lists of floats hold the same bits.
/// @param a a list
/// @param b another as long
/// @return true where every float's bits are the other's
template <std::size_t count>
bool same_bits(const std::array<float, count>& a, const std::array<float, count>& b) {
    return std::bit_cast<std::array<uint32_t, count>>(a) ==
           std::bit_cast<std::array<uint32_t, count>>(b);
}

/// A three-piece model, a body with a turret on it and a barrel on the
/// turret, each piece a few faces of a colour of its own, for the card's
/// placements: the turret and barrel sit off their parents' origins.
struct PlacedModel {
    std::shared_ptr<oa::formats::objects3d::Model> source{};
    oa::present::model::PreparedModel prepared{};

    PlacedModel() {
        namespace models = oa::formats::objects3d;
        namespace drawing = oa::present::model;
        constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
        source = std::make_shared<models::Model>();
        source->objects.resize(3);
        auto& body = source->objects[0];
        body.first_child = 1;
        body.vertices = {
            {-2 * fixed, 0, -2 * fixed},
            {2 * fixed, 0, -2 * fixed},
            {2 * fixed, 0, 2 * fixed},
            {-2 * fixed, 0, 2 * fixed},
            {-2 * fixed, fixed, -2 * fixed},
            {2 * fixed, fixed, -2 * fixed},
            {2 * fixed + fixed / 3, fixed, 2 * fixed},
            {-2 * fixed, fixed + fixed / 7, 2 * fixed}
        };
        body.primitives.resize(5);
        body.primitives[0].vertex_indices = {4, 5, 6, 7};
        body.primitives[1].vertex_indices = {0, 1, 5, 4};
        body.primitives[2].vertex_indices = {1, 2, 6, 5};
        body.primitives[3].vertex_indices = {2, 3, 7, 6};
        body.primitives[4].vertex_indices = {3, 0, 4, 7};
        auto& turret = source->objects[1];
        turret.parent = 0;
        turret.first_child = 2;
        turret.offset_from_parent = {fixed / 3, fixed, -fixed / 5};
        turret.vertices = {
            {-fixed, 0, -fixed}, {fixed, 0, -fixed}, {0, 0, fixed + fixed / 9}, {0, fixed, 0}
        };
        turret.primitives.resize(3);
        turret.primitives[0].vertex_indices = {0, 1, 3};
        turret.primitives[1].vertex_indices = {1, 2, 3};
        turret.primitives[2].vertex_indices = {2, 0, 3};
        auto& barrel = source->objects[2];
        barrel.parent = 1;
        barrel.offset_from_parent = {0, fixed / 2, fixed};
        barrel.vertices = {
            {0, 0, 0}, {fixed / 4, 0, 0}, {fixed / 4, 0, 3 * fixed}, {0, fixed / 4, 3 * fixed}
        };
        barrel.primitives.resize(1);
        barrel.primitives[0].vertex_indices = {0, 1, 2, 3};
        prepared.objects.resize(source->objects.size());
        for (uint32_t object = 0; object < source->objects.size(); ++object)
            for (uint32_t polygon = 0; polygon < source->objects[object].primitives.size();
                 ++polygon) {
                drawing::PreparedPrimitive primitive;
                primitive.source_index = polygon;
                primitive.flags = drawing::primitive_colored;
                primitive.color = static_cast<uint8_t>(60 + object * 8 + polygon);
                prepared.objects[object].primitives.push_back(primitive);
            }
    }
};

/// The card places an instance's type from its pieces' records, built from
/// the pose its transforms were last built from: instances of the type in
/// the same pose share a placement, whatever their poses have done since;
/// another type, or a pose built differently, takes one of its own, after
/// the one before's; an instance never built takes none. A digest alone
/// never shares one; a draw that stops goes back to the placements it began
/// with; joined after another band, a band's records and placements follow
/// that band's, and each corner stays where the card places it.
void card_placement_records() {
    namespace models = oa::formats::objects3d;
    namespace runtime = oa::sim::model_runtime;
    namespace card = oa::present::gpu_world;
    PlacedModel fixture;
    live::CardTypes types;
    std::array<runtime::Instance, 4> instances{};
    for (auto& instance : instances)
        instance = runtime::make_instance(fixture.source);
    const auto type_index = live::card_type(types, instances[0], fixture.prepared);
    OA_CHECK(type_index >= 0);
    if (type_index < 0)
        return;
    const auto& type = types.types[static_cast<std::size_t>(type_index)];
    // The types' vertices: each point's piece and its object's vertex as
    // loaded, x and z negated, in the type's order.
    OA_CHECK(type.first_vertex == 0 && type.piece_vertices.back() == 16);
    OA_CHECK(types.vertices.size() == 16 * card::card_type_vertex_words);
    std::vector<uint32_t> listed;
    card::card_type_vertices(instances[0], listed);
    OA_CHECK(types.vertices == listed);
    live::ModelCards cards;
    live::clear_cards(cards);
    const auto index = static_cast<uint32_t>(type_index);
    // Never built: none.
    OA_CHECK(live::card_placement(cards, index, type, instances[0]) == -1);
    OA_CHECK(cards.piece_records.empty() && cards.placements.empty());
    instances[0].rebuild_transforms({0, 4096, 0});
    instances[1].rebuild_transforms({0, 4096, 0});
    instances[2].pieces()[1].rotation = {0, 9000, -200};
    instances[2].pieces()[2].translation = {0, 0, models::kThreeDoUnitsPerWorldUnit / 2};
    instances[2].rebuild_transforms({200, -7000, 300});
    instances[3].rebuild_transforms({0, 4096, 0});
    // A pose moved since the transforms were built is not the one placed.
    instances[3].pieces()[1].rotation = {0, 1234, 0};
    OA_CHECK(live::card_placement(cards, index, type, instances[0]) == 0);
    OA_CHECK(cards.piece_records.size() == 3 * card::card_piece_words);
    OA_CHECK(live::card_placement(cards, index, type, instances[1]) == 0);
    OA_CHECK(live::card_placement(cards, index, type, instances[3]) == 0);
    OA_CHECK(cards.piece_records.size() == 3 * card::card_piece_words);
    OA_CHECK(live::card_placement(cards, index, type, instances[2]) == 1);
    OA_CHECK(cards.placements.size() == 2 && cards.placed_vertices == 32);
    if (cards.placements.size() != 2)
        return;
    OA_CHECK(cards.placements[1].first_vertex == 16 && cards.placements[1].record == 3);
    // Its records' parents name its own records.
    OA_CHECK(cards.piece_records[3 * card::card_piece_words] == card::card_no_piece);
    OA_CHECK(cards.piece_records[4 * card::card_piece_words] == 3);
    OA_CHECK(cards.piece_records[5 * card::card_piece_words] == 4);
    // Every point through the records lands on its transformed vertex, and
    // each placement's box is its vertices'.
    const auto point_of = [&](const live::ModelCards& frame, uint32_t placement, uint32_t point) {
        live::ModelCards probe = frame;
        oa::app::renderer_live_gpu::ModelInstance instance;
        instance.placement = placement + 1;
        instance.positions = frame.placements[placement].first_vertex;
        instance.position_count = frame.placements[placement].vertex_count;
        probe.instances = {instance};
        return live::card_instance_point(types, probe, 0, point);
    };
    for (uint32_t placement = 0; placement < 2; ++placement) {
        const auto& posed = instances[placement == 0 ? 0 : 2];
        std::array<float, 3> low{
            std::numeric_limits<float>::infinity(),
            std::numeric_limits<float>::infinity(),
            std::numeric_limits<float>::infinity()
        };
        std::array<float, 3> high{-low[0], -low[1], -low[2]};
        uint32_t point = 0;
        for (const auto& piece : posed.pieces())
            for (const auto& vertex : piece.transformed_vertices) {
                constexpr float fixed_scale = models::kThreeDoUnitsPerWorldUnit;
                const std::array expected{
                    vertex.x / fixed_scale, vertex.y / fixed_scale, -(vertex.z / fixed_scale)
                };
                const auto actual = point_of(cards, placement, point++);
                for (std::size_t axis = 0; axis < expected.size(); ++axis) {
                    OA_CHECK(
                        std::bit_cast<uint32_t>(actual[axis]) ==
                        std::bit_cast<uint32_t>(expected[axis])
                    );
                    low[axis] = std::min(low[axis], expected[axis]);
                    high[axis] = std::max(high[axis], expected[axis]);
                }
            }
        OA_CHECK(cards.placements[placement].low == low);
        OA_CHECK(cards.placements[placement].high == high);
    }
    // A matching digest alone never shares a placement: a slot naming the
    // first placement for another pose's digest is passed by.
    live::ModelCards other;
    live::clear_cards(other);
    OA_CHECK(live::card_placement(other, index, type, instances[2]) == 0);
    const auto occupied =
        std::find_if(other.placement_slots.begin(), other.placement_slots.end(), [&](auto& slot) {
            return slot.epoch == other.placement_epoch;
        });
    OA_CHECK(occupied != other.placement_slots.end());
    if (occupied != other.placement_slots.end()) {
        live::ModelCards forged = cards;
        forged.placements.resize(1);
        forged.piece_records.resize(3 * card::card_piece_words);
        forged.placed_vertices = 16;
        const auto slot = std::size_t(occupied - other.placement_slots.begin());
        forged.placement_slots[slot] = {occupied->digest, 0, forged.placement_epoch};
        OA_CHECK(live::card_placement(forged, index, type, instances[2]) == 1);
    }
    // A draw that stops goes back to the placements it began with, and no
    // lookup names one it dropped.
    live::mark_cards(cards);
    instances[1].rebuild_transforms({0, -100, 0});
    OA_CHECK(live::card_placement(cards, index, type, instances[1]) == 2);
    live::unmark_cards(cards);
    OA_CHECK(cards.placements.size() == 2 && cards.placed_vertices == 32);
    OA_CHECK(cards.piece_records.size() == 6 * card::card_piece_words);
    OA_CHECK(live::card_placement(cards, index, type, instances[1]) == 2);
    // A band joined after another: its records' parents, its placements'
    // records and vertices, and its placed instances follow the first's.
    live::ModelCards first_band;
    live::ModelCards second_band;
    live::clear_cards(first_band);
    live::clear_cards(second_band);
    for (auto* band : {&first_band, &second_band}) {
        const auto& posed = instances[band == &first_band ? 0 : 2];
        const auto placement = live::card_placement(*band, index, type, posed);
        OA_CHECK(placement == 0);
        oa::app::renderer_live_gpu::ModelInstance instance;
        instance.corners = type.first_record;
        instance.corner_count = type.record_count;
        instance.positions = 0;
        instance.position_count = 16;
        instance.placement = 1;
        instance.pieces = 0;
        instance.piece_count = 3;
        band->instances.push_back(instance);
        band->piece_frames.assign(3, 0);
    }
    OA_CHECK(live::append_parallel_model_cards(first_band, second_band, 0));
    OA_CHECK(first_band.placements.size() == 2 && first_band.placed_vertices == 32);
    OA_CHECK(first_band.instances.size() == 2);
    if (first_band.instances.size() == 2 && first_band.placements.size() == 2) {
        OA_CHECK(first_band.instances[1].placement == 2);
        OA_CHECK(first_band.instances[1].positions == 16);
        OA_CHECK(first_band.placements[1].record == 3);
        OA_CHECK(first_band.placements[1].first_vertex == 16);
        OA_CHECK(first_band.piece_records[4 * card::card_piece_words] == 3);
        for (uint32_t point = 0; point < 16; ++point) {
            const auto joined = live::card_instance_point(types, first_band, 1, point);
            const auto alone = live::card_instance_point(types, second_band, 0, point);
            OA_CHECK(same_bits(joined, alone));
        }
    }
    // A placement that does not follow the one before is refused.
    second_band.placements[0].first_vertex = 1;
    OA_CHECK(!live::append_parallel_model_cards(first_band, second_band, 0));
}

/// A frame whose card places its units' vertices is the frame the
/// processor's floats give: the same vertices and atlas, the same card
/// draws with the same pick bounds and corners, the same shadows cast and
/// their fade far out, and the same units left to the vertices by a
/// nanolathe's light. Units of a type in the same pose share a placement, a
/// pose that moved since its transforms were built draws as built, a draw
/// with vertices taken before its instance built them again and an instance
/// never built keep the processor's floats, and the Enhanced rotation's
/// transforms place as the ordinary ones.
void placed_models_match_processor_floats() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    namespace camera = oa::app::renderer_live_camera;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    constexpr std::size_t population = 7;
    PlacedModel fixture;
    Fixture battle;
    auto& map = battle.map;
    map.attribute_width = map.attribute_height = 16;
    map.tile_width = map.tile_height = 8;
    map.tile_indices.assign(64, 0);
    map.attributes.resize(256);
    for (std::size_t cell = 0; cell < map.attributes.size(); ++cell)
        map.attributes[cell].height = static_cast<uint8_t>(cell * 5 % 7);
    auto& in = battle.inputs;
    in.right = in.bottom = 256;
    in.sight.mapping = in.sight.line_of_sight = false;
    in.clip_width = in.clip_height = 128;
    OA_CHECK(camera::projection({30, -40, true}, {128, 0, 128, 64, 64, 0.5F}, in.clip_projection));
    in.view_direction = {in.clip_projection[8], in.clip_projection[9], in.clip_projection[10]};
    in.graphics_flags = drawing::graphics_shadows | drawing::graphics_vehicle_shadows;
    // Far out, so that the shadows fade by the size of what casts them.
    in.detail_scale = 0.5F;
    in.nanolathe_lighting = true;
    std::array<runtime::Instance, population> instances{};
    for (auto& instance : instances)
        instance = runtime::make_instance(fixture.source);
    // Two in one pose; two built in another, one of whose poses moved on;
    // one whose vertices were taken before it was built again; one never
    // built; one built with the Enhanced rotation.
    instances[0].rebuild_transforms({0, 4096, 0});
    instances[1].rebuild_transforms({0, 4096, 0});
    for (const std::size_t index : {std::size_t{2}, std::size_t{3}, std::size_t{4}}) {
        instances[index].pieces()[1].rotation = {0, 9000, -200};
        instances[index].pieces()[2].translation = {0, fixed / 3, fixed / 2};
        instances[index].rebuild_transforms({200, -7000, 300});
    }
    instances[3].pieces()[1].rotation = {0, -16000, 0};
    instances[6].pieces()[1].rotation = {300, 21000, 0};
    instances[6].rebuild_transforms({0, 12345, -40}, true);
    std::array<oa::Unit, population> units{};
    std::array<drawing::ModelState, 2> pictures{};
    for (auto& picture : pictures) {
        for (auto* image : {&picture.image, &picture.shadow}) {
            *image = oa::present::create_sprite(10, 8);
            image->sprite.key = 1;
            for (std::size_t pixel = 0; pixel < image->pixels.size(); ++pixel)
                image->pixels[pixel] = pixel % 3 == 0 ? 1 : 2;
        }
    }
    battle.draws.models.resize(population);
    for (std::size_t index = 0; index < population; ++index) {
        auto& unit = units[index];
        unit.id = static_cast<uint16_t>(index + 1);
        unit.position = {
            static_cast<int32_t>(24 + index * 30) * fixed + fixed / 5,
            static_cast<int32_t>(index % 3) * fixed,
            static_cast<int32_t>(30 + index * 47 % 190) * fixed - fixed / 7
        };
        auto& draw = battle.draws.models[index];
        draw.model.unit = &unit;
        draw.model.instance = &instances[index];
        draw.model.prepared = &fixture.prepared;
        draw.model.state = &pictures[index % pictures.size()];
        draw.plan.linked.drawn = true;
        draw.plan.model.from_image = true;
    }
    units[2].flags = OA_UNIT_FLAG_BUILDING;
    auto& snapshot = battle.draws.models[4];
    for (const auto& piece : instances[4].pieces())
        snapshot.shown_vertices.push_back(piece.transformed_vertices);
    instances[4].pieces()[2].translation.z += fixed;
    instances[4].rebuild_transforms({200, -7000, 300});
    // A nanolathe's light beside the last unit.
    battle.draws.spatial_particles.push_back(
        {{units[6].position.x + 3 * fixed, units[6].position.y + fixed, units[6].position.z},
         {200, 220, 90},
         true}
    );
    std::array<live::Scene, 3> scenes;
    in.models_on_card = true;
    in.models_placed_on_card = false;
    OA_CHECK(live::build(in, scenes[1], battle.error));
    in.models_placed_on_card = true;
    OA_CHECK(live::build(in, scenes[2], battle.error));
    const auto& floats = scenes[1];
    const auto& placed = scenes[2];
    OA_CHECK(floats.cards.placements.empty() && floats.cards.piece_records.empty());
    OA_CHECK(card_points(floats.cards) == floats.cards.positions.size() / 3);
    // Units 0 and 1 share one placement, 2 and 3 another, 6 its own, though
    // its light leaves its surface to the vertices; 4 and 5 keep the
    // processor's floats.
    OA_CHECK(placed.cards.placements.size() == 3);
    OA_CHECK(placed.cards.instances.size() == population);
    OA_CHECK(floats.cards.instances.size() == population);
    std::size_t placed_count = 0;
    for (const auto& instance : placed.cards.instances)
        placed_count += instance.placement != 0;
    OA_CHECK(placed_count == 5);
    OA_CHECK(placed.cards.positions.size() == 2 * 16 * 3);
    OA_CHECK(placed.shadow_count > 0 && !placed.cards.casts.empty());
    // The lit unit is drawn in the vertices on either path.
    OA_CHECK(placed.cards.units.size() == population - 1);
    OA_CHECK(floats.cards.units.size() == population - 1);
    OA_CHECK(same_frame(placed, floats));
    OA_CHECK(placed.model_count == floats.model_count);
    OA_CHECK(placed.shadow_count == floats.shadow_count);
    OA_CHECK(placed.cards.casts.size() == floats.cards.casts.size());
    if (placed.cards.casts.size() == floats.cards.casts.size() && !placed.cards.casts.empty())
        OA_CHECK(
            std::memcmp(
                placed.cards.casts.data(),
                floats.cards.casts.data(),
                placed.cards.casts.size() * sizeof(placed.cards.casts[0])
            ) == 0
        );
    OA_CHECK(placed.cards.units.size() == floats.cards.units.size());
    for (std::size_t at = 0; at < std::min(placed.cards.units.size(), floats.cards.units.size());
         ++at) {
        const auto& a = placed.cards.units[at];
        const auto& b = floats.cards.units[at];
        OA_CHECK(
            a.unit_id == b.unit_id && a.vertex == b.vertex && a.instance == b.instance &&
            a.type == b.type && a.index_count == b.index_count && a.listed == b.listed &&
            a.bounded == b.bounded
        );
        OA_CHECK(
            std::bit_cast<uint32_t>(a.left) == std::bit_cast<uint32_t>(b.left) &&
            std::bit_cast<uint32_t>(a.top) == std::bit_cast<uint32_t>(b.top) &&
            std::bit_cast<uint32_t>(a.right) == std::bit_cast<uint32_t>(b.right) &&
            std::bit_cast<uint32_t>(a.bottom) == std::bit_cast<uint32_t>(b.bottom)
        );
        std::vector<uint32_t> corners;
        live::card_unit_corners(placed.card_types, placed.cards, a, corners);
        for (const uint32_t corner : corners) {
            const auto x = live::card_corner(placed.card_types, placed.cards, a, corner);
            const auto y = live::card_corner(floats.card_types, floats.cards, b, corner);
            OA_CHECK(same_bits(
                std::array{x.x, x.height, x.z, x.u, x.v}, std::array{y.x, y.height, y.z, y.u, y.v}
            ));
        }
    }
    for (std::size_t at = 0;
         at < std::min(placed.cards.instances.size(), floats.cards.instances.size());
         ++at) {
        const auto& a = placed.cards.instances[at];
        const auto& b = floats.cards.instances[at];
        OA_CHECK(
            a.corners == b.corners && a.corner_count == b.corner_count &&
            a.position_count == b.position_count && a.pieces == b.pieces &&
            a.piece_count == b.piece_count && a.textures == b.textures &&
            a.brightness == b.brightness && a.origin == b.origin && b.placement == 0
        );
        for (uint32_t point = 0; point < a.position_count; ++point)
            OA_CHECK(same_bits(
                live::card_instance_point(
                    placed.card_types, placed.cards, static_cast<uint32_t>(at), point
                ),
                live::card_instance_point(
                    floats.card_types, floats.cards, static_cast<uint32_t>(at), point
                )
            ));
    }
    // Without shadows, which the vertices draw as pictures, the placed
    // frame is the vertices' too.
    in.graphics_flags = 0;
    in.models_on_card = false;
    OA_CHECK(live::build(in, scenes[0], battle.error));
    in.models_on_card = true;
    OA_CHECK(live::build(in, scenes[2], battle.error));
    OA_CHECK(scenes[2].cards.placements.size() == 3);
    OA_CHECK(same_on_card(scenes[2], scenes[0], in));
}

/// A listed draw keeps exact world corners for every face of the pieces it
/// draws, turned away or not, and pick bounds over those pieces' vertices.
void indexed_model_vertex_projection() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    constexpr float fixed_scale = static_cast<float>(fixed);
    constexpr uint32_t population = 2;
    Fixture battle;
    auto& in = battle.inputs;
    in.sight.mapping = in.sight.line_of_sight = false;
    in.clip_width = in.clip_height = 128;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(3);
    auto& body = source->objects[0];
    body.first_child = 1;
    body.vertices = {
        {0, 0, 0},
        {4 * fixed + 1, 0, 0},
        {4 * fixed, 0, 4 * fixed - 1},
        {0, 0, 4 * fixed},
        {100 * fixed, 0, 100 * fixed},
        {-100 * fixed, 0, -80 * fixed}
    };
    body.primitives.resize(4);
    body.primitives[0].vertex_indices = {0, 1, 2, 3};
    body.primitives[1].vertex_indices = {0, 2, 3};
    body.primitives[2].vertex_indices = {0, 3, 4};
    body.primitives[3].vertex_indices = {0, 5, 1, 2};
    auto& child = source->objects[1];
    child.parent = 0;
    child.next_sibling = 2;
    child.offset_from_parent = {2 * fixed, fixed / 3, fixed};
    child.vertices = {{0, 0, 0}, {2 * fixed, 0, 0}, {2 * fixed, 0, 2 * fixed}, {0, 0, 2 * fixed}};
    child.primitives.resize(2);
    child.primitives[0].vertex_indices = {0, 1, 2, 3};
    child.primitives[1].vertex_indices = {0, 2, 3};
    auto& hidden = source->objects[2];
    hidden.parent = 0;
    hidden.vertices = {
        {-200 * fixed, 0, -200 * fixed},
        {200 * fixed, 0, -200 * fixed},
        {200 * fixed, 0, 200 * fixed}
    };
    hidden.primitives.resize(1);
    hidden.primitives[0].vertex_indices = {0, 1, 2};
    drawing::PreparedModel prepared;
    prepared.objects.resize(source->objects.size());
    for (uint32_t object = 0; object < source->objects.size(); ++object)
        for (uint32_t polygon = 0; polygon < source->objects[object].primitives.size(); ++polygon) {
            drawing::PreparedPrimitive primitive;
            primitive.source_index = polygon;
            primitive.flags = drawing::primitive_colored;
            primitive.color = static_cast<uint8_t>(40 + object * 4 + polygon);
            prepared.objects[object].primitives.push_back(primitive);
        }
    // This quad has valid indices but no readable texture. Its distant
    // corner must not enlarge the pick's bounds.
    prepared.objects[0].primitives[3].flags = 0;
    auto instance = runtime::make_instance(source);
    instance.rebuild_transforms({});
    for (auto& piece : instance.pieces())
        if (piece.object_index == 2)
            piece.flags = 0;
    const auto& posed_body = instance.pieces()[0].transformed_vertices;
    const std::array first{
        std::array{posed_body[0].x / fixed_scale, 0.0F, -posed_body[0].z / fixed_scale},
        std::array{posed_body[1].x / fixed_scale, 0.0F, -posed_body[1].z / fixed_scale},
        std::array{posed_body[2].x / fixed_scale, 0.0F, -posed_body[2].z / fixed_scale}
    };
    const float normal_y = (first[0][2] - first[1][2]) * (first[0][0] + first[1][0]) +
                           (first[1][2] - first[2][2]) * (first[1][0] + first[2][0]) +
                           (first[2][2] - first[0][2]) * (first[2][0] + first[0][0]);
    OA_CHECK(normal_y != 0);
    in.view_direction = {0, normal_y < 0 ? 1.0F : -1.0F, 0};
    std::array<oa::Unit, population> units{};
    battle.draws.models.resize(population);
    for (uint32_t index = 0; index < population; ++index) {
        units[index].id = static_cast<uint16_t>(index + 1);
        auto& draw = battle.draws.models[index];
        draw.model.unit = &units[index];
        draw.model.instance = &instance;
        draw.model.prepared = &prepared;
        draw.plan.linked.drawn = true;
    }
    constexpr std::array<models::FixedVector3, 4> origins{
        {{8 * fixed + 1, fixed / 7, 8 * fixed - 1},
         {8 * fixed + fixed / 3, -fixed / 9, 9 * fixed + fixed / 13},
         {30000 * fixed + 1, -20000 * fixed + 17, 25000 * fixed - 1},
         {-30000 * fixed - 1, 20000 * fixed - 17, -25000 * fixed + 1}}
    };
    std::array<live::Scene, 2> scenes;
    for (const auto& origin : origins)
        for (const bool sliver : {false, true}) {
            units[0].position = {origin.x, origin.y, origin.z};
            units[1].position = {origin.x + fixed / 3, origin.y - fixed / 7, origin.z + fixed / 5};
            const float x = origin.x / fixed_scale;
            const float y = origin.y / fixed_scale;
            const float z = origin.z / fixed_scale;
            in.clip_projection = {
                1, 0, 0, 32 - x, 0, -0.5F, 1, 32 - (z - y * 0.5F), 0, -0.001F, 0, 0.5F
            };
            if (sliver)
                std::copy_n(in.clip_projection.begin(), 4, in.clip_projection.begin() + 4);
            auto& changed = battle.draws.models[1];
            changed.shown_vertices.clear();
            if (sliver) {
                for (const auto& piece : instance.pieces())
                    changed.shown_vertices.push_back(piece.transformed_vertices);
                changed.shown_vertices[1][1].x += fixed / 11;
            }
            in.models_on_card = false;
            OA_CHECK(live::build(in, scenes[0], battle.error));
            in.models_on_card = true;
            OA_CHECK(live::build(in, scenes[1], battle.error));
            OA_CHECK(scenes[1].cards.units.size() == population);
            OA_CHECK(same_on_card(scenes[1], scenes[0], in));
            for (const auto& drawn : scenes[1].cards.units) {
                OA_CHECK(drawn.unit_id > 0 && drawn.unit_id <= population);
                if (drawn.unit_id == 0 || drawn.unit_id > population)
                    continue;
                const auto& draw = battle.draws.models[drawn.unit_id - 1];
                const auto position = draw.shown_position.value_or(draw.model.unit->position);
                const std::array place{
                    position.x / fixed_scale, position.y / fixed_scale, position.z / fixed_scale
                };
                std::vector<std::array<float, 3>> expected;
                std::array bounds{
                    std::numeric_limits<float>::infinity(),
                    std::numeric_limits<float>::infinity(),
                    -std::numeric_limits<float>::infinity(),
                    -std::numeric_limits<float>::infinity()
                };
                uint32_t back_faces{}, missing_frames{}, hidden_pieces{};
                const auto pieces = draw.model.instance->pieces();
                const auto& p = in.clip_projection;
                for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
                    if ((pieces[piece].flags &
                         static_cast<uint16_t>(runtime::PieceFlag::visible)) == 0) {
                        ++hidden_pieces;
                        continue;
                    }
                    const auto& points = piece < draw.shown_vertices.size()
                                             ? draw.shown_vertices[piece]
                                             : pieces[piece].transformed_vertices;
                    const auto at = [&](const models::FixedVector3& point) {
                        return std::array<float, 3>{
                            place[0] + point.x / fixed_scale,
                            place[1] + point.y / fixed_scale,
                            place[2] - point.z / fixed_scale
                        };
                    };
                    const auto object = pieces[piece].object_index;
                    bool drawn_piece = false;
                    for (const auto& primitive : prepared.objects[object].primitives) {
                        if ((primitive.flags & drawing::primitive_colored) == 0 &&
                            primitive.frame == nullptr) {
                            ++missing_frames;
                            continue;
                        }
                        drawn_piece = true;
                        const auto& indices = source->objects[object]
                                                  .primitives[primitive.source_index]
                                                  .vertex_indices;
                        std::vector<std::array<float, 3>> corners;
                        for (const auto index : indices)
                            corners.push_back(at(points[index]));
                        std::array<float, 3> normal{};
                        for (std::size_t index = 0; index < corners.size(); ++index) {
                            const auto& a = corners[index];
                            const auto& b = corners[(index + 1) % corners.size()];
                            normal[0] += (a[1] - b[1]) * (a[2] + b[2]);
                            normal[1] += (a[2] - b[2]) * (a[0] + b[0]);
                            normal[2] += (a[0] - b[0]) * (a[1] + b[1]);
                        }
                        // The card draws a face turned away too, and culls it.
                        back_faces += normal[0] * in.view_direction[0] +
                                          normal[1] * in.view_direction[1] +
                                          normal[2] * in.view_direction[2] >=
                                      0;
                        for (std::size_t fan = 1; fan + 1 < corners.size(); ++fan)
                            for (const auto corner : {std::size_t{0}, fan, fan + 1})
                                expected.push_back(corners[corner]);
                    }
                    // The pick's bounds take every vertex of a piece it draws.
                    if (drawn_piece)
                        for (const auto& point : points) {
                            const auto corner = at(point);
                            const float across =
                                p[0] * corner[0] + p[1] * corner[1] + p[2] * corner[2] + p[3];
                            const float down =
                                p[4] * corner[0] + p[5] * corner[1] + p[6] * corner[2] + p[7];
                            bounds = {
                                std::min(bounds[0], across),
                                std::min(bounds[1], down),
                                std::max(bounds[2], across),
                                std::max(bounds[3], down)
                            };
                        }
                }
                OA_CHECK(back_faces > 0 && missing_frames == 1 && hidden_pieces == 1);
                OA_CHECK(drawn.listed && drawn.bounded);
                OA_CHECK(expected.size() == drawn.index_count);
                OA_CHECK(drawn.left == bounds[0] && drawn.top == bounds[1]);
                OA_CHECK(drawn.right == bounds[2] && drawn.bottom == bounds[3]);
                std::vector<uint32_t> listed;
                live::card_unit_corners(scenes[1].card_types, scenes[1].cards, drawn, listed);
                OA_CHECK(listed.size() == expected.size());
                for (std::size_t corner = 0; corner < std::min(expected.size(), listed.size());
                     ++corner) {
                    const auto actual = live::card_corner(
                        scenes[1].card_types, scenes[1].cards, drawn, listed[corner]
                    );
                    const std::array corner_position{actual.x, actual.height, actual.z};
                    for (std::size_t axis = 0; axis < corner_position.size(); ++axis)
                        OA_CHECK(
                            std::bit_cast<uint32_t>(corner_position[axis]) ==
                            std::bit_cast<uint32_t>(expected[corner][axis])
                        );
                }
            }
        }
}

/// A high indexed vertex retains exact geometry outside the reusable prefix.
void high_indexed_model_vertex_projection() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    constexpr float fixed_scale = static_cast<float>(fixed);
    constexpr uint16_t high_vertex = 33000;
    Fixture battle;
    auto& in = battle.inputs;
    in.sight.mapping = in.sight.line_of_sight = false;
    in.clip_width = in.clip_height = 128;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    auto& object = source->objects[0];
    object.vertices.resize(high_vertex + 1);
    object.vertices[1].x = 4 * fixed + 1;
    object.vertices[high_vertex].z = 4 * fixed - 1;
    object.primitives.resize(2);
    object.primitives[0].vertex_indices = {0, 1, high_vertex};
    object.primitives[1].vertex_indices = {0, high_vertex, 1};
    drawing::PreparedModel prepared;
    prepared.objects.resize(1);
    for (uint32_t polygon = 0; polygon < object.primitives.size(); ++polygon) {
        drawing::PreparedPrimitive primitive;
        primitive.source_index = polygon;
        primitive.flags = drawing::primitive_colored;
        primitive.color = static_cast<uint8_t>(40 + polygon);
        prepared.objects[0].primitives.push_back(primitive);
    }
    auto instance = runtime::make_instance(source);
    instance.rebuild_transforms({});
    oa::Unit unit{};
    unit.id = 7;
    unit.position = {30000 * fixed + 1, -fixed / 3, -25000 * fixed + 1};
    const std::array origin{
        unit.position.x / fixed_scale, unit.position.y / fixed_scale, unit.position.z / fixed_scale
    };
    in.clip_projection = {
        1,
        0,
        0,
        32 - origin[0],
        0,
        -0.5F,
        1,
        32 - (origin[2] - origin[1] * 0.5F),
        0,
        -0.001F,
        0,
        0.5F
    };
    battle.draws.models.resize(1);
    auto& draw = battle.draws.models[0];
    draw.model.unit = &unit;
    draw.model.instance = &instance;
    draw.model.prepared = &prepared;
    draw.plan.linked.drawn = true;
    live::Scene expanded;
    OA_CHECK(live::build(in, expanded, battle.error));
    in.models_on_card = true;
    OA_CHECK(live::build(in, battle.scene, battle.error));
    OA_CHECK(same_on_card(battle.scene, expanded, in));
    OA_CHECK(battle.scene.cards.units.size() == 1);
    if (battle.scene.cards.units.empty())
        return;
    const auto& drawn = battle.scene.cards.units[0];
    constexpr std::array<uint16_t, 6> indices{0, 1, high_vertex, 0, high_vertex, 1};
    OA_CHECK(drawn.index_count == indices.size() && drawn.bounded);
    std::vector<uint32_t> listed;
    live::card_unit_corners(battle.scene.card_types, battle.scene.cards, drawn, listed);
    OA_CHECK(listed.size() == indices.size());
    std::array bounds{
        std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity()
    };
    for (std::size_t index = 0; index < std::min(indices.size(), listed.size()); ++index) {
        const auto& point = instance.pieces()[0].transformed_vertices[indices[index]];
        const std::array expected{
            origin[0] + point.x / fixed_scale,
            origin[1] + point.y / fixed_scale,
            origin[2] - point.z / fixed_scale
        };
        const auto corner =
            live::card_corner(battle.scene.card_types, battle.scene.cards, drawn, listed[index]);
        const std::array actual{corner.x, corner.height, corner.z};
        for (std::size_t axis = 0; axis < actual.size(); ++axis)
            OA_CHECK(
                std::bit_cast<uint32_t>(actual[axis]) == std::bit_cast<uint32_t>(expected[axis])
            );
        const auto& p = in.clip_projection;
        const float x = p[0] * expected[0] + p[1] * expected[1] + p[2] * expected[2] + p[3];
        const float y = p[4] * expected[0] + p[5] * expected[1] + p[6] * expected[2] + p[7];
        bounds = {
            std::min(bounds[0], x),
            std::min(bounds[1], y),
            std::max(bounds[2], x),
            std::max(bounds[3], y)
        };
    }
    OA_CHECK(drawn.left == bounds[0] && drawn.top == bounds[1]);
    OA_CHECK(drawn.right == bounds[2] && drawn.bottom == bounds[3]);
}

/// A battle with its models on the card draws what its vertices draw,
/// frame after frame, on any number of drawing threads: each card draw's
/// triangles, where they fall among the frame's vertices, are the
/// vertices its model would have listed, in their order, with the same
/// atlas places, and the atlas is packed alike. The models show textures
/// by team, animated textures on their first and running frames, colours,
/// walls of the image key, faces turned away and pieces hidden and moving;
/// a model under construction, cloaked, shaded as a building or lit by a
/// nanolathe particle stays in the vertices, and a feature is drawn on the
/// card for no unit. New colours and frames stop the models pass for the
/// thread building the frame to finish.
void models_on_card() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    Fixture battle;
    auto& map = battle.map;
    map.attribute_width = map.attribute_height = 16;
    map.tile_width = map.tile_height = 8;
    map.tile_indices.assign(64, 0);
    map.attributes.resize(256);
    for (std::size_t i = 0; i < map.attributes.size(); ++i)
        map.attributes[i].height = static_cast<uint8_t>((i * 5 % 11) * 2);
    auto& in = battle.inputs;
    in.right = in.bottom = 256;
    in.sight.mapping = in.sight.line_of_sight = false;
    in.view_direction = {0.25F, 1, 0.5F};
    in.clip_projection = {1, 0, 0.1F, 0, 0, -0.5F, 1, 0, 0, 1, 0.5F, 0};
    in.clip_width = in.clip_height = 256;
    std::vector<uint8_t> shades(32 * 256);
    for (std::size_t at = 0; at < shades.size(); ++at)
        shades[at] = static_cast<uint8_t>(at % 256);
    in.shade_table = shades;
    in.policy.light = {0, -1, 0.5F};
    in.policy.light_scale = 16;
    in.graphics_flags = drawing::graphics_shading;
    in.team_colors[1] = 1;
    // A body with a turret on it and a hidden piece: a team texture, an
    // animated texture and a fixed frame on four corners, colours on three
    // to six, a wall of the image key, a face turned away, a selection
    // primitive, a line and a textured triangle that draws nothing.
    auto source = std::make_shared<models::Model>();
    source->objects.resize(3);
    auto& body = source->objects[0];
    body.first_child = 1;
    body.selection_primitive = 5;
    body.vertices = {
        {0, 0, 0},
        {6 * fixed, 0, 0},
        {6 * fixed, 0, 4 * fixed},
        {0, 0, 4 * fixed},
        {0, 3 * fixed, 0},
        {6 * fixed, 3 * fixed, 0},
        {3 * fixed, 5 * fixed, 2 * fixed}
    };
    body.primitives.resize(8);
    body.primitives[0].vertex_indices = {4, 5, 1, 0};
    body.primitives[1].vertex_indices = {0, 1, 2};
    body.primitives[2].vertex_indices = {4, 6, 5, 1, 0};
    body.primitives[3].vertex_indices = {3, 2, 1, 0};
    body.primitives[4].vertex_indices = {0, 1, 6};
    body.primitives[5].vertex_indices = {0, 2, 4};
    body.primitives[6].vertex_indices = {0, 1};
    body.primitives[7].vertex_indices = {1, 5, 6};
    auto& turret = source->objects[1];
    turret.parent = 0;
    turret.next_sibling = 2;
    turret.offset_from_parent = {2 * fixed, 3 * fixed, fixed};
    turret.vertices = {
        {0, 0, 0},
        {2 * fixed, 0, 0},
        {2 * fixed, 2 * fixed, 0},
        {0, 2 * fixed, 0},
        {fixed, 3 * fixed, fixed},
        {-fixed, fixed, 2 * fixed}
    };
    turret.primitives.resize(3);
    turret.primitives[0].vertex_indices = {0, 1, 2, 3};
    turret.primitives[1].vertex_indices = {3, 2, 1, 0};
    turret.primitives[2].vertex_indices = {0, 3, 4, 5, 2, 1};
    auto& hidden = source->objects[2];
    hidden.parent = 0;
    hidden.vertices = {{0, 0, 0}, {fixed, 0, 0}, {0, fixed, 0}};
    hidden.primitives.resize(1);
    hidden.primitives[0].vertex_indices = {0, 1, 2};
    std::array<uint8_t, 32> pixels{};
    for (std::size_t at = 0; at < pixels.size(); ++at)
        pixels[at] = static_cast<uint8_t>(at % 3 == 0 ? ground_index : alternate_index + at % 2);
    drawing::TextureSequence team_frames;
    drawing::TextureSequence animated;
    for (auto* frames : {&team_frames, &animated}) {
        frames->frames.resize(3);
        for (std::size_t frame = 0; frame < frames->frames.size(); ++frame) {
            auto& sprite = frames->frames[frame];
            sprite.width = static_cast<uint16_t>(2 + frame);
            sprite.height = 2;
            sprite.encoding = OA_SPRITE_RAW;
            sprite.data = pixels.data() + frame * 4 + (frames == &animated ? 12 : 0);
        }
    }
    drawing::TextureSequence fixed_frames;
    fixed_frames.frames.resize(1);
    auto& fixed_frame = fixed_frames.frames[0];
    fixed_frame.width = 3;
    fixed_frame.height = 3;
    fixed_frame.encoding = OA_SPRITE_RAW;
    fixed_frame.data = pixels.data() + 1;
    const oa::formats::gaf::Sequence sequence{};
    drawing::PreparedModel prepared;
    prepared.objects.resize(3);
    const auto colour = [](uint32_t index, uint8_t color) {
        drawing::PreparedPrimitive primitive;
        primitive.source_index = index;
        primitive.flags = drawing::primitive_colored;
        primitive.color = color;
        return primitive;
    };
    auto& body_primitives = prepared.objects[0].primitives;
    body_primitives.resize(1);
    body_primitives[0].source_index = 0;
    body_primitives[0].flags = drawing::primitive_animated | drawing::primitive_team;
    body_primitives[0].texture = &team_frames;
    body_primitives.push_back(colour(1, 40));
    body_primitives.push_back(colour(2, 41));
    body_primitives.push_back(colour(3, 42));
    body_primitives.push_back(colour(4, drawing::image_key));
    body_primitives.push_back(colour(5, 43));
    body_primitives.push_back(colour(6, 44));
    drawing::PreparedPrimitive triangle;
    triangle.source_index = 7;
    triangle.frame = &fixed_frame;
    body_primitives.push_back(triangle);
    auto& turret_primitives = prepared.objects[1].primitives;
    turret_primitives.resize(2);
    turret_primitives[0].source_index = 0;
    turret_primitives[0].flags = drawing::primitive_animated;
    turret_primitives[0].texture = &animated;
    turret_primitives[0].cursor.sequence = &sequence;
    turret_primitives[0].cursor.frame_index = 1;
    turret_primitives[1].source_index = 1;
    turret_primitives[1].frame = &fixed_frame;
    turret_primitives.push_back(colour(2, 45));
    prepared.objects[2].primitives.push_back(colour(0, 46));
    // A small craft of one coloured triangle.
    auto craft_source = std::make_shared<models::Model>();
    craft_source->objects.resize(1);
    craft_source->objects[0].vertices = {{0, 0, 0}, {3 * fixed, 0, 0}, {0, 0, 3 * fixed}};
    craft_source->objects[0].primitives.resize(1);
    craft_source->objects[0].primitives[0].vertex_indices = {0, 1, 2};
    drawing::PreparedModel craft_prepared;
    craft_prepared.objects.resize(1);
    craft_prepared.objects[0].primitives.push_back(colour(0, 47));
    constexpr std::size_t unit_count = 40;
    std::vector<runtime::Instance> instances;
    for (std::size_t index = 0; index < unit_count; ++index)
        instances.push_back(runtime::make_instance(index % 5 == 4 ? craft_source : source));
    drawing::ModelState pictured{};
    pictured.image = oa::present::create_sprite(8, 8);
    std::vector<oa::Unit> units(unit_count);
    battle.draws.models.resize(unit_count);
    battle.draws.stand_ins.resize(1);
    for (std::size_t index = 0; index < unit_count; ++index) {
        auto& unit = units[index];
        unit.id = static_cast<uint16_t>(index + 1);
        unit.owner_index = static_cast<uint8_t>(index % 2);
        unit.position = {
            static_cast<int32_t>(16 + index * 37 % 220) * fixed,
            static_cast<int32_t>(index % 3) * fixed,
            static_cast<int32_t>(20 + index * 53 % 210) * fixed
        };
        auto& instance = instances[index];
        if (index % 5 != 4) {
            auto& piece = instance.pieces()[1];
            piece.rotation.xz = static_cast<int16_t>(index * 2300);
            if (index % 3 == 0)
                piece.flags &=
                    static_cast<uint16_t>(~static_cast<uint16_t>(runtime::PieceFlag::cached));
            instance.pieces()[2].flags &=
                static_cast<uint16_t>(~static_cast<uint16_t>(runtime::PieceFlag::visible));
        }
        instance.rebuild_transforms({0, static_cast<int16_t>(index * 4100), 0});
        auto& draw = battle.draws.models[index];
        draw.model.unit = &unit;
        draw.model.instance = &instance;
        draw.model.prepared = index % 5 == 4 ? &craft_prepared : &prepared;
        draw.plan.linked.drawn = true;
        if (index % 2 == 0) {
            draw.model.state = &pictured;
            draw.plan.model.from_image = true;
        }
        switch (index % 8) {
        case 1:
            unit.state_flags = OA_UNIT_STATE_CLOAKED;
            break;
        case 3:
            unit.build_remaining = 0.4F;
            break;
        case 6:
            unit.flags = OA_UNIT_FLAG_BUILDING;
            break;
        default:
            break;
        }
    }
    // A 3D feature, drawn for no unit.
    battle.draws.stand_ins[0] = units[10];
    battle.draws.stand_ins[0].id = 0;
    battle.draws.models[10].stand_in = 0;
    battle.draws.models[10].on_map = true;
    oa::platform::job_pool::Pool pool(4);
    std::array<live::Scene, 3> scenes{};
    for (int32_t frame = 0; frame < 5; ++frame) {
        // A new colour, the running frame stepped, units on the move, a
        // nanolathe particle beside one of them.
        if (frame == 2)
            battle.palette[41 * oa::palette_entry_bytes] = 200;
        turret_primitives[0].cursor.frame_index = static_cast<uint16_t>(frame % 3);
        for (auto& unit : units)
            unit.position.x += fixed / 3;
        battle.draws.spatial_particles.clear();
        battle.draws.spatial_particles.push_back(
            {{units[frame + 12].position.x + fixed, 4 * fixed, units[frame + 12].position.z},
             {90, 255, 90},
             true}
        );
        in.models_on_card = false;
        in.pool = nullptr;
        OA_CHECK(live::build(in, scenes[0], battle.error));
        in.models_on_card = true;
        OA_CHECK(live::build(in, scenes[1], battle.error));
        in.pool = &pool;
        OA_CHECK(live::build(in, scenes[2], battle.error));
        OA_CHECK(scenes[0].cards.units.empty());
        OA_CHECK(scenes[1].cards.units.size() > unit_count / 3);
        OA_CHECK(!scenes[1].unit_ranges.empty());
        OA_CHECK(!scenes[1].translucent_ranges.empty());
        OA_CHECK(
            std::any_of(
                scenes[1].cards.units.begin(),
                scenes[1].cards.units.end(),
                [](const live::CardUnit& drawn) {
                    return drawn.unit_id == 0 && drawn.index_count != 0;
                }
            )
        );
        check_deferred_image_draw(in, pictured);
        for (std::size_t scene = 1; scene < scenes.size(); ++scene)
            OA_CHECK(same_on_card(scenes[scene], scenes[0], in));
    }
    // The types are kept from frame to frame, the frame's draws are not.
    OA_CHECK(scenes[1].card_types.types.size() == 2);
    const auto revision = scenes[1].card_types.revision;
    OA_CHECK(revision != 0 && revision != scenes[2].card_types.revision);
    OA_CHECK(live::build(in, scenes[1], battle.error));
    OA_CHECK(scenes[1].card_types.revision == revision);
}

/// Projected detail follows the presented animated hull and zoom, keeps
/// near geometry exact and never replaces hidden/cloaked/unfinished units.
void projected_unit_detail() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    Fixture battle;
    battle.inputs.sight.mapping = battle.inputs.sight.line_of_sight = false;
    battle.inputs.clip_width = battle.inputs.clip_height = 128;
    battle.inputs.clip_projection = {1, 0, 0, 0, 0, -0.5F, 1, 0, 0, -0.001F, 0, 0.5F};
    battle.inputs.owner_colors[0] = {255, 128, 32};
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    source->objects[0].vertices = {{0, 0, 0}, {4 * fixed, 0, 0}, {0, 0, 4 * fixed}};
    source->objects[0].primitives.resize(1);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2};
    drawing::PreparedModel prepared;
    prepared.objects.resize(1);
    prepared.objects[0].primitives.push_back({});
    prepared.objects[0].primitives[0].flags = drawing::primitive_colored;
    prepared.objects[0].primitives[0].color = ground_index;
    auto instance = runtime::make_instance(source);
    instance.rebuild_transforms({});
    oa::Unit unit{};
    unit.id = 7;
    unit.position = {16 * fixed, 0, 16 * fixed};
    battle.draws.models.resize(1);
    auto& draw = battle.draws.models[0];
    draw.model.unit = &unit;
    draw.model.instance = &instance;
    draw.model.prepared = &prepared;
    draw.plan.linked.drawn = true;
    live::Scene full;
    OA_CHECK(live::build(battle.inputs, full, battle.error));
    battle.inputs.unit_marker_pixels = 5;
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(battle.scene.unit_detail.size() == 1);
    if (battle.scene.unit_detail.size() != 1)
        return;
    OA_CHECK(battle.scene.unit_detail_active && battle.scene.unit_detail[0].marker);
    OA_CHECK(battle.scene.unit_ranges.size() == 1);
    OA_CHECK(battle.scene.unit_ranges[0].unit_id == unit.id);
    OA_CHECK(battle.scene.unit_ranges[0].vertex_count == 6);
    const auto first = battle.scene.unit_ranges[0].first_vertex;
    OA_CHECK(triangle_color(battle.scene, first) == (std::array<uint8_t, 4>{255, 128, 32, 255}));
    const auto& p = battle.inputs.clip_projection;
    float left = 128, top = 128, right{}, bottom{};
    for (std::size_t index = first; index < first + 6; ++index) {
        const auto& vertex = battle.scene.vertices[index];
        const float x = p[0] * vertex.x + p[1] * vertex.height + p[2] * vertex.z + p[3];
        const float y = p[4] * vertex.x + p[5] * vertex.height + p[6] * vertex.z + p[7];
        left = std::min(left, x);
        right = std::max(right, x);
        top = std::min(top, y);
        bottom = std::max(bottom, y);
    }
    OA_CHECK(std::abs(right - left - 5) < tolerance);
    OA_CHECK(std::abs(bottom - top - 5) < tolerance);
    // A zoomed-in hull keeps the exact complete draw/atlas/ranges.
    battle.inputs.clip_projection[0] *= 4;
    battle.inputs.clip_projection[5] *= 4;
    battle.inputs.clip_projection[6] *= 4;
    battle.inputs.unit_marker_pixels = 0;
    live::Scene near_full;
    OA_CHECK(live::build(battle.inputs, near_full, battle.error));
    battle.inputs.unit_marker_pixels = 5;
    live::Scene near;
    OA_CHECK(live::build(battle.inputs, near, battle.error));
    OA_CHECK(near.unit_detail_active && !near.unit_detail[0].marker);
    OA_CHECK(same_frame(near_full, near));
    // The actual interpolated extended piece prevents a static-footprint
    // estimate from turning a large animated model into a tiny marker.
    battle.inputs.clip_projection[0] /= 4;
    battle.inputs.clip_projection[5] /= 4;
    battle.inputs.clip_projection[6] /= 4;
    draw.shown_vertices = {instance.pieces()[0].transformed_vertices};
    draw.shown_vertices[0][1].x = -20 * fixed;
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(!battle.scene.unit_detail[0].marker);
    draw.shown_vertices.clear();
    for (const auto remaining : {0.5F, 1.0F}) {
        unit.build_remaining = remaining;
        OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
        OA_CHECK(!battle.scene.unit_detail[0].eligible);
    }
    unit.build_remaining = 0;
    unit.state_flags |= drawing::unit_state_cloaked;
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(!battle.scene.unit_detail[0].eligible);
    OA_CHECK(!battle.scene.translucent_ranges.empty());
    unit.state_flags = 0;
    instance.pieces()[0].flags = 0;
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(!battle.scene.unit_detail[0].eligible && battle.scene.unit_ranges.empty());
    instance.pieces()[0].flags = static_cast<uint16_t>(runtime::PieceFlag::visible);
    battle.inputs.view_direction = {0, 1, 0};
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(!battle.scene.unit_detail[0].eligible && battle.scene.unit_ranges.empty());
    battle.inputs.view_direction = {};
    drawing::ModelState walls;
    walls.image = oa::present::create_sprite(8, 8);
    draw.model.state = &walls;
    draw.plan.model.from_image = true;
    prepared.objects[0].primitives[0].color = drawing::image_key;
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(!battle.scene.unit_detail[0].eligible && battle.scene.unit_ranges.empty());
    draw.plan.model.from_image = false;
    battle.inputs.sight.mapping = battle.inputs.sight.line_of_sight = true;
    battle.coverage[0] = battle.mapped[0] = 0;
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(!battle.scene.unit_detail[0].eligible && battle.scene.unit_ranges.empty());
}

/// Shared posed hulls keep each translated unit's exact bounds and identity.
void shared_unit_detail_bounds() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    constexpr uint32_t population = 12;
    Fixture battle;
    battle.inputs.sight.mapping = battle.inputs.sight.line_of_sight = false;
    battle.inputs.clip_width = battle.inputs.clip_height = 128;
    battle.inputs.clip_projection = {1, 0, 0, 0, 0, -0.5F, 1, 0, 0, -0.001F, 0, 0.5F};
    battle.inputs.unit_marker_pixels = 5;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    source->objects[0].vertices = {
        {-fixed / 3, fixed / 7, fixed / 5},
        {3 * fixed + 1, fixed / 11, -fixed / 13},
        {fixed / 9, -fixed / 17, 4 * fixed - 1}
    };
    source->objects[0].primitives.resize(1);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2};
    drawing::PreparedModel prepared;
    prepared.objects.resize(1);
    prepared.objects[0].primitives.push_back({});
    prepared.objects[0].primitives[0].flags = drawing::primitive_colored;
    prepared.objects[0].primitives[0].color = ground_index;
    auto instance = runtime::make_instance(source);
    instance.rebuild_transforms({});
    std::vector<oa::Unit> units(population);
    battle.draws.models.resize(population);
    for (uint32_t index = 0; index < population; ++index) {
        auto& unit = units[index];
        unit.id = static_cast<uint16_t>(index + 1);
        unit.position = {
            8 * fixed + int32_t(index) * (fixed / 10),
            int32_t(index % 3) * (fixed / 5),
            8 * fixed + int32_t(index / 3) * (fixed / 11)
        };
        auto& draw = battle.draws.models[index];
        draw.model.unit = &unit;
        draw.model.instance = &instance;
        draw.model.prepared = &prepared;
        draw.plan.linked.drawn = true;
    }
    const auto check_single_draws = [&] {
        for (std::size_t index = 0; index < battle.draws.models.size(); ++index) {
            oa::app::WorldDrawList one;
            one.models.push_back(battle.draws.models[index]);
            auto inputs = battle.inputs;
            inputs.draws = &one;
            live::Scene reference;
            OA_CHECK(live::build(inputs, reference, battle.error));
            if (reference.unit_detail.empty() || index >= battle.scene.unit_detail.size())
                continue;
            const auto& actual = battle.scene.unit_detail[index];
            const auto& expected = reference.unit_detail[0];
            if (std::all_of(expected.center.begin(), expected.center.end(), [](float value) {
                    return std::isfinite(value);
                }))
                OA_CHECK(actual.center == expected.center);
            OA_CHECK(actual.pixels == expected.pixels);
            OA_CHECK(actual.surface == expected.surface && actual.shadow == expected.shadow);
            OA_CHECK(actual.eligible == expected.eligible && actual.marker == expected.marker);
            // Translate every presented point before taking extrema, so
            // sharing local hulls is held to independent world arithmetic.
            constexpr float fixed_scale = static_cast<float>(fixed);
            const auto& draw = battle.draws.models[index];
            const auto position = draw.shown_position.value_or(draw.model.unit->position);
            const std::array origin{
                position.x / fixed_scale, position.y / fixed_scale, position.z / fixed_scale
            };
            std::array world_low{
                std::numeric_limits<float>::infinity(),
                std::numeric_limits<float>::infinity(),
                std::numeric_limits<float>::infinity()
            };
            std::array world_high{-world_low[0], -world_low[1], -world_low[2]};
            const auto pieces = draw.model.instance->pieces();
            for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
                if ((pieces[piece].flags & static_cast<uint16_t>(runtime::PieceFlag::visible)) == 0)
                    continue;
                const auto& points = piece < draw.shown_vertices.size()
                                         ? draw.shown_vertices[piece]
                                         : pieces[piece].transformed_vertices;
                for (const auto& point : points) {
                    const std::array world{
                        origin[0] + point.x / fixed_scale,
                        origin[1] + point.y / fixed_scale,
                        origin[2] - point.z / fixed_scale
                    };
                    for (std::size_t axis = 0; axis < world.size(); ++axis) {
                        world_low[axis] = std::min(world_low[axis], world[axis]);
                        world_high[axis] = std::max(world_high[axis], world[axis]);
                    }
                }
            }
            if (std::all_of(world_low.begin(), world_low.end(), [](float value) {
                    return std::isfinite(value);
                })) {
                for (std::size_t axis = 0; axis < world_low.size(); ++axis)
                    OA_CHECK(actual.center[axis] == (world_low[axis] + world_high[axis]) * 0.5F);
                float expected_pixels{};
                for (std::size_t row = 0; row < 2; ++row) {
                    float extent{};
                    for (std::size_t axis = 0; axis < world_low.size(); ++axis)
                        extent += std::abs(inputs.clip_projection[row * 4 + axis]) *
                                  (world_high[axis] - world_low[axis]);
                    expected_pixels = std::max(expected_pixels, extent);
                }
                OA_CHECK(actual.pixels == expected_pixels);
            }
        }
    };
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(battle.scene.detail_poses.size() == 1);
    OA_CHECK(battle.scene.detail_pose_points.size() == 3);
    OA_CHECK(battle.scene.detail_pose_hits == population - 1);
    OA_CHECK(battle.scene.unit_ranges.size() == population);
    for (std::size_t index = 0; index < battle.scene.unit_ranges.size(); ++index) {
        OA_CHECK(battle.scene.unit_ranges[index].unit_id == units[index].id);
        OA_CHECK(battle.scene.unit_ranges[index].vertex_count == 6);
    }
    check_single_draws();
    // The same source model with one presented vertex extended is a
    // different hull, even while every other unit shares the old pose.
    auto& extended = battle.draws.models.back();
    extended.shown_vertices = {instance.pieces()[0].transformed_vertices};
    extended.shown_vertices[0][1].x += 20 * fixed;
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(battle.scene.detail_poses.size() == 2);
    OA_CHECK(!battle.scene.unit_detail.back().marker);
    check_single_draws();
    // Visibility belongs to the pose as well as its local coordinates.
    auto hidden = runtime::make_instance(source);
    hidden.rebuild_transforms({});
    hidden.pieces()[0].flags = 0;
    battle.draws.models[0].model.instance = &hidden;
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(!battle.scene.unit_detail[0].eligible);
    OA_CHECK(
        std::none_of(
            battle.scene.unit_ranges.begin(),
            battle.scene.unit_ranges.end(),
            [&](const live::UnitRange& range) { return range.unit_id == units[0].id; }
        )
    );
    check_single_draws();
    // A later build sees a different presented view and pose, without
    // retaining the first build's face or hull summary.
    battle.draws.models[0].model.instance = &instance;
    extended.shown_vertices.clear();
    battle.inputs.view_direction = {0, 1, 0};
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(battle.scene.unit_ranges.empty());
    battle.inputs.view_direction = {};
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(battle.scene.detail_poses.size() == 1);
    OA_CHECK(battle.scene.unit_ranges.size() == population);
    check_single_draws();
    // World translations near the fixed-point limits keep the same
    // result as separately classifying each model through its camera.
    constexpr int32_t distant_origin = 30000;
    for (const int32_t sign : {-1, 1}) {
        for (uint32_t index = 0; index < population; ++index)
            units[index].position = {
                sign * distant_origin * fixed + int32_t(index) * (fixed / 10),
                0,
                sign * distant_origin * fixed + int32_t(index) * (fixed / 11)
            };
        battle.inputs.clip_projection[3] = float(-sign * distant_origin + 8);
        battle.inputs.clip_projection[7] = float(-sign * distant_origin + 8);
        OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
        OA_CHECK(battle.scene.detail_poses.size() == 1);
        OA_CHECK(battle.scene.unit_ranges.size() == population);
        check_single_draws();
    }
    // Distinct poses beyond the bounded cache still retain every unit's
    // surface and identity through the ordinary uncached summary path.
    constexpr uint32_t pose_limit = 1024;
    constexpr uint32_t point_limit = 131072;
    constexpr uint32_t piece_limit = 32768;
    constexpr uint32_t distinct_population = pose_limit + 7;
    units.resize(distinct_population);
    battle.draws.models.resize(distinct_population);
    battle.inputs.clip_projection = {1, 0, 0, 0, 0, -0.5F, 1, 0, 0, -0.001F, 0, 0.5F};
    for (uint32_t index = 0; index < distinct_population; ++index) {
        auto& unit = units[index];
        unit.id = static_cast<uint16_t>(index + 1);
        unit.position = {8 * fixed, 0, 8 * fixed};
        auto& draw = battle.draws.models[index];
        draw = {};
        draw.model.unit = &unit;
        draw.model.instance = &instance;
        draw.model.prepared = &prepared;
        draw.plan.linked.drawn = true;
        draw.shown_vertices = {instance.pieces()[0].transformed_vertices};
        draw.shown_vertices[0][1].x += int32_t(index);
    }
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(!battle.scene.detail_poses.empty() && battle.scene.detail_poses.size() <= pose_limit);
    OA_CHECK(battle.scene.detail_pose_points.size() <= point_limit);
    OA_CHECK(battle.scene.detail_pose_pieces.size() <= piece_limit);
    OA_CHECK(battle.scene.unit_ranges.size() == distinct_population);
    std::vector<bool> represented(distinct_population + 1);
    for (const auto& range : battle.scene.unit_ranges) {
        OA_CHECK(range.unit_id > 0 && range.unit_id <= distinct_population);
        if (range.unit_id > 0 && range.unit_id <= distinct_population) {
            OA_CHECK(!represented[range.unit_id]);
            represented[range.unit_id] = true;
        }
    }
}

/// A pose's exact bounds hold wherever its extreme points lie: among the
/// points of a piece measured four at a time or among its last few, in
/// pieces of three points (the fewest a piece starts shown with) up to two
/// blocks of four and three more.
void unit_detail_bounds_every_place() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    constexpr float fixed_scale = static_cast<float>(fixed);
    constexpr std::size_t most_points = 11;
    Fixture battle;
    battle.inputs.sight.mapping = battle.inputs.sight.line_of_sight = false;
    battle.inputs.clip_width = battle.inputs.clip_height = 128;
    battle.inputs.clip_projection = {1, 0, 0, 0, 0, -0.5F, 1, 0, 0, -0.001F, 0, 0.5F};
    battle.inputs.unit_marker_pixels = 5;
    drawing::PreparedModel prepared;
    prepared.objects.resize(1);
    prepared.objects[0].primitives.push_back({});
    prepared.objects[0].primitives[0].flags = drawing::primitive_colored;
    prepared.objects[0].primitives[0].color = ground_index;
    oa::Unit unit;
    unit.id = 1;
    unit.position = {8 * fixed, fixed / 4, 8 * fixed};
    battle.draws.models.resize(1);
    for (std::size_t count = 3; count <= most_points; ++count) {
        for (std::size_t place = 0; place < count; ++place) {
            auto source = std::make_shared<models::Model>();
            source->objects.resize(1);
            auto& vertices = source->objects[0].vertices;
            for (std::size_t at = 0; at < count; ++at) {
                const auto step = static_cast<int32_t>(at);
                vertices.push_back(
                    {(step % 3) * (fixed / 8), (step % 5) * (fixed / 16), (step % 7) * (fixed / 32)}
                );
            }
            // The greatest across and deepest, and the least up, at one
            // place; the other extremes at another.
            const auto shift = static_cast<int32_t>(place);
            vertices[place].x = 3 * fixed + shift;
            vertices[place].y = -2 * fixed - shift;
            vertices[place].z = 5 * fixed + shift;
            auto& other = vertices[(place + count / 2) % count];
            other.x = -4 * fixed - shift;
            other.y = 6 * fixed + shift;
            other.z = -fixed - shift;
            source->objects[0].primitives.resize(1);
            source->objects[0].primitives[0].vertex_indices = {0, 1, 2};
            auto instance = runtime::make_instance(source);
            instance.rebuild_transforms({});
            OA_CHECK(
                (instance.pieces()[0].flags & static_cast<uint16_t>(runtime::PieceFlag::visible)) !=
                0
            );
            auto& draw = battle.draws.models[0];
            draw = {};
            draw.model.unit = &unit;
            draw.model.instance = &instance;
            draw.model.prepared = &prepared;
            draw.plan.linked.drawn = true;
            OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
            OA_CHECK(battle.scene.unit_detail.size() == 1);
            if (battle.scene.unit_detail.size() != 1)
                return;
            const std::array origin{
                unit.position.x / fixed_scale,
                unit.position.y / fixed_scale,
                unit.position.z / fixed_scale
            };
            std::array low{
                std::numeric_limits<float>::infinity(),
                std::numeric_limits<float>::infinity(),
                std::numeric_limits<float>::infinity()
            };
            std::array high{-low[0], -low[1], -low[2]};
            for (const auto& point : instance.pieces()[0].transformed_vertices) {
                const std::array world{
                    origin[0] + point.x / fixed_scale,
                    origin[1] + point.y / fixed_scale,
                    origin[2] - point.z / fixed_scale
                };
                for (std::size_t axis = 0; axis < world.size(); ++axis) {
                    low[axis] = std::min(low[axis], world[axis]);
                    high[axis] = std::max(high[axis], world[axis]);
                }
            }
            const auto& detail = battle.scene.unit_detail[0];
            float pixels{};
            for (std::size_t row = 0; row < 2; ++row) {
                float extent{};
                for (std::size_t axis = 0; axis < low.size(); ++axis)
                    extent += std::abs(battle.inputs.clip_projection[row * 4 + axis]) *
                              (high[axis] - low[axis]);
                pixels = std::max(pixels, extent);
            }
            for (std::size_t axis = 0; axis < low.size(); ++axis)
                OA_CHECK(detail.center[axis] == (low[axis] + high[axis]) * 0.5F);
            OA_CHECK(detail.pixels == pixels);
        }
    }
}

/// Equal posed hulls retain distinct visibility for each team's texture frame.
void shared_unit_detail_texture_visibility() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    constexpr uint32_t population = 6;
    Fixture battle;
    battle.inputs.sight.mapping = battle.inputs.sight.line_of_sight = false;
    battle.inputs.clip_width = battle.inputs.clip_height = 128;
    battle.inputs.clip_projection = {1, 0, 0, 0, 0, -0.5F, 1, 0, 0, -0.001F, 0, 0.5F};
    battle.inputs.unit_marker_pixels = 5;
    battle.inputs.team_colors[1] = 1;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    source->objects[0].vertices = {
        {0, 0, 0}, {4 * fixed, 0, 0}, {4 * fixed, 0, 4 * fixed}, {0, 0, 4 * fixed}
    };
    source->objects[0].primitives.resize(1);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2, 3};
    drawing::TextureSequence texture;
    texture.frames.resize(2);
    uint8_t pixel = ground_index;
    for (auto& frame : texture.frames) {
        frame.width = frame.height = 1;
        frame.encoding = OA_SPRITE_RAW;
    }
    texture.frames[0].data = &pixel;
    drawing::PreparedModel prepared;
    prepared.objects.resize(1);
    prepared.objects[0].primitives.push_back({});
    prepared.objects[0].primitives[0].flags = drawing::primitive_animated | drawing::primitive_team;
    prepared.objects[0].primitives[0].texture = &texture;
    auto instance = runtime::make_instance(source);
    instance.rebuild_transforms({});
    std::array<oa::Unit, population> units{};
    battle.draws.models.resize(population);
    for (uint32_t index = 0; index < population; ++index) {
        auto& unit = units[index];
        unit.id = static_cast<uint16_t>(index + 1);
        unit.owner_index = static_cast<uint8_t>(index % 2);
        unit.position = {int32_t(8 + index * 6) * fixed, 0, 8 * fixed};
        auto& draw = battle.draws.models[index];
        draw.model.unit = &unit;
        draw.model.instance = &instance;
        draw.model.prepared = &prepared;
        draw.plan.linked.drawn = true;
    }
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(battle.scene.unit_ranges.size() == population / 2);
    for (uint32_t index = 0; index < population; ++index) {
        OA_CHECK(battle.scene.unit_detail[index].eligible == (index % 2 == 0));
        OA_CHECK(battle.scene.unit_detail[index].marker == (index % 2 == 0));
    }
    // Adding the previously missing team frame is visible on the next
    // build even though the prepared model and all posed vertices persist.
    texture.frames[1].data = &pixel;
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(battle.scene.unit_ranges.size() == population);
    for (const auto& detail : battle.scene.unit_detail)
        OA_CHECK(detail.eligible && detail.marker);
    // Image-key walls are suppressed only for draws that actually use
    // an image. Equal geometry cannot share that face-visibility result.
    auto& primitive = prepared.objects[0].primitives[0];
    primitive.flags = drawing::primitive_colored;
    primitive.color = drawing::image_key;
    drawing::ModelState image;
    image.image = oa::present::create_sprite(8, 8);
    for (uint32_t index = 0; index < population; ++index) {
        auto& draw = battle.draws.models[index];
        draw.model.state = &image;
        draw.plan.model.from_image = index % 2 != 0;
    }
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(battle.scene.unit_ranges.size() == population / 2);
    for (uint32_t index = 0; index < population; ++index)
        OA_CHECK(battle.scene.unit_detail[index].eligible == (index % 2 == 0));
    static_assert(alternate_index != drawing::image_key);
    primitive.color = alternate_index;
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(battle.scene.unit_ranges.size() == population);
}

/// Detail workers retain serial decisions, drawing order and pick bounds across frames.
void unit_detail_on_threads() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    constexpr uint32_t population = 1536;
    Fixture battle;
    auto& map = battle.map;
    map.attribute_width = map.attribute_height = 16;
    map.tile_width = map.tile_height = 8;
    map.attributes.resize(256);
    map.tile_indices.assign(64, 0);
    auto& in = battle.inputs;
    in.right = in.bottom = 256;
    in.clip_width = in.clip_height = 256;
    in.clip_projection = {1, 0, 0.05F, 0, 0, -0.5F, 1, 0, 0, -0.001F, 0, 0.5F};
    in.unit_marker_pixels = 5;
    in.team_colors[1] = 1;
    in.owner_colors[0] = {255, 128, 32};
    in.owner_colors[1] = {32, 128, 255};
    std::vector<uint16_t> coverage(64), mapped(64);
    for (std::size_t cell = 0; cell < coverage.size(); ++cell) {
        coverage[cell] = cell % 5 == 0 ? 0 : 1;
        mapped[cell] = cell % 7 == 0 ? 0 : viewer_bit;
    }
    in.sight.coverage = coverage;
    in.sight.player_bits = mapped;
    in.sight.width = in.sight.height = 8;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    source->objects[0].vertices = {
        {0, 0, 0}, {4 * fixed, 0, 0}, {4 * fixed, 0, 4 * fixed}, {0, 0, 4 * fixed}
    };
    source->objects[0].primitives.resize(1);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2, 3};
    drawing::TextureSequence texture;
    texture.frames.resize(2);
    std::array<uint8_t, 2> pixels{ground_index, alternate_index};
    for (auto& frame : texture.frames) {
        frame.width = frame.height = 1;
        frame.encoding = OA_SPRITE_RAW;
    }
    texture.frames[0].data = &pixels[0];
    drawing::PreparedModel prepared;
    prepared.objects.resize(1);
    prepared.objects[0].primitives.push_back({});
    prepared.objects[0].primitives[0].flags = drawing::primitive_animated | drawing::primitive_team;
    prepared.objects[0].primitives[0].texture = &texture;
    auto instance = runtime::make_instance(source);
    instance.rebuild_transforms({});
    auto hidden = runtime::make_instance(source);
    hidden.rebuild_transforms({});
    hidden.pieces()[0].flags = 0;
    const auto& posed = instance.pieces()[0].transformed_vertices;
    const float normal =
        (posed[0].z - posed[1].z) / float{fixed} * ((posed[0].x + posed[1].x) / float{fixed}) +
        (posed[1].z - posed[2].z) / float{fixed} * ((posed[1].x + posed[2].x) / float{fixed}) +
        (posed[2].z - posed[0].z) / float{fixed} * ((posed[2].x + posed[0].x) / float{fixed});
    // The scene negates local z on the way into world coordinates.
    const float toward_front = normal > 0 ? 1.0F : -1.0F;
    std::vector<oa::Unit> units(population);
    battle.draws.models.resize(population);
    for (uint32_t index = 0; index < population; ++index) {
        auto& unit = units[index];
        unit.id = static_cast<uint16_t>(index + 1);
        unit.owner_index = static_cast<uint8_t>(index % 2);
        unit.position = {
            int32_t(8 + index % 48 * 5) * fixed,
            int32_t(index % 3) * (fixed / 4),
            int32_t(8 + index / 48 * 7) * fixed
        };
        if (index % 8 == 1)
            unit.state_flags = OA_UNIT_STATE_CLOAKED;
        else if (index % 8 == 2)
            unit.build_remaining = 0.4F;
        else if (index % 8 == 3)
            unit.flags = OA_UNIT_FLAG_BUILDING;
        auto& draw = battle.draws.models[index];
        draw.model.unit = &unit;
        draw.model.instance = index % 13 == 0 ? &hidden : &instance;
        draw.model.prepared = &prepared;
        draw.plan.linked.drawn = true;
    }
    oa::platform::job_pool::Pool two(2), four(4);
    std::array<live::Scene, 3> scenes;
    for (uint32_t frame = 0; frame < 2; ++frame) {
        in.view_direction = {0, frame == 0 ? toward_front : -toward_front, 0};
        if (frame != 0) {
            instance.pieces()[0].translation.x += fixed / 13;
            instance.rebuild_transforms({});
            in.clip_projection[0] = 0.875F;
            in.clip_projection[3] = 2.5F;
            in.clip_projection[6] = 0.9375F;
            in.clip_projection[7] = -1.25F;
            texture.frames[1].data = &pixels[1];
            pixels[0] = alternate_index;
        }
        for (uint32_t index = 0; index < population; ++index) {
            auto& draw = battle.draws.models[index];
            units[index].position.x += fixed / 17;
            if (index % 19 == 0)
                draw.shown_position = oa::FixedVec3{
                    units[index].position.x + fixed / 7,
                    units[index].position.y,
                    units[index].position.z - fixed / 11
                };
            draw.shown_vertices.clear();
            if (index % 7 == 0 || index % 11 == 0 || index % 17 == 0) {
                draw.shown_vertices = {draw.model.instance->pieces()[0].transformed_vertices};
                if (index % 7 == 0)
                    draw.shown_vertices[0][1].x += int32_t(index);
                if (index % 17 == 0)
                    draw.shown_vertices[0][1].x += 10 * fixed;
                if (index % 11 == 0)
                    std::swap(draw.shown_vertices[0][1], draw.shown_vertices[0][3]);
            }
        }
        in.models_on_card = true;
        for (std::size_t scene = 0; scene < scenes.size(); ++scene) {
            in.pool = scene == 0 ? nullptr : scene == 1 ? &two : &four;
            OA_CHECK(live::build(in, scenes[scene], battle.error));
            OA_CHECK(scenes[scene].unit_detail.size() == population);
        }
        OA_CHECK(scenes[0].unit_detail_active);
        OA_CHECK(!scenes[0].cards.units.empty());
        OA_CHECK(
            std::any_of(
                scenes[0].unit_detail.begin(),
                scenes[0].unit_detail.end(),
                [](const live::UnitDetail& detail) { return detail.marker; }
            )
        );
        OA_CHECK(
            std::any_of(
                scenes[0].unit_detail.begin(),
                scenes[0].unit_detail.end(),
                [](const live::UnitDetail& detail) { return !detail.eligible; }
            )
        );
        const auto serial = card_frame(scenes[0]);
        for (std::size_t scene = 1; scene < scenes.size(); ++scene) {
            OA_CHECK(same_frame(scenes[scene], scenes[0]));
            OA_CHECK(scenes[scene].unit_detail_active == scenes[0].unit_detail_active);
            for (std::size_t draw = 0;
                 draw < std::min(scenes[scene].unit_detail.size(), scenes[0].unit_detail.size());
                 ++draw) {
                const auto& actual = scenes[scene].unit_detail[draw];
                const auto& expected = scenes[0].unit_detail[draw];
                OA_CHECK(actual.surface == expected.surface && actual.shadow == expected.shadow);
                OA_CHECK(
                    std::bit_cast<uint32_t>(actual.pixels) ==
                    std::bit_cast<uint32_t>(expected.pixels)
                );
                OA_CHECK(
                    std::bit_cast<uint32_t>(actual.brightness) ==
                    std::bit_cast<uint32_t>(expected.brightness)
                );
                OA_CHECK(
                    (std::bit_cast<std::array<uint32_t, 3>>(actual.center) ==
                     std::bit_cast<std::array<uint32_t, 3>>(expected.center))
                );
                OA_CHECK(actual.eligible == expected.eligible && actual.marker == expected.marker);
            }
            const auto parallel = card_frame(scenes[scene]);
            OA_CHECK(parallel.units == serial.units);
            OA_CHECK(parallel.vertices.size() == serial.vertices.size());
            if (!parallel.vertices.empty() && parallel.vertices.size() == serial.vertices.size())
                OA_CHECK(
                    std::memcmp(
                        parallel.vertices.data(),
                        serial.vertices.data(),
                        parallel.vertices.size() * sizeof(parallel.vertices[0])
                    ) == 0
                );
            const auto& actual = scenes[scene].cards.units;
            const auto& expected = scenes[0].cards.units;
            OA_CHECK(
                std::equal(
                    actual.begin(),
                    actual.end(),
                    expected.begin(),
                    expected.end(),
                    [](const live::CardUnit& a, const live::CardUnit& b) {
                        return a.unit_id == b.unit_id && a.vertex == b.vertex &&
                               a.instance == b.instance && a.type == b.type &&
                               a.first_index == b.first_index && a.index_count == b.index_count &&
                               a.left == b.left && a.top == b.top && a.right == b.right &&
                               a.bottom == b.bottom && a.bounded == b.bounded &&
                               a.body_lod == b.body_lod;
                    }
                )
            );
        }
    }
    // Every worker has now seen this source, view and texture state. A
    // malformed face must fail again, rather than borrowing a cached face
    // result, and a repaired source must draw the exact prior frame.
    const auto before_failure = card_frame(scenes[0]);
    const auto before_details = scenes[0].unit_detail;
    const auto before_picks = scenes[0].cards.units;
    const auto before_atlas = scenes[0].texture_rgba;
    auto& broken_index = source->objects[0].primitives[0].vertex_indices[1];
    const auto saved_index = broken_index;
    broken_index = std::numeric_limits<uint16_t>::max();
    std::array<std::string, 3> errors;
    for (std::size_t scene = 0; scene < scenes.size(); ++scene) {
        in.pool = scene == 0 ? nullptr : scene == 1 ? &two : &four;
        OA_CHECK(!live::build(in, scenes[scene], errors[scene]));
    }
    OA_CHECK(!errors[0].empty() && errors[1] == errors[0] && errors[2] == errors[0]);
    broken_index = saved_index;
    const auto same_details = [](const auto& actual, const auto& expected) {
        return std::equal(
            actual.begin(),
            actual.end(),
            expected.begin(),
            expected.end(),
            [](const live::UnitDetail& a, const live::UnitDetail& b) {
                return a.surface == b.surface && a.shadow == b.shadow &&
                       std::bit_cast<uint32_t>(a.pixels) == std::bit_cast<uint32_t>(b.pixels) &&
                       std::bit_cast<uint32_t>(a.brightness) ==
                           std::bit_cast<uint32_t>(b.brightness) &&
                       std::bit_cast<std::array<uint32_t, 3>>(a.center) ==
                           std::bit_cast<std::array<uint32_t, 3>>(b.center) &&
                       a.eligible == b.eligible && a.marker == b.marker;
            }
        );
    };
    const auto same_picks = [](const auto& actual, const auto& expected) {
        return std::equal(
            actual.begin(),
            actual.end(),
            expected.begin(),
            expected.end(),
            [](const live::CardUnit& a, const live::CardUnit& b) {
                return a.unit_id == b.unit_id && a.vertex == b.vertex && a.instance == b.instance &&
                       a.type == b.type && a.first_index == b.first_index &&
                       a.index_count == b.index_count && a.left == b.left && a.top == b.top &&
                       a.right == b.right && a.bottom == b.bottom && a.bounded == b.bounded &&
                       a.body_lod == b.body_lod;
            }
        );
    };
    for (std::size_t scene = 0; scene < scenes.size(); ++scene) {
        in.pool = scene == 0 ? nullptr : scene == 1 ? &two : &four;
        OA_CHECK(live::build(in, scenes[scene], errors[scene]));
        OA_CHECK(errors[scene].empty());
        OA_CHECK(same_details(scenes[scene].unit_detail, before_details));
        OA_CHECK(same_picks(scenes[scene].cards.units, before_picks));
        OA_CHECK(scenes[scene].texture_rgba == before_atlas);
        const auto restored = card_frame(scenes[scene]);
        OA_CHECK(restored.units == before_failure.units);
        OA_CHECK(restored.vertices.size() == before_failure.vertices.size());
        if (!restored.vertices.empty() &&
            restored.vertices.size() == before_failure.vertices.size())
            OA_CHECK(
                std::memcmp(
                    restored.vertices.data(),
                    before_failure.vertices.data(),
                    restored.vertices.size() * sizeof(restored.vertices[0])
                ) == 0
            );
        if (scene != 0)
            OA_CHECK(same_frame(scenes[scene], scenes[0]));
    }
}

/// Twenty thousand visible, otherwise over-budget models retain a
/// representation and canonical pick ID without increasing either cap.
void crowded_unit_detail() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    constexpr uint32_t population = 20000;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    Fixture battle;
    battle.inputs.sight.mapping = battle.inputs.sight.line_of_sight = false;
    battle.inputs.clip_width = battle.inputs.clip_height = 128;
    battle.inputs.clip_projection = {1, 0, 0, 0, 0, -0.5F, 1, 0, 0, -0.001F, 0, 0.5F};
    battle.inputs.unit_marker_pixels = 5;
    battle.inputs.owner_colors[0] = {255, 128, 32};
    battle.inputs.owner_colors[1] = {32, 128, 255};
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    auto& object = source->objects[0];
    object.vertices = {{0, 0, 0}, {8 * fixed, 0, 0}, {0, 0, 8 * fixed}};
    object.primitives.resize(128);
    drawing::PreparedModel prepared;
    prepared.objects.resize(1);
    for (uint32_t polygon = 0; polygon < object.primitives.size(); ++polygon) {
        object.primitives[polygon].vertex_indices = {0, 1, 2};
        drawing::PreparedPrimitive primitive;
        primitive.source_index = polygon;
        primitive.flags = drawing::primitive_colored;
        primitive.color = alternate_index;
        prepared.objects[0].primitives.push_back(primitive);
    }
    auto instance = runtime::make_instance(source);
    instance.rebuild_transforms({});
    drawing::ModelState state;
    state.image = oa::present::create_sprite(8, 8);
    battle.inputs.graphics_flags = drawing::graphics_shadows | drawing::graphics_vehicle_shadows;
    std::vector<oa::Unit> units(population);
    battle.draws.models.resize(population);
    for (uint32_t index = 0; index < population; ++index) {
        auto& unit = units[index];
        unit.id = static_cast<uint16_t>(index + 1);
        unit.owner_index = index >= population / 2 ? 1 : 0;
        unit.position = {16 * fixed, 0, 16 * fixed};
        auto& draw = battle.draws.models[index];
        draw.model.unit = &unit;
        draw.model.instance = &instance;
        draw.model.prepared = &prepared;
        draw.model.state = &state;
        draw.plan.linked.drawn = true;
        draw.plan.model.from_image = true;
    }
    battle.inputs.models_on_card = true;
    const bool built = live::build(battle.inputs, battle.scene, battle.error);
    OA_CHECK(built);
    if (!built)
        return;
    OA_CHECK(battle.scene.unit_detail_active);
    OA_CHECK(battle.scene.model_count == population);
    OA_CHECK(battle.scene.unit_ranges.size() + battle.scene.cards.units.size() == population);
    OA_CHECK(
        battle.scene.vertices.size() + battle.scene.cards.vertices <=
        oa::app::renderer_live_gpu::largest_vertex_count
    );
    OA_CHECK(!battle.scene.cards.casts.empty() && battle.scene.cards.cast_corners != 0);
    OA_CHECK(!battle.scene.unit_detail.front().marker);
    OA_CHECK(battle.scene.unit_detail.back().marker);
    // Sorting prioritises size then canonical identity, not planner order.
    std::reverse(battle.draws.models.begin(), battle.draws.models.end());
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(battle.scene.unit_detail.front().marker);
    OA_CHECK(!battle.scene.unit_detail.back().marker);
    OA_CHECK(battle.scene.unit_ranges.size() + battle.scene.cards.units.size() == population);
    // The turned view draws a unit one size at every depth, so nearness
    // comes first: with the later half of the units, of higher IDs, nearer
    // the viewer, they keep their models before the first half, whatever
    // the draw order.
    std::reverse(battle.draws.models.begin(), battle.draws.models.end());
    const auto flat = battle.inputs.clip_projection;
    battle.inputs.clip_projection[8] = battle.inputs.clip_projection[9] = 0;
    battle.inputs.clip_projection[10] = 1;
    battle.inputs.clip_projection[11] = 0;
    for (uint32_t index = population / 2; index < population; ++index)
        units[index].position.z = 48 * fixed;
    // No far unit keeps its model while a near one draws a dot, and the
    // budget leaves some of each.
    const auto nearest_kept = [&] {
        bool near_marker = false, near_model = false, far_model = false, far_marker = false;
        for (std::size_t index = 0; index < population; ++index) {
            const bool marker = battle.scene.unit_detail[index].marker;
            const bool near = battle.draws.models[index].model.unit->position.z == 48 * fixed;
            (near ? (marker ? near_marker : near_model) : (marker ? far_marker : far_model)) = true;
        }
        return near_model && far_marker && !(near_marker && far_model);
    };
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(nearest_kept());
    std::reverse(battle.draws.models.begin(), battle.draws.models.end());
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(nearest_kept());
    std::reverse(battle.draws.models.begin(), battle.draws.models.end());
    battle.inputs.clip_projection = flat;
    for (uint32_t index = population / 2; index < population; ++index)
        units[index].position.z = 16 * fixed;
    std::reverse(battle.draws.models.begin(), battle.draws.models.end());
    // Far out, every unit is a cheap marker: no model positions, surface
    // indices or shadows at all.
    battle.inputs.clip_projection[0] *= 0.25F;
    battle.inputs.clip_projection[5] *= 0.25F;
    battle.inputs.clip_projection[6] *= 0.25F;
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(battle.scene.unit_ranges.size() == population);
    OA_CHECK(battle.scene.cards.instances.empty() && card_points(battle.scene.cards) == 0);
    OA_CHECK(battle.scene.cards.indices.empty() && battle.scene.cards.casts.empty());
    OA_CHECK(battle.scene.vertices.size() == battle.scene.terrain_vertex_count + population * 6);
    // Mandatory full features outside the camera must reserve the zero
    // surface they emit, rather than displacing visible unit markers.
    oa::Unit feature{};
    feature.position = {1000 * fixed, 0, 1000 * fixed};
    battle.draws.stand_ins.push_back(feature);
    oa::UnitDef feature_type{};
    feature_type.flags = OA_UNIT_DEF_FLAG_NO_SHADOW;
    auto feature_draw = battle.draws.models.front();
    feature_draw.model.unit = nullptr;
    feature_draw.model.def = &feature_type;
    feature_draw.stand_in = 0;
    feature_draw.on_map = true;
    battle.draws.models.insert(battle.draws.models.end(), population, feature_draw);
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(
        battle.scene.model_count == population && battle.scene.unit_ranges.size() == population
    );
    // An all-hidden feature also takes no surface or shadow allowance.
    auto hidden = runtime::make_instance(source);
    hidden.rebuild_transforms({});
    hidden.pieces()[0].flags = 0;
    battle.draws.stand_ins[0].position = units[0].position;
    for (std::size_t index = population; index < battle.draws.models.size(); ++index)
        battle.draws.models[index].model.instance = &hidden;
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(
        battle.scene.model_count == population && battle.scene.unit_ranges.size() == population
    );
}

/// Twenty thousand translated models share their exact pose without changing a corner.
void large_shared_model_scene() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    constexpr uint32_t population = 20000;
    constexpr uint32_t vertex_count = 64;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    Fixture battle;
    battle.inputs.sight.mapping = battle.inputs.sight.line_of_sight = false;
    battle.inputs.view_direction = {0, 1, 0};
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    auto& object = source->objects[0];
    object.vertices.resize(vertex_count);
    object.vertices[1].x = 2 * fixed;
    object.vertices[2].z = 2 * fixed;
    object.primitives.resize(2);
    object.primitives[0].vertex_indices = {0, 1, 2};
    object.primitives[1].vertex_indices = {0, 2, 1};
    drawing::PreparedModel prepared;
    prepared.objects.resize(1);
    for (uint32_t polygon = 0; polygon < 2; ++polygon) {
        drawing::PreparedPrimitive primitive;
        primitive.source_index = polygon;
        primitive.flags = drawing::primitive_colored;
        primitive.color = 40;
        prepared.objects[0].primitives.push_back(primitive);
    }
    auto instance = runtime::make_instance(source);
    instance.rebuild_transforms({});
    std::vector<oa::Unit> units(population);
    battle.draws.models.resize(population);
    for (uint32_t unit = 0; unit < population; ++unit) {
        auto& record = units[unit];
        record.id = static_cast<uint16_t>(unit + 1);
        record.position = {
            8 * fixed + static_cast<int32_t>(unit % 100) * (fixed / 10),
            static_cast<int32_t>(unit % 3) * (fixed / 4),
            8 * fixed + static_cast<int32_t>((unit / 100) % 100) * (fixed / 10)
        };
        auto& draw = battle.draws.models[unit];
        draw.model.unit = &record;
        draw.model.instance = &instance;
        draw.model.prepared = &prepared;
        draw.plan.linked.drawn = true;
    }
    live::Scene expanded;
    live::Scene shared;
    battle.inputs.models_on_card = false;
    OA_CHECK(live::build(battle.inputs, expanded, battle.error));
    battle.inputs.models_on_card = true;
    OA_CHECK(live::build(battle.inputs, shared, battle.error));
    OA_CHECK(shared.cards.instances.size() == population);
    OA_CHECK(card_points(shared.cards) == vertex_count);
    OA_CHECK(same_on_card(shared, expanded, battle.inputs));
    for (const auto& drawn : shared.cards.instances) {
        OA_CHECK(drawn.positions == 0 && drawn.position_count == vertex_count);
        OA_CHECK(drawn.origin[0] >= 8 && drawn.origin[2] >= 8);
    }
    // A later frame changes every translation without changing the retained
    // type or turning stale pose entries into a different model.
    for (auto& unit : units)
        unit.position.x += fixed / 17;
    battle.inputs.models_on_card = false;
    OA_CHECK(live::build(battle.inputs, expanded, battle.error));
    battle.inputs.models_on_card = true;
    OA_CHECK(live::build(battle.inputs, shared, battle.error));
    OA_CHECK(card_points(shared.cards) == vertex_count);
    OA_CHECK(same_on_card(shared, expanded, battle.inputs));
}

/// Keeps a real visible caster beside a large offscreen army in a cropped view.
struct ShadowViewFixture {
    static constexpr uint32_t view_edge = 64;
    static constexpr int32_t view_origin = 7168;
    static constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    oa::formats::tnt::Map map{};
    oa::PaletteBytes palette{};
    std::shared_ptr<oa::formats::objects3d::Model> source{};
    oa::sim::model_runtime::Instance instance{};
    oa::present::model::PreparedModel prepared{};
    oa::UnitDef definition{};
    oa::present::model::ModelState state{};
    std::vector<oa::Unit> units{};
    oa::app::WorldDrawList few{};
    oa::app::WorldDrawList many{};
    oa::app::renderer_live_scene::TestInputs inputs{};

    /// Builds a shared posed model whose ordinary shadow allowance is substantial.
    /// @param population visible unit and offscreen units in the army
    explicit ShadowViewFixture(uint32_t population) : units(population) {
        namespace drawing = oa::present::model;
        constexpr uint32_t world_edge = 8192;
        constexpr uint32_t primitives = 256;
        map.attribute_width = map.attribute_height = world_edge / 16;
        map.tile_width = map.tile_height = world_edge / 32;
        map.tile_count = 1;
        map.tile_indices.assign(map.tile_width * map.tile_height, 0);
        map.attributes.resize(map.attribute_width * map.attribute_height);
        map.tile_palette_indices.assign(32 * 32, 1);
        for (const auto channel : {0U, 1U, 2U}) {
            palette[oa::palette_entry_bytes + channel] = 160;
            palette[2 * oa::palette_entry_bytes + channel] = 220;
        }
        source = std::make_shared<oa::formats::objects3d::Model>();
        source->objects.resize(1);
        auto& object = source->objects[0];
        object.vertices = {
            {0, 6 * fixed, 0},
            {8 * fixed, 6 * fixed, 0},
            {8 * fixed, 6 * fixed, -8 * fixed},
            {0, 6 * fixed, -8 * fixed}
        };
        object.primitives.resize(primitives);
        prepared.objects.resize(1);
        for (uint32_t index = 0; index < primitives; ++index) {
            object.primitives[index].vertex_indices = index % 2 == 0
                                                          ? std::vector<uint16_t>{0, 1, 2, 3}
                                                          : std::vector<uint16_t>{3, 2, 1, 0};
            drawing::PreparedPrimitive primitive;
            primitive.source_index = index;
            primitive.flags = drawing::primitive_colored;
            primitive.color = 2;
            prepared.objects[0].primitives.push_back(primitive);
        }
        instance = oa::sim::model_runtime::make_instance(source);
        instance.rebuild_transforms();
        state.image = oa::present::create_sprite(16, 16);
        std::fill(state.image.pixels.begin(), state.image.pixels.end(), 2);
        many.models.resize(population);
        for (uint32_t index = 0; index < population; ++index) {
            auto& unit = units[index];
            unit.id = static_cast<uint16_t>(index + 1);
            unit.type_index = 1;
            unit.position = {
                static_cast<int32_t>(1024 + index % 256) * fixed,
                0,
                static_cast<int32_t>(1024 + index / 256) * fixed
            };
            auto& draw = many.models[index];
            draw.model.unit = &unit;
            draw.model.def = &definition;
            draw.model.instance = &instance;
            draw.model.prepared = &prepared;
            draw.model.state = &state;
            draw.plan.linked.drawn = true;
            draw.plan.model.from_image = true;
        }
        units[0].position = {(view_origin + 24) * fixed, 0, (view_origin + 32) * fixed};
        few.models.push_back(many.models[0]);
        inputs.map = &map;
        inputs.palette = &palette;
        inputs.draws = &many;
        inputs.left = inputs.top = view_origin;
        inputs.right = inputs.bottom = view_origin + view_edge;
        inputs.clip_width = inputs.clip_height = view_edge;
        inputs.clip_projection = {
            1, 0, 0, -float(view_origin), 0, -0.5F, 1, -float(view_origin), 0, 1, 0.5F, 0
        };
        inputs.view_direction = {0, 1, 0};
        inputs.sight.mapping = inputs.sight.line_of_sight = false;
        inputs.models_on_card = true;
        inputs.unit_marker_pixels = 1;
        inputs.graphics_flags = drawing::graphics_shadows | drawing::graphics_vehicle_shadows;
    }
};

/// Independent packet bands retain the exact ordered surfaces and unit picks.
void physical_model_bands() {
    constexpr uint32_t population = 1100;
    ShadowViewFixture fixture(population);
    fixture.source->objects[0].primitives.resize(4);
    fixture.prepared.objects[0].primitives.resize(4);
    auto& in = fixture.inputs;
    in.geometry_shadow_metadata = true;
    in.geometry_shadows_in_view = true;
    in.draws = &fixture.many;
    for (uint32_t index = 0; index < population; ++index) {
        auto& unit = fixture.units[index];
        unit.position = {
            (fixture.view_origin + 16 + int32_t(index % 16)) * fixture.fixed,
            0,
            (fixture.view_origin + 16 + int32_t(index / 16 % 16)) * fixture.fixed
        };
    }
    // Serial records on either side of the parallel interval retain their
    // ordinary opacity and consume the same shadow depth slots.
    fixture.units.front().flags |= OA_UNIT_FLAG_BUILDING;
    fixture.units.back().state_flags |= oa::present::model::unit_state_cloaked;
    const auto canonical = fixture.units;
    oa::platform::job_pool::Pool pool(4);
    live::Scene serial, parallel;
    std::string error;
    const auto compare = [&](bool expect_parallel) {
        in.pool = nullptr;
        OA_CHECK(live::build(in, serial, error));
        in.pool = &pool;
        OA_CHECK(live::build(in, parallel, error));
        OA_CHECK(serial.model_count == parallel.model_count);
        const auto& serial_work = serial.model_work_counts;
        const auto& work = parallel.model_work_counts;
        OA_CHECK(serial_work.candidate_bands == 0 && serial_work.candidate_slots == 0);
        OA_CHECK(serial_work.accepted_bands == 0 && serial_work.accepted_slots == 0);
        OA_CHECK(serial_work.fallback_frames == 0);
        if (expect_parallel) {
            OA_CHECK(work.candidate_bands == 4 && work.accepted_bands == 4);
            OA_CHECK(work.candidate_slots == population - 2);
            OA_CHECK(work.accepted_slots == work.candidate_slots);
            OA_CHECK(work.fallback_frames == 0);
        } else {
            OA_CHECK(work.accepted_bands == 0 && work.accepted_slots == 0);
            OA_CHECK(work.fallback_frames == (work.candidate_bands != 0 ? 1U : 0U));
        }
        OA_CHECK(serial.texture_rgba == parallel.texture_rgba);
        OA_CHECK(serial.terrain_vertex_count == parallel.terrain_vertex_count);
        const auto same_range = [](const auto& a, const auto& b) {
            return a.unit_id == b.unit_id && a.first_vertex == b.first_vertex &&
                   a.vertex_count == b.vertex_count;
        };
        OA_CHECK(
            std::equal(
                serial.unit_ranges.begin(),
                serial.unit_ranges.end(),
                parallel.unit_ranges.begin(),
                parallel.unit_ranges.end(),
                same_range
            )
        );
        OA_CHECK(
            std::equal(
                serial.translucent_ranges.begin(),
                serial.translucent_ranges.end(),
                parallel.translucent_ranges.begin(),
                parallel.translucent_ranges.end(),
                same_range
            )
        );
        OA_CHECK(serial.translucent_vertices.size() == parallel.translucent_vertices.size());
        if (serial.translucent_vertices.size() == parallel.translucent_vertices.size() &&
            !serial.translucent_vertices.empty())
            OA_CHECK(
                std::memcmp(
                    serial.translucent_vertices.data(),
                    parallel.translucent_vertices.data(),
                    serial.translucent_vertices.size() * sizeof(serial.translucent_vertices[0])
                ) == 0
            );
        const auto expected = card_frame(serial), actual = card_frame(parallel);
        OA_CHECK(expected.units == actual.units);
        OA_CHECK(expected.vertices.size() == actual.vertices.size());
        if (expected.vertices.size() == actual.vertices.size() && !expected.vertices.empty())
            OA_CHECK(
                std::memcmp(
                    expected.vertices.data(),
                    actual.vertices.data(),
                    expected.vertices.size() * sizeof(expected.vertices[0])
                ) == 0
            );
        OA_CHECK(serial.cards.units.size() == parallel.cards.units.size());
        for (std::size_t index = 0;
             index < std::min(serial.cards.units.size(), parallel.cards.units.size());
             ++index) {
            const auto& a = serial.cards.units[index];
            const auto& b = parallel.cards.units[index];
            OA_CHECK(a.unit_id == b.unit_id && a.type == b.type && a.index_count == b.index_count);
            OA_CHECK(
                a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom &&
                a.bounded == b.bounded && a.body_lod == b.body_lod && a.marker == b.marker
            );
        }
        OA_CHECK(serial.cards.casts.size() == parallel.cards.casts.size());
        for (std::size_t index = 0;
             index < std::min(serial.cards.casts.size(), parallel.cards.casts.size());
             ++index) {
            const auto& a = serial.cards.casts[index];
            const auto& b = parallel.cards.casts[index];
            OA_CHECK(a.depth == b.depth && a.kind == b.kind && a.light == b.light);
            const auto& left = serial.cards.instances[a.instance];
            const auto& right = parallel.cards.instances[b.instance];
            OA_CHECK(left.origin == right.origin && left.position_count == right.position_count);
        }
        OA_CHECK(serial.cards.vertices == parallel.cards.vertices);
        // Every worker remembers its own posed range. A warm all-shared
        // model therefore proves the packets, or the bands that stand in for
        // them, actually ran.
        OA_CHECK(card_points(parallel.cards) > card_points(serial.cards));
    };
    compare(false); // Missing materials are packed in the exact serial order.
    compare(true);
    fixture.palette[2 * oa::palette_entry_bytes] ^= uint8_t{17};
    compare(false);
    compare(true);
    fixture.instance.pieces()[0].translation.x = fixture.fixed / 3;
    fixture.instance.rebuild_transforms();
    compare(true);
    in.geometry_shadow_metadata = false;
    compare(false);
    in.geometry_shadow_metadata = true;
    compare(true);
    const int rounding = std::fegetround();
    if (rounding != -1 && std::fesetround(FE_UPWARD) == 0) {
        compare(true);
        OA_CHECK(std::fegetround() == FE_UPWARD);
        OA_CHECK(std::fesetround(rounding) == 0);
    }
    // A false-linked draw is an original no-op even with no model references.
    // Interleave enough of these to break every consecutive drawn run,
    // while retaining more than 512 ordinary eligible units overall.
    const auto complete = fixture.many.models;
    for (std::size_t index = 2; index + 1 < fixture.many.models.size(); index += 2) {
        auto& draw = fixture.many.models[index];
        draw.plan.linked.drawn = false;
        draw.model = {};
    }
    compare(true);
    fixture.many.models = complete;
    compare(true);
    // Without detail to choose, the models are listed in bands among the
    // other passes: with every material packed, and with none of them.
    in.unit_marker_pixels = 0;
    compare(false);
    OA_CHECK(!parallel.unit_detail_active && !parallel.passes.model_bands.empty());
    fixture.palette[2 * oa::palette_entry_bytes] ^= uint8_t{17};
    compare(false);
    OA_CHECK(
        std::memcmp(
            canonical.data(), fixture.units.data(), canonical.size() * sizeof(canonical[0])
        ) == 0
    );
}

/// Selects local Enhanced frames independently of the presence of a playout object.
void geometry_shadow_frame_policy() {
    using oa::app::local_geometry_shadow_frame;
    oa::Game game{};
    game.players[0].in_use = 1;
    game.players[0].status = OA_PLAYER_STATUS_LOCAL;
    OA_CHECK(!local_geometry_shadow_frame(game, false, false));
    OA_CHECK(!local_geometry_shadow_frame(game, true, true));
    OA_CHECK(local_geometry_shadow_frame(game, true, false));
    auto& remote = game.players[1];
    remote.in_use = 1;
    remote.status = OA_PLAYER_STATUS_MIRRORED;
    OA_CHECK(!local_geometry_shadow_frame(game, true, false));
    remote.in_use = 0;
    OA_CHECK(local_geometry_shadow_frame(game, true, false));
}

/// Reserves and emits only shadows that can reach the actual shadow map.
void ground_shadows_in_view() {
    constexpr uint32_t population = 20000;
    ShadowViewFixture fixture(population);
    auto& inputs = fixture.inputs;
    std::string error;
    live::Scene expected;
    inputs.draws = &fixture.few;
    OA_CHECK(live::build(inputs, expected, error));
    OA_CHECK(expected.shadow_count == 1 && expected.cards.casts.size() == 1);
    inputs.draws = &fixture.many;
    // Without the test of the view, every shadow is cast: grouped casts take
    // nothing of the geometry budget, however many corners they take.
    live::Scene outside;
    OA_CHECK(live::build(inputs, outside, error));
    OA_CHECK(!outside.out_of_room && outside.cards.casts.size() == population);
    OA_CHECK(outside.cards.cast_corners > oa::app::renderer_live_gpu::largest_vertex_count);
    inputs.geometry_shadows_in_view = true;
    live::Scene actual;
    OA_CHECK(live::build(inputs, actual, error));
    OA_CHECK(actual.unit_detail_active && actual.unit_detail.size() == population);
    OA_CHECK(actual.shadow_count == 1 && actual.cards.casts.size() == 1);
    OA_CHECK(actual.cards.instances.size() == 1);
    OA_CHECK(actual.unit_detail[0].shadow_outside == false);
    for (std::size_t index = 1; index < actual.unit_detail.size(); ++index) {
        OA_CHECK(actual.unit_detail[index].shadow_outside);
        OA_CHECK(actual.unit_detail[index].surface == 0 && actual.unit_detail[index].shadow == 0);
    }
    OA_CHECK(same_card_points(actual.cards, expected.cards));
    OA_CHECK(actual.cards.indices == expected.cards.indices);
    OA_CHECK(
        cast_corner_list(actual.card_types, actual.cards) ==
        cast_corner_list(expected.card_types, expected.cards)
    );
    OA_CHECK(actual.texture_rgba == expected.texture_rgba);
    OA_CHECK(actual.vertices.size() == expected.vertices.size());
    if (actual.vertices.size() == expected.vertices.size())
        OA_CHECK(
            std::memcmp(
                actual.vertices.data(),
                expected.vertices.data(),
                actual.vertices.size() * sizeof(actual.vertices[0])
            ) == 0
        );
    OA_CHECK(actual.cards.units.size() == 1 && expected.cards.units.size() == 1);
    if (actual.cards.units.size() == 1 && expected.cards.units.size() == 1) {
        const auto& a = actual.cards.units[0];
        const auto& b = expected.cards.units[0];
        OA_CHECK(a.unit_id == fixture.units[0].id && a.unit_id == b.unit_id);
        OA_CHECK(
            a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom &&
            a.bounded == b.bounded && a.body_lod == b.body_lod
        );
    }
    // Complex casters retain their original path, even wholly outside.
    fixture.few.models.push_back(fixture.many.models[1]);
    inputs.draws = &fixture.few;
    oa::UnitDef complex_definition{};
    fixture.few.models[1].model.def = &complex_definition;
    for (const uint32_t flags :
         {uint32_t(OA_UNIT_DEF_FLAG_CAN_FLY), uint32_t(OA_UNIT_DEF_FLAG_DIGGER)}) {
        complex_definition.flags = flags;
        OA_CHECK(live::build(inputs, actual, error));
        OA_CHECK(actual.unit_detail.size() == 2);
        if (actual.unit_detail.size() == 2)
            OA_CHECK(!actual.unit_detail[1].shadow_outside);
        OA_CHECK(actual.cards.casts.size() == 2);
    }
    complex_definition.flags = 0;
    fixture.units[1].flags = OA_UNIT_FLAG_BUILDING;
    fixture.state.shadow = oa::present::create_sprite(16, 16);
    OA_CHECK(live::build(inputs, actual, error));
    OA_CHECK(actual.unit_detail.size() == 2);
    if (actual.unit_detail.size() == 2)
        OA_CHECK(!actual.unit_detail[1].shadow_outside);
    OA_CHECK(actual.cards.casts.size() == 3);
}

/// Omitted-only frames still validate their current producer with shadows off.
void preplanned_omission_validation() {
    namespace models = oa::formats::objects3d;
    namespace runtime = oa::sim::model_runtime;
    ShadowViewFixture fixture(1);
    auto& inputs = fixture.inputs;
    auto& draw = fixture.many.models[0];
    fixture.units[0].position = {1024 * fixture.fixed, 0, 1024 * fixture.fixed};
    fixture.many.shadow_level = 0;
    inputs.graphics_flags = 0;
    inputs.geometry_shadow_metadata = inputs.geometry_shadows_in_view = true;
    std::string error;
    live::Scene ordinary;
    OA_CHECK(live::build(inputs, ordinary, error));
    OA_CHECK(ordinary.cards.instances.empty() && ordinary.cards.units.empty());
    OA_CHECK(live::cached_card_type(ordinary.card_types, fixture.instance, fixture.prepared));
    // This is the caller's record shape: retain references and list position,
    // but no linked plan, transformed snapshot or deferred-image requirement.
    draw.plan = {};
    draw.shown_position = fixture.units[0].position;
    draw.preplan_omitted = true;
    OA_CHECK(!fixture.state.deferred_image);
    live::Scene omitted;
    OA_CHECK(live::build(inputs, omitted, error));
    OA_CHECK(omitted.cards.instances.empty() && omitted.cards.units.empty());
    OA_CHECK(omitted.cards.casts.empty() && omitted.cards.markers.empty());
    OA_CHECK(omitted.unit_ranges.empty() && omitted.model_count == 0);
    OA_CHECK(same_on_card(omitted, ordinary, inputs));
    OA_CHECK(omitted.card_types.draw_types.size() == 1);
    if (omitted.card_types.draw_types.size() == 1)
        OA_CHECK(omitted.card_types.draw_types[0] >= 0);
    // A retained proof is insufficient after the ordinary registry trim.
    // An omitted record must recreate its supported type in the same build.
    const auto revision = omitted.card_types.revision;
    omitted.card_types.records.resize((live::card_records_kept + 1) * 2);
    OA_CHECK(live::build(inputs, omitted, error));
    OA_CHECK(omitted.card_types.revision != revision);
    OA_CHECK(live::cached_card_type(omitted.card_types, fixture.instance, fixture.prepared));
    OA_CHECK(omitted.card_types.records.size() / 2 <= live::card_records_kept);
    OA_CHECK(same_on_card(omitted, ordinary, inputs));
    const auto refuses_omission = [&] {
        error.clear();
        OA_CHECK(!live::build(inputs, omitted, error));
        OA_CHECK(!omitted.out_of_room);
        OA_CHECK(error.find("preplanned model needs its ordinary plan") != std::string::npos);
    };
    // These are Scene-level controls: no Runtime producer guard can mask an
    // accidental early return in the shadow/deferred-image verifier.
    inputs.models_on_card = false;
    refuses_omission();
    inputs.models_on_card = true;
    inputs.geometry_shadow_metadata = false;
    refuses_omission();
    inputs.geometry_shadow_metadata = true;
    inputs.geometry_shadows_in_view = false;
    refuses_omission();
    inputs.geometry_shadows_in_view = true;
    OA_CHECK(live::build(inputs, omitted, error));
    // A different, valid native model can exceed the GPU type's vertex
    // field. It must be refused after trimming, despite the prior proof.
    auto unsupported_source = std::make_shared<models::Model>(*fixture.source);
    unsupported_source->objects[0].vertices.resize(
        (std::size_t{1} << oa::app::renderer_live_gpu::model_piece_shift) + 1
    );
    auto unsupported = runtime::make_instance(unsupported_source);
    unsupported.rebuild_transforms();
    draw.model.instance = &unsupported;
    omitted.card_types.records.resize((live::card_records_kept + 1) * 2);
    refuses_omission();
    OA_CHECK(omitted.card_types.draw_types.size() == 1);
    if (omitted.card_types.draw_types.size() == 1)
        OA_CHECK(omitted.card_types.draw_types[0] < 0);
    // Untagged false-linked records keep their ordinary harmless behavior.
    draw.preplan_omitted = false;
    OA_CHECK(live::build(inputs, omitted, error));
    OA_CHECK(same_on_card(omitted, ordinary, inputs));
    draw.model.instance = &fixture.instance;
    draw.preplan_omitted = true;
    OA_CHECK(live::build(inputs, omitted, error));
    OA_CHECK(same_on_card(omitted, ordinary, inputs));
}

/// With its models on the card, a battle's units cast their shadows on the
/// card rather than as decals: a vehicle its picture's pieces, cached and
/// visible, without its walls of the image key; a building its cached
/// pieces sheared, walls and all, its picture taken out at the
/// silhouette's depth; a unit under the water and a digger only above the
/// water and the ground, where their pictures have a depth plane; each
/// cast nearer than the one before, at the frame's shadow level. An
/// aircraft's soft shadow stays a decal; a floater and a type that casts
/// none cast nothing. Everything but the decals the card casts is the same
/// as the frame drawn with its models in the vertices.
void shadows_on_card() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    Fixture battle;
    auto& map = battle.map;
    map.attribute_width = map.attribute_height = 16;
    map.tile_width = map.tile_height = 8;
    map.tile_indices.assign(64, 0);
    map.attributes.resize(256);
    for (auto& attribute : map.attributes)
        attribute.height = 20;
    map.sea_level = 0;
    auto& in = battle.inputs;
    in.right = in.bottom = 256;
    in.sight.mapping = in.sight.line_of_sight = false;
    in.graphics_flags = drawing::graphics_shadows | drawing::graphics_vehicle_shadows;
    in.sea_level = 30;
    // A body and a turret, the turret moving and so out of the cached picture.
    auto source = std::make_shared<models::Model>();
    source->objects.resize(2);
    auto& body = source->objects[0];
    body.first_child = 1;
    body.vertices = {{0, 0, 0}, {6 * fixed, 0, 0}, {6 * fixed, 4 * fixed, 0}, {0, 4 * fixed, 0}};
    body.primitives.resize(2);
    body.primitives[0].vertex_indices = {0, 1, 2, 3};
    body.primitives[1].vertex_indices = {0, 1, 2};
    auto& turret = source->objects[1];
    turret.parent = 0;
    turret.offset_from_parent = {2 * fixed, 4 * fixed, 0};
    turret.vertices = {{0, 0, 0}, {fixed, 0, 0}, {0, fixed, 0}};
    turret.primitives.resize(1);
    turret.primitives[0].vertex_indices = {0, 1, 2};
    drawing::PreparedModel prepared;
    prepared.objects.resize(2);
    const auto colour = [](uint32_t index, uint8_t color) {
        drawing::PreparedPrimitive primitive;
        primitive.source_index = index;
        primitive.flags = drawing::primitive_colored;
        primitive.color = color;
        return primitive;
    };
    prepared.objects[0].primitives = {colour(0, 40), colour(1, drawing::image_key)};
    prepared.objects[1].primitives = {colour(0, 41)};

    enum Kind : std::size_t {
        vehicle,
        building,
        under_water,
        digger,
        aircraft,
        floater,
        none,
        kinds
    };

    std::array<runtime::Instance, kinds> instances{};
    std::array<oa::Unit, kinds> units{};
    std::array<oa::UnitDef, kinds> definitions{};
    std::array<drawing::ModelState, kinds> states{};
    battle.draws.models.resize(kinds);
    for (std::size_t kind = 0; kind < kinds; ++kind) {
        auto& instance = instances[kind] = runtime::make_instance(source);
        instance.pieces()[1].flags &=
            static_cast<uint16_t>(~static_cast<uint16_t>(runtime::PieceFlag::cached));
        instance.rebuild_transforms();
        auto& unit = units[kind];
        unit.id = static_cast<uint16_t>(kind + 1);
        unit.type_index = 1;
        unit.position = {static_cast<int32_t>(30 + kind * 28) * fixed, 20 * fixed, 60 * fixed};
        auto& state = states[kind];
        state.image = oa::present::create_sprite(8, 8);
        state.shadow = oa::present::create_sprite(8, 8);
        auto& draw = battle.draws.models[kind];
        draw.model.unit = &unit;
        draw.model.instance = &instance;
        draw.model.prepared = &prepared;
        draw.model.state = &state;
        draw.model.def = &definitions[kind];
        draw.plan.linked.drawn = true;
        draw.plan.model.from_image = true;
        draw.plan.model.ground = 20;
    }
    units[building].flags = OA_UNIT_FLAG_BUILDING;
    units[under_water].position.y = 26 * fixed;
    drawing::allocate_depth_image(states[under_water].image, 8, 8);
    definitions[digger].flags = OA_UNIT_DEF_FLAG_DIGGER;
    drawing::allocate_depth_image(states[digger].image, 8, 8);
    definitions[aircraft].flags = OA_UNIT_DEF_FLAG_CAN_FLY;
    units[aircraft].position.y = 90 * fixed;
    definitions[floater].flags = OA_UNIT_DEF_FLAG_FLOATER;
    definitions[none].flags = OA_UNIT_DEF_FLAG_NO_SHADOW;
    // The frame's own materials, the decals' shadows, in rows of their own.
    live::Scene vertices_scene;
    live::Scene card_scene;
    for (auto* scene : {&vertices_scene, &card_scene}) {
        scene->texture_width = scene->texture_height = 4096;
        scene->frame_rows = 64;
    }
    in.models_on_card = false;
    OA_CHECK(live::build(in, vertices_scene, battle.error));
    in.models_on_card = true;
    OA_CHECK(live::build(in, card_scene, battle.error));
    const auto& cards = card_scene.cards;
    // A vehicle, a building's two, the unit under the water and the digger.
    OA_CHECK(cards.casts.size() == 5);
    OA_CHECK(cards.cast_depths == 4);
    OA_CHECK(vertices_scene.shadow_count == 5 && card_scene.shadow_count == 5);
    using oa::app::renderer_live_gpu::shadow_cast_cut;
    using oa::app::renderer_live_gpu::shadow_cast_picture;
    using oa::app::renderer_live_gpu::shadow_cast_sheared;
    const auto& casts = cards.casts;
    OA_CHECK(casts[0].kind == shadow_cast_picture && casts[0].light == 0.5F);
    OA_CHECK(casts[1].kind == shadow_cast_cut && casts[1].light == 1.0F);
    OA_CHECK(casts[2].kind == shadow_cast_sheared && casts[2].light == 0.5F);
    OA_CHECK(casts[1].depth == casts[2].depth);
    OA_CHECK(casts[0].depth > casts[1].depth && casts[2].depth > casts[3].depth);
    OA_CHECK(casts[3].depth > casts[4].depth);
    OA_CHECK(casts[0].base == 20 && casts[0].ground_half == 10);
    OA_CHECK(casts[0].least_height < -1e30F);
    OA_CHECK(casts[3].least_height == 4.0F);
    OA_CHECK(casts[4].least_height == 0.0F);
    // The picture: the body's quad alone (its triangle is a wall of the
    // image key, the turret not cached); the silhouette: the body's quad
    // and triangle.
    std::vector<uint32_t> per_cast(casts.size(), 0);
    for (const auto corner : cast_corner_list(card_scene.card_types, cards))
        ++per_cast[corner >> 32];
    OA_CHECK(per_cast == (std::vector<uint32_t>{6, 6, 9, 6, 6}));
    // The aircraft's soft shadow stays a decal.
    OA_CHECK(card_scene.vertices.size() > cards.shadow_vertex);
    // Without the aircraft, the frame is the other's less its decals.
    units[aircraft].position.y = 20 * fixed;
    definitions[aircraft].flags = OA_UNIT_DEF_FLAG_NO_SHADOW;
    in.models_on_card = false;
    OA_CHECK(live::build(in, vertices_scene, battle.error));
    in.models_on_card = true;
    OA_CHECK(live::build(in, card_scene, battle.error));
    const auto card = card_frame(card_scene).vertices;
    const auto& all = vertices_scene.vertices;
    const std::size_t first = card_scene.cards.shadow_vertex;
    OA_CHECK(first == card_scene.terrain_vertex_count);
    OA_CHECK(all.size() > card.size() && card.size() > first);
    const auto same = [](const auto* a, const auto* b, std::size_t count) {
        return std::memcmp(a, b, count * sizeof(oa::app::renderer_live_gpu::Vertex)) == 0;
    };
    OA_CHECK(same(card.data(), all.data(), first));
    OA_CHECK(same(
        card.data() + first, all.data() + all.size() - (card.size() - first), card.size() - first
    ));
    // The shadows' map spans the part of the map the frame shows.
    const auto& shadow_map = card_scene.cards.shadow_map;
    OA_CHECK(shadow_map.left == in.left && shadow_map.top == in.top && shadow_map.scale == 1);
    OA_CHECK(shadow_map.width == uint32_t(in.right - in.left));
    // A completed ground unit above the sea can retain the image's frame
    // while the card casts its shadow from the same cached pieces.
    in.sea_level = 0;
    live::Scene pixels_shadow;
    live::Scene deferred_shadow;
    OA_CHECK(live::build(in, pixels_shadow, battle.error));
    auto& vehicle_draw = battle.draws.models[vehicle];
    auto& vehicle_state = states[vehicle];
    auto retained_image = std::move(vehicle_state.image);
    vehicle_state.image = {};
    vehicle_state.deferred_image = drawing::ImageFrame{
        retained_image.sprite.width,
        retained_image.sprite.height,
        retained_image.sprite.origin_x,
        retained_image.sprite.origin_y
    };
    vehicle_state.deferred_image_depth = retained_image.sprite.aux != nullptr;
    in.geometry_shadow_metadata = true;
    OA_CHECK(live::build(in, deferred_shadow, battle.error));
    OA_CHECK(vehicle_state.image.sprite.data == nullptr);
    OA_CHECK(vehicle_state.image.pixels.empty());
    OA_CHECK(pixels_shadow.shadow_count != 0);
    OA_CHECK(pixels_shadow.shadow_count == deferred_shadow.shadow_count);
    OA_CHECK(pixels_shadow.vertices.size() == deferred_shadow.vertices.size());
    if (pixels_shadow.vertices.size() == deferred_shadow.vertices.size())
        OA_CHECK(same(
            pixels_shadow.vertices.data(),
            deferred_shadow.vertices.data(),
            pixels_shadow.vertices.size()
        ));
    OA_CHECK(pixels_shadow.texture_rgba == deferred_shadow.texture_rgba);
    OA_CHECK(same_card_points(pixels_shadow.cards, deferred_shadow.cards));
    OA_CHECK(pixels_shadow.cards.indices == deferred_shadow.cards.indices);
    OA_CHECK(pixels_shadow.cards.piece_frames == deferred_shadow.cards.piece_frames);
    OA_CHECK(pixels_shadow.cards.textures == deferred_shadow.cards.textures);
    OA_CHECK(
        cast_corner_list(pixels_shadow.card_types, pixels_shadow.cards) ==
        cast_corner_list(deferred_shadow.card_types, deferred_shadow.cards)
    );
    OA_CHECK(pixels_shadow.cards.cast_depths == deferred_shadow.cards.cast_depths);
    OA_CHECK(
        std::equal(
            pixels_shadow.cards.casts.begin(),
            pixels_shadow.cards.casts.end(),
            deferred_shadow.cards.casts.begin(),
            deferred_shadow.cards.casts.end(),
            [](const auto& a, const auto& b) {
                return a.instance == b.instance && a.kind == b.kind && a.base == b.base &&
                       a.ground_half == b.ground_half && a.least_height == b.least_height &&
                       a.light == b.light && a.depth == b.depth && a.across == b.across &&
                       a.down == b.down;
            }
        )
    );
    OA_CHECK(pixels_shadow.cards.cast_listed == deferred_shadow.cards.cast_listed);
    OA_CHECK(
        std::equal(
            pixels_shadow.cards.cast_groups.begin(),
            pixels_shadow.cards.cast_groups.end(),
            deferred_shadow.cards.cast_groups.begin(),
            deferred_shadow.cards.cast_groups.end(),
            [](const auto& a, const auto& b) {
                return a.first_listed == b.first_listed && a.listed_count == b.listed_count &&
                       a.corner_count == b.corner_count;
            }
        )
    );
    // Picking consumes the same emitted faces and bounds; shadows retain
    // their original position among those faces.
    OA_CHECK(
        std::equal(
            pixels_shadow.cards.units.begin(),
            pixels_shadow.cards.units.end(),
            deferred_shadow.cards.units.begin(),
            deferred_shadow.cards.units.end(),
            [](const live::CardUnit& a, const live::CardUnit& b) {
                return a.unit_id == b.unit_id && a.vertex == b.vertex && a.instance == b.instance &&
                       a.type == b.type && a.first_index == b.first_index &&
                       a.index_count == b.index_count && a.left == b.left && a.top == b.top &&
                       a.right == b.right && a.bottom == b.bottom && a.bounded == b.bounded &&
                       a.body_lod == b.body_lod;
            }
        )
    );
    // The drawn interpolation can be below the sea while the canonical
    // endpoint is above it. Eligibility follows the actual shown position.
    vehicle_draw.shown_position = units[vehicle].position;
    vehicle_draw.shown_position->y = -fixed;
    OA_CHECK(units[vehicle].position.y >= 0);
    OA_CHECK(!live::build(in, deferred_shadow, battle.error));
    OA_CHECK(!battle.error.empty());
    vehicle_draw.shown_position.reset();
    definitions[vehicle].flags = OA_UNIT_DEF_FLAG_CAN_HOVER;
    OA_CHECK(!live::build(in, deferred_shadow, battle.error));
    definitions[vehicle].flags = 0;
    units[vehicle].build_remaining = 0.5F;
    OA_CHECK(!live::build(in, deferred_shadow, battle.error));
    units[vehicle].build_remaining = 0;
    units[vehicle].attach_parent = 1;
    OA_CHECK(!live::build(in, deferred_shadow, battle.error));
    units[vehicle].attach_parent = 0;
    units[vehicle].attach_first_child = 2;
    OA_CHECK(!live::build(in, deferred_shadow, battle.error));
    units[vehicle].attach_first_child = 0;
    // Removing the current GPU producer must refuse the deferred shadow
    // rather than quietly losing it.
    in.models_on_card = false;
    OA_CHECK(!live::build(in, deferred_shadow, battle.error));
    OA_CHECK(!battle.error.empty());
    in.models_on_card = true;
    // An otherwise valid model larger than a GPU type's vertex field is
    // still drawable through the ordinary path, but cannot borrow support.
    auto unsupported_source = std::make_shared<models::Model>(*source);
    unsupported_source->objects[0].vertices.resize(
        (std::size_t{1} << oa::app::renderer_live_gpu::model_piece_shift) + 1
    );
    auto unsupported = runtime::make_instance(unsupported_source);
    unsupported.rebuild_transforms();
    // The planner's retained-type proof reads a warmed registry without
    // creating types, borrowing another model's ownership or allocating.
    live::CardTypes cold_types;
    live::CardTypes unsupported_types;
    OA_CHECK(live::card_type(unsupported_types, unsupported, prepared) == -1);
    auto different_prepared = prepared;
    const std::shared_ptr<const models::Model> borrowed_model(source.get(), [](const auto*) {});
    const auto borrowed = runtime::make_instance(borrowed_model);
    auto reordered = runtime::make_instance(source);
    std::swap(reordered.pieces()[0].object_index, reordered.pieces()[1].object_index);
    const auto& retained = pixels_shadow.card_types;
    const auto saved_records = retained.records;
    const auto saved_by_model = retained.by_model;
    const auto saved_type_count = retained.types.size();
    const auto saved_revision = retained.revision;
    const auto unsupported_records = unsupported_types.records;
    const auto unsupported_models = unsupported_types.by_model;
    const auto unsupported_type_count = unsupported_types.types.size();
    const auto unsupported_revision = unsupported_types.revision;
    std::array<bool, 6> supported{};
    ground_allocations = refused_ground_allocations = 0;
    ground_allocation_to_refuse = std::numeric_limits<std::size_t>::max();
    watch_ground_allocations = true;
    supported[0] = live::cached_card_type(cold_types, instances[vehicle], prepared);
    supported[1] = live::cached_card_type(retained, instances[vehicle], prepared);
    supported[2] = live::cached_card_type(retained, instances[vehicle], different_prepared);
    supported[3] = live::cached_card_type(retained, borrowed, prepared);
    supported[4] = live::cached_card_type(retained, reordered, prepared);
    supported[5] = live::cached_card_type(unsupported_types, unsupported, prepared);
    watch_ground_allocations = false;
    OA_CHECK(ground_allocations == 0 && refused_ground_allocations == 0);
    OA_CHECK((supported == std::array<bool, 6>{false, true, false, false, false, false}));
    OA_CHECK(cold_types.types.empty() && cold_types.records.empty() && cold_types.by_model.empty());
    OA_CHECK(cold_types.revision == 0);
    OA_CHECK(retained.records == saved_records && retained.by_model == saved_by_model);
    OA_CHECK(retained.types.size() == saved_type_count && retained.revision == saved_revision);
    OA_CHECK(unsupported_types.records == unsupported_records);
    OA_CHECK(unsupported_types.by_model == unsupported_models);
    OA_CHECK(unsupported_types.types.size() == unsupported_type_count);
    OA_CHECK(unsupported_types.revision == unsupported_revision);
    vehicle_draw.model.instance = &unsupported;
    OA_CHECK(!live::build(in, deferred_shadow, battle.error));
    OA_CHECK(!battle.error.empty());
    // The existing metadata path needs no GPU shadow producer when all
    // shadows are disabled, including for an unsupported model type.
    const auto shadow_flags = in.graphics_flags;
    in.graphics_flags = 0;
    OA_CHECK(live::build(in, deferred_shadow, battle.error));
    OA_CHECK(deferred_shadow.cards.casts.empty() && deferred_shadow.shadow_count == 0);
    in.graphics_flags = shadow_flags;
    vehicle_draw.model.instance = &instances[vehicle];
    vehicle_state.image = std::move(retained_image);
    vehicle_state.deferred_image.reset();
    vehicle_state.deferred_image_depth = false;
    // Each excluded class keeps its pixel-backed path. A deferred image
    // with such a class is refused before any shadow reader runs.
    for (const auto kind : {building, digger, aircraft, floater, under_water}) {
        in.sea_level = kind == under_water ? 30 : 0;
        auto& excluded = battle.draws.models[kind];
        const auto prior_flags = definitions[kind].flags;
        if (kind == aircraft)
            definitions[kind].flags = OA_UNIT_DEF_FLAG_CAN_FLY;
        OA_CHECK(live::build(in, pixels_shadow, battle.error));
        auto& excluded_state = *excluded.model.state;
        auto pixels = std::move(excluded_state.image);
        excluded_state.image = {};
        excluded_state.deferred_image = drawing::ImageFrame{
            pixels.sprite.width,
            pixels.sprite.height,
            pixels.sprite.origin_x,
            pixels.sprite.origin_y
        };
        excluded_state.deferred_image_depth = pixels.sprite.aux != nullptr;
        OA_CHECK(!live::build(in, deferred_shadow, battle.error));
        OA_CHECK(!battle.error.empty());
        excluded_state.image = std::move(pixels);
        excluded_state.deferred_image.reset();
        excluded_state.deferred_image_depth = false;
        definitions[kind].flags = prior_flags;
    }
    in.sea_level = 0;
    in.geometry_shadow_metadata = false;
    // Shadows off, none is cast.
    in.graphics_flags = 0;
    OA_CHECK(live::build(in, card_scene, battle.error));
    OA_CHECK(card_scene.cards.casts.empty() && card_scene.shadow_count == 0);
}

/// Aircraft shadows keep their silhouette at full alpha at every altitude,
/// soften only their edge, a pixel more high up, and receive on water at
/// the vehicles' own shadow opacity.
void aircraft_shadow_altitude() {
    namespace shadow = oa::app::renderer_aircraft_shadow;
    for (const float height : {0.0F, 16.0F, 48.0F, 95.0F})
        OA_CHECK(shadow::edge_radius(height) == shadow::narrow_edge_radius);
    for (const float height : {96.0F, 110.0F, 220.0F, 4096.0F})
        OA_CHECK(shadow::edge_radius(height) == shadow::wide_edge_radius);
    OA_CHECK(shadow::edge_radius(std::nanf("")) == shadow::narrow_edge_radius);
    const std::array<uint8_t, 9> mask{0, 1, 0, 1, 1, 1, 0, 1, 0};
    const auto soft = shadow::soften(mask, 3, 3, 2);
    OA_CHECK(soft.size() == 11 * 11);
    // Every pixel of the cross, its one-pixel arms too, stays opaque; the
    // pixel above its top arm and the one between two arms take part of
    // the edge.
    for (std::size_t i = 0; i < mask.size(); ++i)
        if (mask[i] != 0)
            OA_CHECK(soft[(i / 3 + 4) * 11 + i % 3 + 4] == 255);
    const uint8_t beside = soft[3 * 11 + 5];
    const uint8_t corner = soft[4 * 11 + 4];
    OA_CHECK(beside > 0 && beside < 255);
    OA_CHECK(corner > 0 && corner < 255);
    OA_CHECK(soft.front() == 0 && soft.back() == 0);
    OA_CHECK(shadow::soften(mask, 3, 3, 1).size() == 7 * 7);
    Fixture fixture;
    oa::present::model::ModelState state{};
    state.image = oa::present::create_sprite(8, 8);
    state.image.sprite.key = 1;
    std::fill(state.image.pixels.begin(), state.image.pixels.end(), 0);
    constexpr int32_t fixed = 65536;
    oa::Unit unit{};
    unit.position = {16 * fixed, 104 * fixed, 16 * fixed};
    oa::UnitDef definition{};
    definition.flags = OA_UNIT_DEF_FLAG_CAN_FLY;
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.unit = &unit;
    draw.model.def = &definition;
    draw.model.state = &state;
    draw.plan.linked.drawn = true;
    draw.plan.model.from_image = true;
    fixture.inputs.sea_level = 8;
    fixture.inputs.graphics_flags =
        oa::present::model::graphics_shadows | oa::present::model::graphics_vehicle_shadows;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.shadow_count == 1);
    OA_CHECK(fixture.scene.frame.aircraft_shadows.size() == 1);
    for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
         ++i) {
        const auto& vertex = fixture.scene.vertices[i];
        OA_CHECK(std::abs(vertex.height - 8.05F) < tolerance);
        OA_CHECK(std::abs(vertex.opacity - 0.5F) < tolerance);
        OA_CHECK(vertex.terrain_size == -1);
    }
    const auto revision = fixture.scene.texture_revision;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.texture_revision == revision);
}

/// With New unit shadows off an aircraft casts the game's shadow: its plain
/// silhouette, laid on the ground under it rather than on the water, at the
/// vehicles' opacity and with no soft edge, as every other unit's.
void aircraft_shadow_as_the_game_casts_it() {
    Fixture fixture;
    oa::present::model::ModelState state{};
    state.image = oa::present::create_sprite(8, 8);
    state.image.sprite.key = 1;
    std::fill(state.image.pixels.begin(), state.image.pixels.end(), 0);
    constexpr int32_t fixed = 65536;
    oa::Unit unit{};
    unit.position = {16 * fixed, 104 * fixed, 16 * fixed};
    oa::UnitDef definition{};
    definition.flags = OA_UNIT_DEF_FLAG_CAN_FLY;
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.unit = &unit;
    draw.model.def = &definition;
    draw.model.state = &state;
    draw.plan.linked.drawn = true;
    draw.plan.model.from_image = true;
    fixture.inputs.sea_level = 8;
    fixture.inputs.graphics_flags =
        oa::present::model::graphics_shadows | oa::present::model::graphics_vehicle_shadows;
    fixture.inputs.new_unit_shadows = false;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.shadow_count == 1);
    OA_CHECK(fixture.scene.frame.aircraft_shadows.empty());
    OA_CHECK(fixture.scene.vertices.size() > fixture.scene.terrain_vertex_count);
    for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
         ++i) {
        const auto& vertex = fixture.scene.vertices[i];
        OA_CHECK(vertex.height < 8.0F);
        OA_CHECK(std::abs(vertex.opacity - 0.5F) < tolerance);
        OA_CHECK(vertex.terrain_size != -1);
    }
}

/// Crops cover their intersecting cells but never leave the map, and invalid inputs fail cleanly.
void bounds_and_invalid_inputs() {
    Fixture fixture;
    fixture.inputs.left = -100;
    fixture.inputs.top = -100;
    fixture.inputs.right = 100;
    fixture.inputs.bottom = 100;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == 24);
    fixture.inputs.left = 17;
    fixture.inputs.top = 17;
    fixture.inputs.right = 31;
    fixture.inputs.bottom = 31;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == 6);
    for (const auto& vertex : fixture.scene.vertices) {
        OA_CHECK(vertex.x >= 16 && vertex.x <= 32);
        const float painted_y = vertex.z - vertex.height * 0.5F;
        OA_CHECK(painted_y >= 16 && painted_y <= 32);
    }
    fixture.inputs.left = tile_edge;
    fixture.inputs.right = tile_edge;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.empty());
    fixture.inputs.left = 40;
    OA_CHECK(!live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(!fixture.error.empty());
    OA_CHECK(fixture.scene.vertices.empty());
    fixture.inputs.left = 0;
    fixture.inputs.map = nullptr;
    OA_CHECK(!live::build(fixture.inputs, fixture.scene, fixture.error));
    fixture.inputs.map = &fixture.map;
    fixture.map.attributes.clear();
    OA_CHECK(!live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.terrain_vertex_count == 0);
}

/// Surface effects follow sea height, clip beaches and vanish when disabled or distant.
void water_surface_bounds() {
    Fixture fixture;
    fixture.inputs.sea_level = 8;
    fixture.inputs.water.ripples = fixture.inputs.water.coastal_waves = 1;
    fixture.map.attributes[1].height = fixture.map.attributes[3].height = 16;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    std::size_t water_vertices{};
    bool coast{};
    for (const auto& vertex : fixture.scene.vertices) {
        if (vertex.terrain_size != -2)
            continue;
        ++water_vertices;
        OA_CHECK(std::abs(vertex.height - 8.05F) < tolerance);
        OA_CHECK(vertex.x <= 8 + tolerance);
        OA_CHECK(vertex.terrain_x >= 0);
        coast |= vertex.terrain_x == 0;
    }
    OA_CHECK(water_vertices > 0);
    OA_CHECK(coast);
    // Deep water takes no sheet: the coastal foam lies on the shallows
    // alone, so however far out the view, the sheet's budget holds the
    // whole shore.
    fixture.inputs.sea_level = 64;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(
        std::none_of(
            fixture.scene.vertices.begin(), fixture.scene.vertices.end(), [](const auto& vertex) {
                return vertex.terrain_size == -2;
            }
        )
    );
    fixture.inputs.sea_level = 8;
    fixture.inputs.water.detail = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count);
    fixture.inputs.water.detail = 1;
    fixture.inputs.water.ripples = fixture.inputs.water.coastal_waves = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count);
    // Water ripples lay no sheet over the water: the vertex stage moves the
    // ground's own art.
    fixture.inputs.water.ripples = 1;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count);
    fixture.inputs.water.coastal_waves = 1;
    fixture.mapped[0] = fixture.coverage[0] = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    for (const auto& vertex : fixture.scene.vertices)
        if (vertex.terrain_size == -2)
            OA_CHECK(vertex.brightness == 0);
}

/// Shot disturbances stay on water, age with simulation ticks and obey current visibility.
void water_disturbance_visibility() {
    Fixture fixture;
    fixture.inputs.sea_level = 8;
    fixture.inputs.water.ripples = 1;
    fixture.inputs.tick = 8;
    const std::array events{oa::app::renderer_water::Disturbance{
        16, 16, 0, 1, oa::app::renderer_water::Kind::water_impact
    }};
    fixture.inputs.water_disturbances = events;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    std::size_t disturbance_vertices{};
    bool splash{};
    for (const auto& vertex : fixture.scene.vertices) {
        if (vertex.terrain_size != -4)
            continue;
        ++disturbance_vertices;
        OA_CHECK(vertex.terrain_x >= 0);
        OA_CHECK(vertex.height >= fixture.inputs.sea_level);
        splash |= vertex.height > fixture.inputs.sea_level + 1;
    }
    OA_CHECK(disturbance_vertices > 0 && disturbance_vertices <= 306);
    OA_CHECK(splash);
    fixture.inputs.tick = 60;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(
        std::none_of(
            fixture.scene.vertices.begin(), fixture.scene.vertices.end(), [](const auto& vertex) {
                return vertex.terrain_size == -4;
            }
        )
    );
    fixture.inputs.tick = 8;
    fixture.coverage[0] = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(
        std::none_of(
            fixture.scene.vertices.begin(), fixture.scene.vertices.end(), [](const auto& vertex) {
                return vertex.terrain_size == -4;
            }
        )
    );
    fixture.coverage[0] = 1;
    fixture.inputs.water.detail = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(
        std::none_of(
            fixture.scene.vertices.begin(), fixture.scene.vertices.end(), [](const auto& vertex) {
                return vertex.terrain_size == -4;
            }
        )
    );
}

/// Only visible floating models reflect, and reflected triangles never become picking targets.
void naval_reflection_visibility() {
    Fixture fixture;
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    source->objects[0].vertices = {
        {0, 0, 0},
        {fixed, 0, 0},
        {0, fixed, 0},
        {0, fixed, 0},
        {0, fixed, -4 * fixed},
        {4 * fixed, fixed, 0}
    };
    source->objects[0].primitives.resize(1);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2};
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    drawing::PreparedModel prepared{};
    prepared.objects.resize(1);
    prepared.objects[0].primitives.resize(1);
    prepared.objects[0].primitives[0].flags = drawing::primitive_colored;
    prepared.objects[0].primitives[0].color = ground_index;
    oa::Unit unit{};
    unit.id = 7;
    unit.position = {8 * fixed, 9 * fixed, 16 * fixed};
    oa::UnitDef definition{};
    definition.flags = OA_UNIT_DEF_FLAG_FLOATER;
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.instance = &instance;
    draw.model.prepared = &prepared;
    draw.model.unit = &unit;
    draw.model.def = &definition;
    draw.plan.linked.drawn = true;
    fixture.inputs.sea_level = 8;
    fixture.inputs.water.reflections = 1;
    fixture.inputs.view_direction = {0, 1, 0.5F};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    std::size_t reflections{};
    for (const auto& vertex : fixture.scene.vertices) {
        if (vertex.terrain_size != -3)
            continue;
        ++reflections;
        OA_CHECK(std::abs(vertex.height - 8.12F) < tolerance);
        OA_CHECK(vertex.terrain_x > 0);
        OA_CHECK(
            vertex.opacity > oa::app::renderer_water_appearance::reflection_opacity * 0.97F &&
            vertex.opacity <= oa::app::renderer_water_appearance::reflection_opacity
        );
    }
    OA_CHECK(reflections == 3);
    OA_CHECK(fixture.scene.unit_ranges.size() == 1);
    OA_CHECK(fixture.scene.unit_ranges[0].vertex_count == 3);
    const auto reflected_begin = fixture.scene.terrain_vertex_count + 3;
    for (std::size_t i = 0; i < 3; ++i) {
        const auto& original = fixture.scene.vertices[fixture.scene.terrain_vertex_count + i];
        const auto& reflected = fixture.scene.vertices[reflected_begin + i];
        const float mirrored_screen =
            original.z - (2 * fixture.inputs.sea_level - original.height) * 0.5F;
        OA_CHECK(
            std::abs(reflected.z - reflected.height * 0.5F + 0.06F - mirrored_screen) < tolerance
        );
    }
    // The former elevation cutoff must not remove reflections abruptly.
    float previous_opacity{};
    for (float elevation : {0.201F, 0.199F, 0.12F, 0.06F}) {
        fixture.inputs.view_direction = {0, elevation, 0.5F};
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        float opacity{};
        for (const auto& vertex : fixture.scene.vertices)
            if (vertex.terrain_size == -3) {
                opacity = std::max(opacity, vertex.opacity);
                OA_CHECK(std::isfinite(vertex.x) && std::isfinite(vertex.z));
            }
        OA_CHECK(opacity > 0);
        if (previous_opacity > 0)
            OA_CHECK(opacity <= previous_opacity + tolerance);
        if (elevation == 0.199F)
            OA_CHECK(std::abs(opacity - previous_opacity) < tolerance);
        previous_opacity = opacity;
    }
    fixture.inputs.view_direction = {0, 1, 0.5F};
    // A hull face intersecting the waterline retains its above-water portion.
    instance.pieces()[0].transformed_vertices[2].y = -2 * fixed;
    source->objects[0].primitives[0].vertex_indices = {0, 2, 1};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(
        std::count_if(
            fixture.scene.vertices.begin(), fixture.scene.vertices.end(), [](const auto& vertex) {
                return vertex.terrain_size == -3;
            }
        ) == 6
    );
    instance.pieces()[0].transformed_vertices[2].y = fixed;
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2};
    // An underside is invisible to the direct camera but visible in the reflection.
    source->objects[0].primitives.resize(2);
    source->objects[0].primitives[1].vertex_indices = {3, 4, 5};
    prepared.objects[0].primitives.resize(2);
    prepared.objects[0].primitives[1] = prepared.objects[0].primitives[0];
    prepared.objects[0].primitives[1].source_index = 1;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.unit_ranges[0].vertex_count == 3);
    OA_CHECK(
        std::count_if(
            fixture.scene.vertices.begin(), fixture.scene.vertices.end(), [](const auto& vertex) {
                return vertex.terrain_size == -3;
            }
        ) == 6
    );
    definition.flags = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count + 3);
    definition.flags = OA_UNIT_DEF_FLAG_FLOATER;
    draw.plan.linked.drawn = false;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count);
    draw.plan.linked.drawn = true;
    drawing::ModelState state;
    state.image = oa::present::create_sprite(8, 8);
    draw.model.state = &state;
    draw.plan.model.from_image = true;
    for (auto& primitive : prepared.objects[0].primitives)
        primitive.color = alternate_index;
    check_deferred_image_draw(fixture.inputs, state);
}

/// A lit building's faces cut into their shade rows' bands stay closed:
/// the textured faces' bands and the colour face cut along the same lines
/// meet each other and their neighbours at the same points, so the edges
/// the triangles leave unshared are the building's outline, as unshaded.
void model_shade_seams() {
    Fixture fixture;
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    // A roof of two textured slopes over a ridge, a flat colour apron along
    // its foot and a gable at one end, whose normal turns the rows at that
    // end of every edge the faces share.
    source->objects[0].vertices = {
        {0, 0, 0},
        {4 * fixed, 0, 0},
        {4 * fixed, 2 * fixed, 2 * fixed},
        {0, 2 * fixed, 2 * fixed},
        {4 * fixed, 0, 4 * fixed},
        {0, 0, 4 * fixed},
        {4 * fixed, 0, 6 * fixed},
        {0, 0, 6 * fixed}
    };
    source->objects[0].primitives.resize(4);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2, 3};
    source->objects[0].primitives[1].vertex_indices = {3, 2, 4, 5};
    source->objects[0].primitives[2].vertex_indices = {5, 4, 6, 7};
    source->objects[0].primitives[3].vertex_indices = {0, 3, 5};
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    instance.pieces()[0].flags |= static_cast<uint16_t>(oa::sim::model_runtime::PieceFlag::cached) |
                                  static_cast<uint16_t>(oa::sim::model_runtime::PieceFlag::shaded);
    std::array<uint8_t, 4> pixels{3, 4, 5, 6};
    drawing::TextureSequence texture;
    texture.frames.resize(1);
    texture.frames[0].width = texture.frames[0].height = 2;
    texture.frames[0].encoding = OA_SPRITE_RAW;
    texture.frames[0].data = pixels.data();
    drawing::PreparedModel prepared{};
    prepared.objects.resize(1);
    prepared.objects[0].primitives.resize(4);
    for (uint32_t face = 0; face < 2; ++face) {
        prepared.objects[0].primitives[face].source_index = face;
        prepared.objects[0].primitives[face].texture = &texture;
        prepared.objects[0].primitives[face].frame = &texture.frames[0];
    }
    for (uint32_t face = 2; face < 4; ++face) {
        prepared.objects[0].primitives[face].source_index = face;
        prepared.objects[0].primitives[face].flags = drawing::primitive_colored;
        prepared.objects[0].primitives[face].color = static_cast<uint8_t>(3 + face);
    }
    drawing::ModelState state{};
    state.image.sprite.data = pixels.data();
    oa::Unit unit{};
    unit.id = 7;
    unit.flags = OA_UNIT_FLAG_BUILDING;
    unit.position = {8 * fixed, 0, 8 * fixed};
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.instance = &instance;
    draw.model.prepared = &prepared;
    draw.model.state = &state;
    draw.model.unit = &unit;
    draw.plan.linked.drawn = true;
    draw.plan.model.from_image = true;
    // A strong light, so that the corners' rows lie many rows apart.
    fixture.inputs.policy.light = {0.3F, 0.8F, 0.5F};
    fixture.inputs.policy.light_scale = 30;
    std::array<uint8_t, 32 * 256> shades{};
    for (std::size_t row = 0; row < 32; ++row)
        for (std::size_t index = 0; index < 256; ++index)
            shades[row * 256 + index] = static_cast<uint8_t>((index + row) % 256);
    fixture.inputs.shade_table = shades;
    // The triangles' edges no other triangle shares, by their corners'
    // exact places, and their whole length.
    const auto outline = [&](std::size_t& triangles) {
        OA_CHECK(!fixture.scene.unit_ranges.empty());
        if (fixture.scene.unit_ranges.empty())
            return 0.0;
        const auto& range = fixture.scene.unit_ranges[0];
        using Point = std::array<uint32_t, 3>;
        const auto point = [&](std::size_t at) {
            const auto& vertex = fixture.scene.vertices[at];
            return Point{
                std::bit_cast<uint32_t>(vertex.x),
                std::bit_cast<uint32_t>(vertex.height),
                std::bit_cast<uint32_t>(vertex.z)
            };
        };
        std::map<std::pair<Point, Point>, int> edges;
        triangles = range.vertex_count / 3;
        for (std::size_t first = range.first_vertex;
             first + 3 <= range.first_vertex + range.vertex_count;
             first += 3)
            for (std::size_t corner = 0; corner < 3; ++corner) {
                auto a = point(first + corner);
                auto b = point(first + (corner + 1) % 3);
                if (b < a)
                    std::swap(a, b);
                ++edges[{a, b}];
            }
        double length = 0;
        for (const auto& [edge, count] : edges) {
            OA_CHECK(count <= 2);
            if (count != 1)
                continue;
            double squared = 0;
            for (std::size_t axis = 0; axis < 3; ++axis) {
                const double d = double(std::bit_cast<float>(edge.first[axis])) -
                                 std::bit_cast<float>(edge.second[axis]);
                squared += d * d;
            }
            length += std::sqrt(squared);
        }
        return length;
    };
    fixture.inputs.graphics_flags = drawing::graphics_shading;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    std::size_t banded = 0;
    const double shaded_outline = outline(banded);
    fixture.inputs.graphics_flags = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    std::size_t whole = 0;
    const double plain_outline = outline(whole);
    // The faces were cut, and the bands left no edge open inside them.
    OA_CHECK(whole == 7);
    OA_CHECK(banded > 3 * whole);
    OA_CHECK(plain_outline > 0);
    OA_CHECK(std::abs(shaded_outline - plain_outline) < plain_outline * 1e-5);
    // Built on four drawing threads, from the same start, the frame is the
    // one built on this thread alone: the passes read the rows' palettes
    // the build made before them.
    fixture.inputs.graphics_flags = drawing::graphics_shading;
    oa::platform::job_pool::Pool four{4};
    live::Scene alone;
    live::Scene threaded;
    OA_CHECK(live::build(fixture.inputs, alone, fixture.error));
    fixture.inputs.pool = &four;
    OA_CHECK(live::build(fixture.inputs, threaded, fixture.error));
    fixture.inputs.pool = nullptr;
    OA_CHECK(same_frame(alone, threaded));
    OA_CHECK(!alone.unit_ranges.empty() && alone.unit_ranges[0].vertex_count == banded * 3);
}

/// Building textures and solid faces use the authored indexed shade rows.
void model_shade_parity() {
    Fixture fixture;
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    constexpr uint8_t model_index = 3;
    std::copy_n(
        fixture.palette.begin() + ground_index * oa::palette_entry_bytes,
        oa::palette_entry_bytes,
        fixture.palette.begin() + model_index * oa::palette_entry_bytes
    );
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    source->objects[0].vertices = {{0, 0, 0}, {fixed, 0, 0}, {fixed, fixed, 0}, {0, fixed, 0}};
    source->objects[0].primitives.resize(1);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2, 3};
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    instance.pieces()[0].flags |= static_cast<uint16_t>(oa::sim::model_runtime::PieceFlag::cached) |
                                  static_cast<uint16_t>(oa::sim::model_runtime::PieceFlag::shaded);
    std::array<uint8_t, 1> pixel{model_index};
    drawing::TextureSequence texture;
    texture.frames.resize(1);
    texture.frames[0].width = texture.frames[0].height = 1;
    texture.frames[0].encoding = OA_SPRITE_RAW;
    texture.frames[0].data = pixel.data();
    drawing::PreparedModel prepared{};
    prepared.objects.resize(1);
    prepared.objects[0].primitives.resize(1);
    prepared.objects[0].primitives[0].texture = &texture;
    prepared.objects[0].primitives[0].frame = &texture.frames[0];
    drawing::ModelState state{};
    state.image.sprite.data = pixel.data();
    oa::Unit unit{};
    unit.id = 7;
    unit.flags = OA_UNIT_FLAG_BUILDING;
    unit.position = {8 * fixed, 0, 8 * fixed};
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.instance = &instance;
    draw.model.prepared = &prepared;
    draw.model.state = &state;
    draw.model.unit = &unit;
    draw.plan.linked.drawn = true;
    draw.plan.model.from_image = true;
    fixture.inputs.graphics_flags = drawing::graphics_shading;
    fixture.inputs.policy.light = {0, 0, 1};
    fixture.inputs.policy.light_scale = 20;
    std::array<uint8_t, 32 * 256> shades{};
    shades.fill(ground_index);
    shades[20 * 256 + ground_index] = alternate_index;
    shades[20 * 256 + model_index] = alternate_index;
    fixture.inputs.shade_table = shades;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    check_deferred_image_draw(fixture.inputs, state);
    OA_CHECK(!fixture.scene.unit_ranges.empty());
    if (fixture.scene.unit_ranges.empty())
        return;
    const auto first = fixture.scene.unit_ranges[0].first_vertex;
    OA_CHECK(triangle_color(fixture.scene, first) == (std::array<uint8_t, 4>{30, 120, 240, 255}));
    OA_CHECK(fixture.scene.vertices[first].brightness == 1);
    // Camera orientation changes visibility, never the baked model light direction.
    fixture.inputs.view_direction = {0, 0, 1};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    check_deferred_image_draw(fixture.inputs, state);
    OA_CHECK(triangle_color(fixture.scene, first)[0] == alternate_color[0]);
    OA_CHECK(fixture.scene.vertices[first].brightness == 1);
    fixture.inputs.policy.light_scale = 10;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(triangle_color(fixture.scene, first)[0] == ground_color[0]);
    fixture.inputs.policy.light_scale = 20;
    // A shade row mapping an opaque texel to the image-key index keeps coverage.
    pixel[0] = model_index;
    shades[20 * 256 + model_index] = drawing::image_key;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(triangle_color(fixture.scene, first) == (std::array<uint8_t, 4>{120, 60, 30, 255}));
    pixel[0] = drawing::image_key;
    shades[20 * 256 + drawing::image_key] = alternate_index;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(triangle_color(fixture.scene, first)[3] == 0);
    // An unfinished moving piece over a plain image keeps its flat coverage,
    // even while the same authored row maps its source image-key colour.
    const auto cached = static_cast<uint16_t>(oa::sim::model_runtime::PieceFlag::cached);
    instance.pieces()[0].flags &= static_cast<uint16_t>(~cached);
    unit.build_remaining = 0.25F;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(triangle_color(fixture.scene, first) == (std::array<uint8_t, 4>{30, 120, 240, 255}));
    instance.pieces()[0].flags |= cached;
    unit.build_remaining = 0;
    // A flat model draws the same source index as an opaque palette colour.
    draw.plan.model.from_image = false;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(triangle_color(fixture.scene, first) == (std::array<uint8_t, 4>{120, 60, 30, 255}));
    draw.plan.model.from_image = true;
    pixel[0] = model_index;
    shades[20 * 256 + model_index] = alternate_index;
    fixture.inputs.view_direction = {};
    unit.flags = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    check_deferred_image_draw(fixture.inputs, state);
    OA_CHECK(triangle_color(fixture.scene, first)[0] == 120);
    OA_CHECK(fixture.scene.vertices[first].brightness == 1);
    unit.flags = OA_UNIT_FLAG_BUILDING;
    fixture.inputs.graphics_flags = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    check_deferred_image_draw(fixture.inputs, state);
    OA_CHECK(triangle_color(fixture.scene, first)[0] == 120);
    fixture.inputs.graphics_flags = drawing::graphics_shading;
    // The ground's colour at an index other than the image key, which a
    // pictured unit's polygons leave clear.
    prepared.objects[0].primitives[0].flags = drawing::primitive_colored;
    prepared.objects[0].primitives[0].color = model_index;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    check_deferred_image_draw(fixture.inputs, state);
    const auto& vertex = fixture.scene.vertices[first];
    OA_CHECK(triangle_color(fixture.scene, first)[0] == 30);
    OA_CHECK(std::abs(vertex.red - 30 / 255.0F) < tolerance);
    OA_CHECK(std::abs(vertex.green - 120 / 255.0F) < tolerance);
    OA_CHECK(std::abs(vertex.blue - 240 / 255.0F) < tolerance);
    // Standalone callers without a complete classic lighting bundle keep source art.
    fixture.inputs.shade_table = {};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    check_deferred_image_draw(fixture.inputs, state);
    OA_CHECK(triangle_color(fixture.scene, first)[0] == ground_color[0]);
    fixture.inputs.shade_table = shades;
    fixture.inputs.policy.light_scale = 0;
    prepared.objects[0].primitives[0].flags = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    check_deferred_image_draw(fixture.inputs, state);
    OA_CHECK(triangle_color(fixture.scene, first)[0] == ground_color[0]);
}

/// Model shots and their children keep true depth, camera origin and current visibility.
void projectile_world_depth() {
    Fixture fixture;
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    models::Object object{};
    object.vertices = {{0, 0, 0}, {fixed, 0, 0}, {0, fixed, 0}};
    object.primitives.resize(1);
    object.primitives[0].vertex_indices = {0, 1, 2};
    drawing::PreparedObject prepared{};
    prepared.primitives.resize(1);
    prepared.primitives[0].flags = drawing::primitive_colored;
    prepared.primitives[0].color = ground_index;
    oa::app::ProjectileDraw shot{};
    shot.body = shot.child = oa::app::object_part(object, prepared, {});
    shot.position = {4 * fixed, 4 * fixed, 12 * fixed};
    oa::app::add_projectile(fixture.draws, shot, {{}, &prepared, &prepared});
    fixture.inputs.camera_x = fixture.inputs.camera_y = 4;
    fixture.inputs.sea_level = 16;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count + 6);
    const auto first = fixture.scene.terrain_vertex_count;
    OA_CHECK(fixture.scene.vertices[first].x == 8);
    OA_CHECK(fixture.scene.vertices[first].height == 4);
    OA_CHECK(fixture.scene.vertices[first].z == 16);
    OA_CHECK(fixture.scene.unit_ranges.empty());
    for (std::size_t i = first; i < fixture.scene.vertices.size(); ++i) {
        OA_CHECK(fixture.scene.vertices[i].height >= 4 && fixture.scene.vertices[i].height <= 5);
        // A shot keeps the unit tint. It is not marked as map scenery.
        OA_CHECK(fixture.scene.vertices[i].terrain_size == 0);
        OA_CHECK(fixture.scene.vertices[i].terrain_grey == 0);
    }
    fixture.draws.projectiles[0].position.y = 20 * fixed;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices[first].height == 20);
    fixture.coverage[0] = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count);
}

/// Underwater flashes remain local billboards; impact art is never raised out of the water.
void underwater_effect_altitude() {
    Fixture fixture;
    for (auto& attribute : fixture.map.attributes)
        attribute.height = 3;
    fixture.inputs.sea_level = 16;
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = frame.height = 8;
    frame.origin_x = frame.origin_y = 4;
    frame.pixels.assign(64, 110);
    frame.coverage.assign(64, 1);
    fixture.draws.sprites.push_back({&frame, {8, 14}});
    auto& sprite = fixture.draws.sprites[0];
    sprite.world_position = oa::present::scene::FixedPoint{8 * 65536, 4 * 65536, 16 * 65536};
    sprite.surface_effect = true;
    fixture.draws.draws.push_back({oa::app::WorldDrawKind::lit_sprite, 0});
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.sprite_count == 1);
    float minimum = 100, maximum = -100;
    for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
         ++i) {
        const auto& vertex = fixture.scene.vertices[i];
        minimum = std::min(minimum, vertex.height);
        maximum = std::max(maximum, vertex.height);
        OA_CHECK(vertex.opacity == 1);
        OA_CHECK(vertex.terrain_size == -5 && vertex.terrain_x == 12);
    }
    OA_CHECK(minimum < 3 && maximum < 16);
    OA_CHECK(std::abs((minimum + maximum) / 2 - 4) < tolerance);
    // An explosion's flash and sprite stay where they went off, but take no
    // depth, so the water leaves their colours as the game draws them.
    sprite.explosion = true;
    for (const auto kind : {oa::app::WorldDrawKind::lit_sprite, oa::app::WorldDrawKind::sprite}) {
        fixture.draws.draws[0].kind = kind;
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(fixture.scene.sprite_count == 1);
        float lowest = 100, highest = -100;
        for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
             ++i) {
            const auto& vertex = fixture.scene.vertices[i];
            lowest = std::min(lowest, vertex.height);
            highest = std::max(highest, vertex.height);
            OA_CHECK(vertex.terrain_size == -5 && vertex.terrain_x == 0);
        }
        OA_CHECK(highest < 16);
        OA_CHECK(std::abs((lowest + highest) / 2 - 4) < tolerance);
    }
    sprite.explosion = false;
    fixture.draws.draws[0].kind = oa::app::WorldDrawKind::sprite;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.vertices[fixture.scene.terrain_vertex_count].height < 16);
    fixture.coverage[0] = 0;
    fixture.draws.draws[0].kind = oa::app::WorldDrawKind::lit_sprite;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.sprite_count == 0);
}

/// Reads one atlas texel at a normalised coordinate.
std::array<uint8_t, 3> atlas_texel(const live::Scene& scene, float u, float v) {
    const auto x = std::min(
        scene.texture_width - 1, static_cast<uint32_t>(std::max(0.0F, u) * scene.texture_width)
    );
    const auto y = std::min(
        scene.texture_height - 1, static_cast<uint32_t>(std::max(0.0F, v) * scene.texture_height)
    );
    const auto offset = (static_cast<std::size_t>(y) * scene.texture_width + x) * 4;
    return {
        scene.texture_rgba.at(offset),
        scene.texture_rgba.at(offset + 1),
        scene.texture_rgba.at(offset + 2)
    };
}

/// Map scenery under water takes no unit tint and greys with the ground.
/// A unit sprite and the open sea bed still follow the swells.
void underwater_features() {
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = frame.height = 8;
    frame.pixels.assign(64, ground_index);
    frame.coverage.assign(64, 1);
    constexpr std::size_t grey_index = 3;
    constexpr std::array<uint8_t, 3> grey_color{70, 70, 70};

    // Wholly out of sight, on the sea bed: the grey palette, not a darkened tint.
    {
        Fixture fixture;
        std::fill_n(fixture.palette.begin() + grey_index * oa::palette_entry_bytes, 3, 70);
        fixture.set_gray_table();
        fixture.coverage[0] = 0;
        fixture.inputs.sea_level = 40;
        fixture.inputs.water.wind.strength = 1;
        fixture.inputs.water.detail = 1;
        fixture.draws.sprites.push_back({&frame, {12, 12}, false, true, true});
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(fixture.scene.sprite_count == 1);
        bool marked = false;
        float min_u = 1, max_u = 0, min_v = 1, max_v = 0;
        float min_grey_u = 1, max_grey_u = 0, min_grey_v = 1, max_grey_v = 0;
        for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
             ++i) {
            const auto& vertex = fixture.scene.vertices[i];
            OA_CHECK(vertex.terrain_size == -6);
            OA_CHECK(std::abs(vertex.terrain_known - 1) < tolerance);
            OA_CHECK(std::abs(vertex.terrain_grey - 1) < tolerance);
            min_u = std::min(min_u, vertex.u);
            max_u = std::max(max_u, vertex.u);
            min_v = std::min(min_v, vertex.v);
            max_v = std::max(max_v, vertex.v);
            min_grey_u = std::min(min_grey_u, vertex.terrain_x);
            max_grey_u = std::max(max_grey_u, vertex.terrain_x);
            min_grey_v = std::min(min_grey_v, vertex.terrain_y);
            max_grey_v = std::max(max_grey_v, vertex.terrain_y);
            marked = true;
        }
        OA_CHECK(marked);
        // The frame's far edge is the next atlas texel. Its middle is the image.
        OA_CHECK(
            atlas_texel(fixture.scene, (min_u + max_u) / 2, (min_v + max_v) / 2) == ground_color
        );
        OA_CHECK(
            atlas_texel(
                fixture.scene, (min_grey_u + max_grey_u) / 2, (min_grey_v + max_grey_v) / 2
            ) == grey_color
        );
        const auto still = fixture.scene.vertices;
        fixture.inputs.water.ripples = 1;
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(fixture.scene.vertices.size() == still.size());
        bool moved = false;
        for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
             ++i) {
            OA_CHECK(fixture.scene.vertices[i].terrain_size == -6);
            moved = moved || fixture.scene.vertices[i].x != still[i].x;
        }
        OA_CHECK(moved);
    }

    // Permanent allied vision. Ground only an ally explored is grey, as ground
    // out of sight is. The viewer's own explored ground stays in colour.
    {
        constexpr uint16_t ally_bit = 1U << 2;
        const auto on_ground = [&](uint16_t explored_by, bool greyed) {
            Fixture fixture;
            std::fill_n(fixture.palette.begin() + grey_index * oa::palette_entry_bytes, 3, 70);
            fixture.set_gray_table();
            fixture.mapped[0] = explored_by;
            fixture.coverage[0] = 0;
            fixture.inputs.sight.line_of_sight = false;
            fixture.inputs.sight.mapped_bits = static_cast<uint16_t>(viewer_bit | ally_bit);
            fixture.inputs.sight.shared_bits = ally_bit;
            fixture.draws.sprites.push_back({&frame, {12, 12}, false, true, true});
            OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
            OA_CHECK(fixture.scene.sprite_count == 1);
            bool marked = false;
            for (std::size_t i = fixture.scene.terrain_vertex_count;
                 i < fixture.scene.vertices.size();
                 ++i) {
                const auto& vertex = fixture.scene.vertices[i];
                OA_CHECK(vertex.terrain_size == -6);
                OA_CHECK(std::abs(vertex.terrain_known - 1) < tolerance);
                if (greyed)
                    OA_CHECK(std::abs(vertex.terrain_grey - 1) < tolerance);
                else
                    OA_CHECK(vertex.terrain_grey == 0);
                marked = true;
            }
            OA_CHECK(marked);
        };
        on_ground(ally_bit, true);
        on_ground(viewer_bit, false);
    }

    // Shallows, still under the water and fully in sight: the same marker, no grey.
    {
        Fixture fixture;
        for (auto& attribute : fixture.map.attributes)
            attribute.height = 20;
        fixture.inputs.sea_level = 24;
        fixture.draws.sprites.push_back({&frame, {8, 8}, false, true, true});
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        bool marked = false;
        for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
             ++i) {
            const auto& vertex = fixture.scene.vertices[i];
            OA_CHECK(vertex.terrain_size == -6);
            OA_CHECK(std::abs(vertex.terrain_known - 1) < tolerance);
            OA_CHECK(vertex.terrain_grey == 0);
            OA_CHECK(std::abs(vertex.brightness - 1) < tolerance);
            marked = true;
        }
        OA_CHECK(marked);
    }

    // A patch across seen, grey and unexplored ground matches the ground's fog,
    // in both fog styles, and hides where the ground is black.
    {
        Fixture fixture;
        std::fill_n(fixture.palette.begin() + grey_index * oa::palette_entry_bytes, 3, 70);
        fixture.set_gray_table();
        fixture.map.attribute_width = 6;
        fixture.map.tile_width = 3;
        fixture.map.attributes.assign(12, {});
        fixture.map.tile_indices = {0, 0, 0};
        std::array<uint16_t, 3> coverage{1, 0, 0};
        std::array<uint16_t, 3> mapped{viewer_bit, viewer_bit, 0};
        fixture.inputs.sight.coverage = coverage;
        fixture.inputs.sight.player_bits = mapped;
        fixture.inputs.sight.width = 3;
        fixture.inputs.right = 96;
        frame.width = 32;
        frame.height = 16;
        frame.pixels.assign(static_cast<std::size_t>(frame.width * frame.height), ground_index);
        frame.coverage.assign(frame.pixels.size(), 1);
        fixture.draws.sprites.push_back({&frame, {48, 8}, false, true, true});
        const auto check_patch = [&](bool dithered) {
            fixture.inputs.sight.dithered = dithered;
            OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
            bool grey = false;
            bool black = false;
            float boundary_brightness = -1;
            for (std::size_t i = fixture.scene.terrain_vertex_count;
                 i < fixture.scene.vertices.size();
                 ++i) {
                const auto& vertex = fixture.scene.vertices[i];
                OA_CHECK(vertex.terrain_size == -6);
                const float painted_y = vertex.z - (vertex.height - 0.05F) * 0.5F;
                if (vertex.x >= 80 && painted_y >= 8 && painted_y <= 24) {
                    OA_CHECK(vertex.terrain_known == 0);
                    OA_CHECK(vertex.terrain_grey == 0);
                    black = true;
                }
                if (std::abs(vertex.x - 48) < 1.5F && painted_y >= 8 && painted_y <= 20) {
                    OA_CHECK(vertex.terrain_known > 0.9F);
                    OA_CHECK(vertex.terrain_grey > 0.9F);
                    grey = true;
                }
                if (std::abs(vertex.x - 56) < 2.5F && painted_y >= 8 && painted_y <= 24)
                    boundary_brightness = vertex.brightness;
            }
            OA_CHECK(grey && black);
            OA_CHECK(boundary_brightness >= 0);
            return boundary_brightness;
        };
        const float smooth = check_patch(false);
        const float classic = check_patch(true);
        OA_CHECK(classic > smooth);

        // An upright feature takes the fog at each corner, not one darkening.
        frame.origin_y = 0;
        fixture.draws.sprites[0].terrain_decal = false;
        fixture.inputs.sight.dithered = false;
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(fixture.scene.vertices.size() > fixture.scene.terrain_vertex_count + 6);
        bool upright_black = false;
        bool upright_known = false;
        for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
             ++i) {
            const auto& vertex = fixture.scene.vertices[i];
            OA_CHECK(vertex.terrain_size == -6);
            if (vertex.terrain_known == 0)
                upright_black = true;
            if (vertex.terrain_known > 0.9F && vertex.terrain_grey > 0.9F)
                upright_known = true;
        }
        OA_CHECK(upright_black && upright_known);
    }

    // A unit's sprite is not scenery: it keeps the ordinary marker.
    {
        Fixture fixture;
        fixture.inputs.sea_level = 30;
        frame.width = frame.height = 8;
        frame.origin_y = 0;
        frame.pixels.assign(64, ground_index);
        frame.coverage.assign(64, 1);
        fixture.draws.sprites.push_back({&frame, {16, 16}, false, false, false});
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        bool drawn = false;
        for (std::size_t i = fixture.scene.terrain_vertex_count; i < fixture.scene.vertices.size();
             ++i) {
            const auto& vertex = fixture.scene.vertices[i];
            OA_CHECK(vertex.terrain_size != -6 && vertex.terrain_size != -7);
            OA_CHECK(vertex.terrain_grey == 0);
            drawn = true;
        }
        OA_CHECK(drawn);
    }
}

} // namespace

#include "parallel_model_cards_test.inc"
#include "body_lod_geometry_test.inc"
#include "body_lod_cards_test.inc"
#include "body_lod_scene_test.inc"
#include "body_lod_shadow_test.inc"
#include "cast_corner_counts_test.inc"
#include "caster_index_scene_test.inc"
#include "interior_model_cull_test.inc"
#include "body_detail_pose_test.inc"
#include "physical_model_multirange_test.inc"
#include "omitted_model_snapshots_test.inc"
#include "second_game_scene_test.inc"

namespace {

/// The height at a map row of ground that changes from north to south alone.
/// @param corner the height at a column and row of the map's height cells
template <typename Corner>
float ground_between(const Corner& corner, float z) {
    const float at = std::clamp(z / cell_edge, 0.0F, SceneryStage::cells - 1.0F);
    const int row = std::min(static_cast<int>(at), int{SceneryStage::cells} - 2);
    return std::lerp(
        static_cast<float>(corner(0, row)), static_cast<float>(corner(0, row + 1)), at - row
    );
}

/// Whether a point shows to a camera that looks down from the south at 45
/// degrees, over ground whose height changes from north to south alone.
/// @param ground the height at a map row
template <typename Ground>
bool shows_from_south(const Ground& ground, float up, float z) {
    constexpr float highest = 255;
    constexpr float level = 0.01F;
    for (float way = 0; up + way <= highest; way += 1)
        if (ground(z + way) > up + way + level)
            return false;
    return true;
}

} // namespace

/// In a tilted view a blast and a destroyed tree's fire behind a ridge are
/// hidden as the ridge hides them, from below and never from above, whatever
/// is drawn before the ridge; one that a bump or a slope stands before is
/// whole.
void ridges_hide_blasts() {
    constexpr int peak_row = 10;
    constexpr int32_t fixed = 65536;
    enum class Seen : uint8_t { none, top, whole };

    struct Case {
        int peak;  ///< how high the ridge is
        int slope; ///< how much each row lies over the one north of it
        Seen seen;
    };

    for (const auto& [peak, slope, seen] :
         {Case{60, 0, Seen::none},
          Case{40, 0, Seen::top},
          Case{33, 0, Seen::whole},
          Case{0, 0, Seen::whole},
          Case{0, 6, Seen::whole}}) {
        const int top = peak, rise = slope;
        const auto corner = [&](int, int row) {
            return rise * row + std::max(0, top - std::abs(row - peak_row) * top / 2);
        };
        const auto ground = [&](float z) { return ground_between(corner, z); };
        SceneryStage stage(corner);
        auto& fixture = stage.fixture;
        fixture.inputs.view_direction = {0, 1, 1};
        const auto placed = [&](int32_t height, int32_t z) {
            oa::present::scene::SpriteDraw sprite{};
            sprite.frame = &stage.picture;
            sprite.key = 9;
            sprite.place = {128, z - height / 2};
            sprite.world_position =
                oa::present::scene::FixedPoint{128 * fixed, height * fixed, z * fixed};
            return sprite;
        };
        const int32_t valley = 8 * rise;
        auto fire = placed(valley, 128);
        fire.on_map = fire.grounded = fire.one_card = true;
        auto blast = placed(valley, 128);
        blast.surface_effect = blast.explosion = true;
        // Drawn before the others, over the ridge's near side.
        auto near_blast = placed(valley + 40, 190);
        near_blast.surface_effect = near_blast.explosion = true;
        for (const auto& drawn :
             {std::vector{fire}, std::vector{blast}, std::vector{near_blast, blast}}) {
            fixture.draws.sprites = drawn;
            OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
            OA_CHECK(fixture.scene.sprite_count == drawn.size());
            auto first = fixture.scene.terrain_vertex_count;
            if (drawn.size() > 1)
                first += 6;
            // What shows lies higher in the picture than all that is hidden.
            float lowest_shown = 1000;
            float highest_hidden = -1000;
            stage.each_point(first, [&](float, float up, float z) {
                const float at = (up - z) * std::sqrt(0.5F);
                if (shows_from_south(ground, up, z))
                    lowest_shown = std::min(lowest_shown, at);
                else
                    highest_hidden = std::max(highest_hidden, at);
            });
            OA_CHECK((lowest_shown < 1000) == (seen != Seen::none));
            OA_CHECK((highest_hidden > -1000) == (seen != Seen::whole));
            OA_CHECK(lowest_shown > highest_hidden - 0.1F);
        }
    }
}

/// A destroyed tree on a slope that faces the camera, steeper than its card,
/// burns whole: the slope behind it does not cover its upper half.
void slopes_hide_no_fire_before_them() {
    constexpr int32_t fixed = 65536;
    const auto corner = [](int, int row) { return std::clamp(80 - 40 * (row - 8), 0, 240); };
    SceneryStage stage(corner);
    auto& fixture = stage.fixture;
    fixture.inputs.view_direction = {0, 1, 1};
    const int32_t height = corner(0, 8);
    oa::present::scene::SpriteDraw fire{};
    fire.frame = &stage.picture;
    fire.key = 9;
    fire.place = {128, 128 - height / 2};
    fire.world_position = oa::present::scene::FixedPoint{128 * fixed, height * fixed, 128 * fixed};
    fire.on_map = fire.grounded = fire.one_card = true;
    fixture.draws.sprites = {fire};
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    std::size_t points = 0;
    stage.each_point(fixture.scene.terrain_vertex_count, [&](float, float up, float z) {
        ++points;
        OA_CHECK(shows_from_south([&](float at) { return ground_between(corner, at); }, up, z));
    });
    OA_CHECK(points > 0);
}

namespace {

/// Keeps an owned arbitrary-heading body recipe after its canonical buffers go cold.
struct RootPrefixSceneFixture : BodyLodFixture {
    oa::UnitDef definition{};
    oa::app::RootPrefixRecipe recipe{};

    explicit RootPrefixSceneFixture(size_t pieces = 2, int16_t angle = 7319)
        : BodyLodFixture(pieces) {
        namespace runtime = oa::sim::model_runtime;
        constexpr int32_t fixed = oa::app::root_prefix_fixed_scale;
        const auto visible = static_cast<uint16_t>(runtime::PieceFlag::visible);
        const auto cached = static_cast<uint16_t>(runtime::PieceFlag::cached);
        for (auto& piece : instance.pieces())
            piece.flags = visible | cached;
        instance.pieces().back().flags = visible;
        // A translated limb makes the containing box deliberately asymmetric.
        if (pieces == 2)
            instance.pieces()[1].translation.x = 19 * fixed;
        instance.rebuild_transforms({}, true);
        const auto placement = oa::app::root_prefix_placement(instance);
        const auto rotation = oa::app::prepare_root_prefix_rotation(angle);
        OA_CHECK(placement && rotation);
        if (!placement || !rotation)
            return;
        recipe.geometry = oa::app::make_root_prefix_geometry(
            instance, *placement, std::numeric_limits<size_t>::max()
        );
        OA_CHECK(recipe.geometry != nullptr);
        recipe.rotation = *rotation;
        recipe.placement = *placement;
        unit.type_index = 1;
        prepared.model = source.get();
        prepared.owner = source;
        auto& draw = battle.draws.models[0];
        draw.model.def = &definition;
        draw.root_prefix = recipe;
        draw.plan.model.from_image = false;
        battle.inputs.root_prefix_enabled = true;
        battle.inputs.nanolathe_lighting = false;
        battle.inputs.geometry_shadow_metadata = true;
        battle.inputs.geometry_shadows_in_view = true;
        state.image = {};
        state.shadow = {};
        state.deferred_image.reset();
        for (auto& piece : instance.pieces()) {
            piece.transformed_vertices.clear();
            piece.transformed_origin = {INT32_MAX, INT32_MIN, INT32_MAX};
        }
    }
};

/// Checks lazy corners against the owned source mapping for full and coarse body types.
void check_root_prefix_scene_corners(const RootPrefixSceneFixture& fixture) {
    const auto& scene = fixture.battle.scene;
    const auto& cards = scene.cards;
    constexpr uint32_t corner_mask = (uint32_t{1} << joined_gpu::model_corner_bits) - 1;
    constexpr uint32_t point_mask = (uint32_t{1} << joined_gpu::model_piece_shift) - 1;
    constexpr float fixed = oa::app::root_prefix_fixed_scale;
    for (const auto& unit : cards.units) {
        OA_CHECK(unit.root_prefix && !unit.marker);
        const auto& instance = cards.instances[unit.instance];
        const auto& type = scene.card_types.types[unit.type];
        OA_CHECK(instance.root_prefix != 0 && instance.positions == 0);
        for (const uint32_t index : drawn_corners(scene, unit)) {
            const auto record = (size_t{instance.corners} + (index & corner_mask)) * 2;
            const auto place = scene.card_types.records[record];
            const uint32_t piece = place >> joined_gpu::model_piece_shift;
            const uint32_t point = place & point_mask;
            const uint32_t source =
                type.body_detail ? type.source_vertices[point] : point - type.piece_vertices[piece];
            const auto local = oa::app::root_prefix_point(fixture.recipe, piece, source);
            const std::array expected{
                instance.origin[0] + local.x / fixed,
                instance.origin[1] + local.y / fixed,
                instance.origin[2] + -(local.z / fixed)
            };
            const auto corner = live::card_corner(scene.card_types, cards, unit, index);
            OA_CHECK(std::bit_cast<uint32_t>(corner.x) == std::bit_cast<uint32_t>(expected[0]));
            OA_CHECK(
                std::bit_cast<uint32_t>(corner.height) == std::bit_cast<uint32_t>(expected[1])
            );
            OA_CHECK(std::bit_cast<uint32_t>(corner.z) == std::bit_cast<uint32_t>(expected[2]));
        }
    }
}

/// Draws arbitrary headings, physical limbs and geometry shadows without canonical vertices.
void root_prefix_scene_owned_geometry() {
    constexpr auto moving_piece = uint64_t{1} << 7;
    RootPrefixSceneFixture fixture(8);
    auto& battle = fixture.battle;
    battle.inputs.detail_scale = 0.5F;
    const auto revision = fixture.instance.materialization_revision();
    const auto record = fixture.unit;
    OA_CHECK(live::root_prefix_supported(battle.inputs, battle.draws.models[0], fixture.recipe));
    OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(battle.error.empty());
    OA_CHECK(card_points(battle.scene.cards) == 0);
    OA_CHECK(!battle.scene.cards.root_prefix_points.empty());
    OA_CHECK(!battle.scene.cards.root_prefix_poses.empty());
    OA_CHECK(
        battle.scene.cards.root_prefix_poses.size() == battle.scene.cards.root_prefix_recipes.size()
    );
    OA_CHECK(!battle.scene.cards.units.empty() && !battle.scene.cards.casts.empty());
    OA_CHECK(battle.scene.detail_poses.empty() && battle.scene.detail_pose_points.empty());
    OA_CHECK(battle.scene.unit_detail.size() == 1);
    if (battle.scene.unit_detail.size() == 1) {
        const auto& detail = battle.scene.unit_detail[0];
        OA_CHECK(detail.body_available && detail.body_lod == 1);
        OA_CHECK((detail.body_piece_mask & moving_piece) != 0);
    }
    check_root_prefix_scene_corners(fixture);
    OA_CHECK(fixture.instance.materialization_revision() == revision);
    OA_CHECK(std::memcmp(&fixture.unit, &record, sizeof(record)) == 0);
    OA_CHECK(fixture.state.image.pixels.empty() && fixture.state.shadow.pixels.empty());
    OA_CHECK(!fixture.state.deferred_image);
    for (const auto& piece : fixture.instance.pieces()) {
        OA_CHECK(piece.transformed_vertices.empty());
        OA_CHECK(
            piece.transformed_origin.x == INT32_MAX && piece.transformed_origin.y == INT32_MIN
        );
    }
}

/// Keeps proxy endpoints integer and centred exactly on the displayed anchor.
void root_prefix_scene_proxy_symmetry() {
    RootPrefixSceneFixture fixture;
    auto& battle = fixture.battle;
    constexpr std::array<std::array<float, 3>, 3> cameras{
        {{0.43F, 31.37F, 33.81F}, {0.79F, 29.14F, 34.27F}, {1.15F, 27.91F, 35.63F}}
    };
    for (const auto& camera : cameras) {
        fixture.projection(camera[0]);
        battle.inputs.clip_projection[3] = camera[1];
        battle.inputs.clip_projection[7] = camera[2];
        OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
        OA_CHECK(battle.scene.cards.units.size() == 1);
        if (battle.scene.cards.units.size() != 1)
            continue;
        const auto& drawn = battle.scene.cards.units[0];
        OA_CHECK(drawn.root_prefix && drawn.index_count != 0);
        OA_CHECK(std::floor(drawn.left) == drawn.left && std::floor(drawn.top) == drawn.top);
        OA_CHECK(
            std::floor(drawn.right) == drawn.right && std::floor(drawn.bottom) == drawn.bottom
        );
        OA_CHECK(drawn.left + (drawn.right - drawn.left) * 0.5F == drawn.displayed_anchor[0]);
        OA_CHECK(drawn.top + (drawn.bottom - drawn.top) * 0.5F == drawn.displayed_anchor[1]);
        const auto& projection = battle.inputs.clip_projection;
        constexpr float fixed = oa::app::root_prefix_fixed_scale;
        const auto& point = fixture.unit.position;
        const std::array expected{
            std::round(
                projection[0] * (point.x / fixed) + projection[1] * (point.y / fixed) +
                projection[2] * (point.z / fixed) + projection[3]
            ),
            std::round(
                projection[4] * (point.x / fixed) + projection[5] * (point.y / fixed) +
                projection[6] * (point.z / fixed) + projection[7]
            )
        };
        OA_CHECK(drawn.displayed_anchor == expected);
        check_root_prefix_scene_corners(fixture);
    }
}

/// Leaves clear image-key geometry without a fabricated body or owner marker.
void root_prefix_scene_clear_geometry() {
    RootPrefixSceneFixture fixture;
    fixture.projection(0.05F);
    fixture.battle.inputs.graphics_flags = 0;
    for (auto& object : fixture.prepared.objects)
        for (auto& primitive : object.primitives)
            primitive.color = oa::present::model::image_key;
    OA_CHECK(live::build(fixture.battle.inputs, fixture.battle.scene, fixture.battle.error));
    const auto& cards = fixture.battle.scene.cards;
    OA_CHECK(cards.markers.empty() && cards.vertices == 0);
    for (const auto& unit : cards.units)
        OA_CHECK(unit.index_count == 0);
    OA_CHECK(fixture.battle.scene.body_lod_counts.distance_markers == 0);
    OA_CHECK(fixture.battle.scene.body_lod_counts.full_mesh_models == 0);
    OA_CHECK(fixture.battle.scene.body_lod_counts.body_lod_models == 0);
}

/// Keeps cached and moving texture choices from the virtual image's native depth flag.
void root_prefix_scene_virtual_image_frames() {
    RootPrefixSceneFixture fixture;
    auto& battle = fixture.battle;
    battle.inputs.graphics_flags = 0;
    battle.draws.models[0].plan.linked.unlit = true;
    const auto check_frames = [&](uint32_t moving_frame) {
        OA_CHECK(live::build(battle.inputs, battle.scene, battle.error));
        OA_CHECK(battle.scene.cards.instances.size() == 1);
        if (battle.scene.cards.instances.size() != 1)
            return;
        const auto& instance = battle.scene.cards.instances[0];
        OA_CHECK(instance.root_prefix != 0 && instance.piece_count == 2);
        constexpr uint32_t first_frame = oa::app::renderer_live_gpu::model_piece_first_frame;
        OA_CHECK((battle.scene.cards.piece_frames[instance.pieces] & first_frame) == 1);
        OA_CHECK(
            (battle.scene.cards.piece_frames[instance.pieces + 1] & first_frame) == moving_frame
        );
        OA_CHECK(fixture.state.image.pixels.empty() && !fixture.state.deferred_image);
    };
    fixture.unit.flags2 = 0;
    check_frames(1);
    fixture.unit.flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    check_frames(0);
}

/// Refuses unsupported body policies without materializing or changing canonical state.
void root_prefix_scene_admission() {
    RootPrefixSceneFixture fixture;
    auto& battle = fixture.battle;
    auto& draw = battle.draws.models[0];
    const auto supported = [&](bool expected) {
        const auto record = fixture.unit;
        const auto revision = fixture.instance.materialization_revision();
        const auto dirty = fixture.instance.transforms_dirty();
        OA_CHECK(live::root_prefix_supported(battle.inputs, draw, fixture.recipe) == expected);
        OA_CHECK(std::memcmp(&fixture.unit, &record, sizeof(record)) == 0);
        OA_CHECK(fixture.instance.materialization_revision() == revision);
        OA_CHECK(fixture.instance.transforms_dirty() == dirty);
        for (const auto& piece : fixture.instance.pieces())
            OA_CHECK(piece.transformed_vertices.empty());
    };
    supported(true);
    // A foot below sea level on dry terrain does not make the robot a water unit.
    const auto placement = fixture.recipe.placement;
    fixture.recipe.placement.y -= 4 * oa::app::root_prefix_fixed_scale;
    draw.root_prefix = fixture.recipe;
    const auto foot = oa::app::root_prefix_piece_bounds(fixture.recipe, 1);
    OA_CHECK(foot && foot->low.y < 0);
    supported(true);
    fixture.recipe.placement = placement;
    draw.root_prefix = fixture.recipe;
    battle.inputs.root_prefix_enabled = false;
    supported(false);
    battle.inputs.root_prefix_enabled = true;
    fixture.unit.state_flags |= oa::present::model::unit_state_cloaked;
    supported(false);
    fixture.unit.state_flags &= ~oa::present::model::unit_state_cloaked;
    fixture.unit.attach_parent = 1;
    supported(false);
    fixture.unit.attach_parent = 0;
    fixture.unit.flags |= OA_UNIT_FLAG_BUILDING;
    supported(false);
    fixture.unit.flags &= ~OA_UNIT_FLAG_BUILDING;
    fixture.definition.flags |= OA_UNIT_DEF_FLAG_DIGGER;
    supported(false);
    fixture.definition.flags &= ~OA_UNIT_DEF_FLAG_DIGGER;
    battle.inputs.sea_level = 2;
    fixture.unit.position.y = 4 * oa::app::root_prefix_fixed_scale;
    supported(false);
    battle.inputs.sea_level = 0;
    fixture.unit.position.y = 0;
    battle.inputs.nanolathe_lighting = true;
    oa::present::scene::ParticleDraw light;
    light.position = {
        fixture.unit.position.x, 8 * oa::app::root_prefix_fixed_scale, fixture.unit.position.z
    };
    light.emissive = true;
    battle.draws.spatial_particles.push_back(light);
    supported(false);
    battle.draws.spatial_particles[0].position.x = 256 * oa::app::root_prefix_fixed_scale;
    battle.draws.spatial_particles[0].position.z = 256 * oa::app::root_prefix_fixed_scale;
    supported(true);
}

/// Refuses incomplete terrain before a recipe can sample the height grid.
void root_prefix_scene_incomplete_terrain() {
    RootPrefixSceneFixture fixture;
    auto& battle = fixture.battle;
    const auto& draw = battle.draws.models[0];
    const auto record = fixture.unit;
    const auto revision = fixture.instance.materialization_revision();
    const auto attributes = battle.map.attributes;
    battle.map.attributes.clear();
    OA_CHECK(!live::root_prefix_supported(battle.inputs, draw, fixture.recipe));
    OA_CHECK(!live::build(battle.inputs, battle.scene, battle.error));
    OA_CHECK(!battle.error.empty());
    OA_CHECK(std::memcmp(&fixture.unit, &record, sizeof(record)) == 0);
    OA_CHECK(fixture.instance.materialization_revision() == revision);
    for (const auto& piece : fixture.instance.pieces())
        OA_CHECK(piece.transformed_vertices.empty());
    battle.map.attributes = attributes;
    OA_CHECK(live::root_prefix_supported(battle.inputs, draw, fixture.recipe));
}

/// Matches GPU qualification of the complete raw box, including hidden pieces.
void root_prefix_scene_conservative_admission() {
    constexpr int32_t fixed = oa::app::root_prefix_fixed_scale;
    RootPrefixSceneFixture correlated(2, 8192);
    auto geometry = std::make_shared<oa::app::RootPrefixGeometry>(*correlated.recipe.geometry);
    // The individual boxes lie on the same diagonal, so rotating each keeps
    // its X extent small. The complete raw box also contains the opposite
    // corners, whose rotated X extent cannot fit this root placement.
    for (size_t piece = 0; piece < geometry->objects.size(); ++piece) {
        auto& bounds = geometry->piece_bounds[piece];
        const int32_t center = (piece == 0 ? 480 : -480) * fixed;
        const int32_t dx = center - (bounds.low.x + (bounds.high.x - bounds.low.x) / 2);
        const int32_t dz = center - (bounds.low.z + (bounds.high.z - bounds.low.z) / 2);
        for (auto point = geometry->piece_vertices[piece];
             point < geometry->piece_vertices[piece + 1];
             ++point) {
            geometry->points[point].x += dx;
            geometry->points[point].z += dz;
        }
        bounds.low.x += dx;
        bounds.high.x += dx;
        bounds.low.z += dz;
        bounds.high.z += dz;
    }
    correlated.recipe.geometry = geometry;
    correlated.recipe.placement.x = 2000 * fixed;
    correlated.battle.draws.models[0].root_prefix = correlated.recipe;
    for (uint32_t piece = 0; piece < geometry->objects.size(); ++piece)
        OA_CHECK(oa::app::root_prefix_piece_bounds(correlated.recipe, piece).has_value());
    const auto opposite_corner = oa::app::place_root_prefix_point(
        {geometry->piece_bounds[0].high.x, 0, geometry->piece_bounds[1].low.z},
        correlated.recipe.rotation,
        correlated.recipe.placement
    );
    OA_CHECK(opposite_corner.x > oa::app::root_prefix_local_limit);
    OA_CHECK(!live::root_prefix_supported(
        correlated.battle.inputs, correlated.battle.draws.models[0], correlated.recipe
    ));

    RootPrefixSceneFixture hidden(2, 0);
    geometry = std::make_shared<oa::app::RootPrefixGeometry>(*hidden.recipe.geometry);
    for (auto point = geometry->piece_vertices[1]; point < geometry->piece_vertices[2]; ++point)
        geometry->points[point].x += 480 * fixed;
    geometry->piece_bounds[1].low.x += 480 * fixed;
    geometry->piece_bounds[1].high.x += 480 * fixed;
    hidden.recipe.geometry = geometry;
    hidden.battle.draws.models[0].root_prefix = hidden.recipe;
    hidden.instance.pieces()[1].flags &=
        ~static_cast<uint16_t>(oa::sim::model_runtime::PieceFlag::visible);
    hidden.unit.position.x = 32760 * fixed;
    const auto visible_box = oa::app::root_prefix_piece_bounds(hidden.recipe, 0);
    const auto hidden_box = oa::app::root_prefix_piece_bounds(hidden.recipe, 1);
    OA_CHECK(visible_box && hidden_box);
    if (visible_box && hidden_box) {
        OA_CHECK(int64_t{hidden.unit.position.x} + visible_box->high.x < int64_t{32768} * fixed);
        OA_CHECK(int64_t{hidden.unit.position.x} + hidden_box->high.x > int64_t{32768} * fixed);
    }
    OA_CHECK(!live::root_prefix_supported(
        hidden.battle.inputs, hidden.battle.draws.models[0], hidden.recipe
    ));
}

/// Restores every packet range and memo when a material retry truncates a draw.
void root_prefix_scene_card_rollback() {
    RootPrefixSceneFixture fixture;
    live::CardTypes types;
    const auto type_index = live::card_type(types, fixture.instance, fixture.prepared);
    OA_CHECK(type_index >= 0);
    if (type_index < 0)
        return;
    const auto& type = types.types[static_cast<size_t>(type_index)];
    live::ModelCards cards;
    OA_CHECK(
        live::card_root_prefix(cards, static_cast<uint32_t>(type_index), type, fixture.recipe) == 0
    );
    const auto points = cards.root_prefix_points.size();
    live::mark_cards(cards);
    auto next = fixture.recipe;
    next.geometry = std::make_shared<oa::app::RootPrefixGeometry>(*fixture.recipe.geometry);
    OA_CHECK(live::card_root_prefix(cards, static_cast<uint32_t>(type_index), type, next) == 1);
    OA_CHECK(cards.root_prefix_points.size() == points * 2);
    OA_CHECK(cards.root_prefix_ranges.size() == 2);
    live::unmark_cards(cards);
    OA_CHECK(cards.root_prefix_points.size() == points);
    OA_CHECK(cards.root_prefix_poses.size() == 1 && cards.root_prefix_recipes.size() == 1);
    OA_CHECK(cards.root_prefix_ranges.size() == 1);
    OA_CHECK(live::card_root_prefix(cards, static_cast<uint32_t>(type_index), type, next) == 1);
    OA_CHECK(cards.root_prefix_points.size() == points * 2);
    live::clear_cards(cards);
    OA_CHECK(cards.root_prefix_points.empty() && cards.root_prefix_poses.empty());
    OA_CHECK(cards.root_prefix_recipes.empty() && cards.root_prefix_ranges.empty());
}

/// A saturated lookup keeps rendering distinct owners through uncached packets.
void root_prefix_scene_memo_saturation() {
    RootPrefixSceneFixture fixture;
    live::CardTypes types;
    const auto type_index = live::card_type(types, fixture.instance, fixture.prepared);
    OA_CHECK(type_index >= 0);
    if (type_index < 0)
        return;
    const auto& type = types.types[static_cast<size_t>(type_index)];
    live::ModelCards cards;
    OA_CHECK(
        live::card_root_prefix(cards, static_cast<uint32_t>(type_index), type, fixture.recipe) == 0
    );
    OA_CHECK(cards.root_prefix_ranges.size() == 1 && cards.root_prefix_slots.size() == 2048);
    const auto points = cards.root_prefix_points.size();
    std::fill(cards.root_prefix_slots.begin(), cards.root_prefix_slots.end(), 1);
    auto next = fixture.recipe;
    next.geometry = std::make_shared<oa::app::RootPrefixGeometry>(*fixture.recipe.geometry);
    OA_CHECK(live::card_root_prefix(cards, static_cast<uint32_t>(type_index), type, next) == 1);
    OA_CHECK(cards.root_prefix_ranges.size() == 1);
    OA_CHECK(cards.root_prefix_points.size() == points * 2);
    OA_CHECK(cards.root_prefix_poses.size() == 2 && cards.root_prefix_recipes.size() == 2);
    if (cards.root_prefix_poses.size() == 2) {
        OA_CHECK(cards.root_prefix_poses[1].first_point == points);
        OA_CHECK(cards.root_prefix_poses[1].point_count == points);
        OA_CHECK(cards.root_prefix_recipes[1].geometry == next.geometry);
        OA_CHECK(
            std::memcmp(
                cards.root_prefix_points.data(),
                cards.root_prefix_points.data() + points,
                points * sizeof(cards.root_prefix_points[0])
            ) == 0
        );
    }
    OA_CHECK(
        std::all_of(
            cards.root_prefix_slots.begin(), cards.root_prefix_slots.end(), [](uint32_t slot) {
                return slot == 1;
            }
        )
    );
}

/// Preserves lazy corners while joining mixed and repeated prefix bands.
void root_prefix_scene_parallel_packets() {
    RootPrefixSceneFixture fixture;
    fixture.battle.inputs.graphics_flags = 0;
    OA_CHECK(live::build(fixture.battle.inputs, fixture.battle.scene, fixture.battle.error));
    const auto& source = fixture.battle.scene.cards;
    OA_CHECK(source.units.size() == 1 && !source.root_prefix_poses.empty());
    if (source.units.size() != 1 || source.root_prefix_poses.empty())
        return;
    const auto ordinary = joined_card_fixture(1, 20, false);
    auto single = ordinary;
    OA_CHECK(live::append_parallel_model_cards(single, source, 0));
    OA_CHECK(live::append_parallel_model_cards(single, source, 0));
    auto batch = ordinary;
    const std::array<const live::ModelCards*, 2> bands{&source, &source};
    OA_CHECK(live::append_parallel_model_card_bands(batch, bands, 0));
    OA_CHECK(single.root_prefix_points.size() == source.root_prefix_points.size() * 2);
    OA_CHECK(single.root_prefix_poses.size() == source.root_prefix_poses.size() * 2);
    OA_CHECK(single.root_prefix_recipes.size() == single.root_prefix_poses.size());
    OA_CHECK(single.root_prefix_ranges.empty() && batch.root_prefix_ranges.empty());
    OA_CHECK(single.instances[0].root_prefix == 0);
    for (size_t copy = 0; copy < bands.size(); ++copy) {
        const auto& expected_unit = source.units[0];
        const auto& actual_unit = single.units[copy + 1];
        const auto& batch_unit = batch.units[copy + 1];
        OA_CHECK(single.instances[actual_unit.instance].positions == 0);
        OA_CHECK(single.instances[actual_unit.instance].root_prefix == copy + 1);
        const auto& types = fixture.battle.scene.card_types;
        const auto expected_corners = unit_corners(types, source, expected_unit);
        const auto actual_corners = unit_corners(types, single, actual_unit);
        const auto batch_corners = unit_corners(types, batch, batch_unit);
        OA_CHECK(
            actual_corners == expected_corners && batch_corners == expected_corners &&
            !expected_corners.empty()
        );
        if (actual_corners != expected_corners || batch_corners != expected_corners)
            continue;
        for (size_t corner = 0; corner < expected_corners.size(); ++corner) {
            const auto expected =
                live::card_corner(types, source, expected_unit, expected_corners[corner]);
            const auto actual =
                live::card_corner(types, single, actual_unit, actual_corners[corner]);
            const auto batched = live::card_corner(types, batch, batch_unit, batch_corners[corner]);
            OA_CHECK(std::memcmp(&expected, &actual, sizeof(expected)) == 0);
            OA_CHECK(std::memcmp(&expected, &batched, sizeof(expected)) == 0);
        }
    }
    auto bad = source;
    ++bad.root_prefix_poses[0].cosine;
    const auto instances = single.instances.size();
    const auto points = single.root_prefix_points.size();
    OA_CHECK(!live::can_append_parallel_model_cards(single, bad, 0));
    OA_CHECK(!live::append_parallel_model_cards(single, bad, 0));
    OA_CHECK(single.instances.size() == instances && single.root_prefix_points.size() == points);
    const std::array<const live::ModelCards*, 2> malformed{&source, &bad};
    OA_CHECK(!live::append_parallel_model_card_bands(single, malformed, 0));
    OA_CHECK(single.instances.size() == instances && single.root_prefix_points.size() == points);
    bad = source;
    bad.root_prefix_recipes.clear();
    OA_CHECK(!live::can_append_parallel_model_cards(single, bad, 0));
    bad = source;
    bad.units[0].root_prefix = false;
    OA_CHECK(!live::can_append_parallel_model_cards(single, bad, 0));
}

/// Resolves ordinary and owned-prefix shadow corners independently of packet offsets.
std::vector<std::array<float, 3>> root_prefix_shadow_points(const live::Scene& scene) {
    std::vector<std::array<float, 3>> result;
    for (const auto corner : cast_corner_list(scene.card_types, scene.cards)) {
        live::CardUnit unit;
        unit.instance = scene.cards.casts[corner >> 32].instance;
        const auto point = live::card_corner(
            scene.card_types, scene.cards, unit, static_cast<uint32_t>(corner & 0xffffffffU)
        );
        result.push_back({point.x, point.height, point.z});
    }
    return result;
}

/// Captures fixed and float bounds without retaining recipe owners or padding bytes.
std::vector<uint64_t> root_prefix_bounds_payload(const live::RootPrefixBoundsMemo& memo) {
    std::vector<uint64_t> result;
    const auto floats = [&](const auto& values) {
        for (const auto value : values)
            result.push_back(std::bit_cast<uint32_t>(value));
    };
    result.push_back(memo.epoch);
    result.push_back(memo.draws.size());
    result.push_back(memo.pieces.size());
    for (const auto& record : memo.draws) {
        for (const auto value : record.origin)
            result.push_back(std::bit_cast<uint32_t>(value));
        result.insert(
            result.end(),
            {record.visible_mask,
             record.nonempty_mask,
             record.epoch,
             record.first_piece,
             record.piece_count,
             record.domain,
             record.full_view_valid}
        );
        floats(record.full_view.low);
        floats(record.full_view.high);
        floats(record.full_view.picture);
    }
    for (const auto& piece : memo.pieces) {
        for (const auto point : {piece.fixed.low, piece.fixed.high})
            for (const auto value : {point.x, point.y, point.z})
                result.push_back(std::bit_cast<uint32_t>(value));
        floats(piece.low);
        floats(piece.high);
        result.push_back(piece.valid);
    }
    return result;
}

/// Compares rendered triangles and the scalar decisions affected by exact bounds.
void check_root_prefix_bounds_frame(const live::Scene& expected, const live::Scene& actual) {
    check_body_material_frame(expected, actual);
    OA_CHECK(root_prefix_shadow_points(expected) == root_prefix_shadow_points(actual));
    OA_CHECK(expected.cards.units.size() == actual.cards.units.size());
    for (size_t at = 0; at < std::min(expected.cards.units.size(), actual.cards.units.size());
         ++at) {
        const auto& a = expected.cards.units[at];
        const auto& b = actual.cards.units[at];
        OA_CHECK(
            std::tie(
                a.unit_id,
                a.vertex,
                a.index_count,
                a.left,
                a.top,
                a.right,
                a.bottom,
                a.bounded,
                a.marker,
                a.body_lod,
                a.root_prefix,
                a.displayed_anchor
            ) ==
            std::tie(
                b.unit_id,
                b.vertex,
                b.index_count,
                b.left,
                b.top,
                b.right,
                b.bottom,
                b.bounded,
                b.marker,
                b.body_lod,
                b.root_prefix,
                b.displayed_anchor
            )
        );
    }
    OA_CHECK(expected.cards.casts.size() == actual.cards.casts.size());
    for (size_t at = 0; at < std::min(expected.cards.casts.size(), actual.cards.casts.size());
         ++at) {
        const auto& a = expected.cards.casts[at];
        const auto& b = actual.cards.casts[at];
        OA_CHECK(
            std::tie(
                a.kind, a.base, a.ground_half, a.least_height, a.light, a.depth, a.across, a.down
            ) ==
            std::tie(
                b.kind, b.base, b.ground_half, b.least_height, b.light, b.depth, b.across, b.down
            )
        );
    }
    for (size_t at = 0; at < std::min(expected.unit_detail.size(), actual.unit_detail.size());
         ++at) {
        const auto& a = expected.unit_detail[at];
        const auto& b = actual.unit_detail[at];
        OA_CHECK(std::bit_cast<uint32_t>(a.pixels) == std::bit_cast<uint32_t>(b.pixels));
        for (size_t axis = 0; axis < a.center.size(); ++axis)
            OA_CHECK(
                std::bit_cast<uint32_t>(a.center[axis]) == std::bit_cast<uint32_t>(b.center[axis])
            );
        OA_CHECK(
            std::tie(
                a.pixels,
                a.center,
                a.body_piece_mask,
                a.body_medium_piece_mask,
                a.surface_outside,
                a.shadow_outside
            ) ==
            std::tie(
                b.pixels,
                b.center,
                b.body_piece_mask,
                b.body_medium_piece_mask,
                b.surface_outside,
                b.shadow_outside
            )
        );
    }
}

/// Keeps fractional, signed and sparse body bounds identical to uncached arithmetic.
void root_prefix_bounds_exact_frames() {
    bool strict_subset = false;
    for (const size_t pieces : {size_t{2}, size_t{8}, size_t{64}})
        for (const float scale : {0.4F, 0.8F, 1.6F}) {
            RootPrefixSceneFixture fixture(pieces);
            auto& battle = fixture.battle;
            auto& draw = battle.draws.models[0];
            constexpr int32_t fixed = oa::app::root_prefix_fixed_scale;
            draw.shown_position =
                oa::FixedVec3{16 * fixed + fixed / 3, fixed / 7, 16 * fixed - fixed / 5};
            fixture.recipe.placement.x += fixed / 11;
            draw.root_prefix = fixture.recipe;
            if (pieces == 64)
                for (size_t piece = 1; piece + 1 < pieces; ++piece)
                    fixture.instance.pieces()[piece].flags &=
                        ~static_cast<uint16_t>(oa::sim::model_runtime::PieceFlag::visible);
            battle.inputs.clip_projection = {
                scale,
                -0.0F,
                -0.21F * scale,
                48.375F,
                -0.17F * scale,
                -0.5F * scale,
                scale,
                49.8125F,
                0,
                -0.001F,
                0,
                0.5F
            };
            battle.inputs.detail_scale = 0.5F;
            live::Scene cached, ordinary;
            auto cached_inputs = battle.inputs;
            live::begin_root_prefix_bounds(cached_inputs, cached);
            OA_CHECK(live::root_prefix_supported(cached_inputs, draw, *draw.root_prefix));
            OA_CHECK(cached.root_prefix_bounds.draws.size() == 1);
            if (cached.root_prefix_bounds.draws.empty())
                continue;
            auto& record = cached.root_prefix_bounds.draws[0];
            OA_CHECK(record.epoch == cached.root_prefix_bounds.epoch && record.full_view_valid);
            if (pieces == 64)
                OA_CHECK(record.visible_mask == (uint64_t{1} | (uint64_t{1} << 63)));
            auto ordinary_inputs = battle.inputs;
            live::begin_root_prefix_bounds(ordinary_inputs, ordinary, 0);
            // A matching key must consume the retained numeric view, rather
            // than silently measuring every request through the uncached path.
            const auto saved_view = record.full_view;
            constexpr float outside_picture_limit = 2097152;
            record.full_view.picture.fill(outside_picture_limit);
            OA_CHECK(!live::root_prefix_supported(cached_inputs, draw, *draw.root_prefix));
            OA_CHECK(live::root_prefix_supported(ordinary_inputs, draw, *draw.root_prefix));
            record.full_view = saved_view;
            const auto payload = root_prefix_bounds_payload(cached.root_prefix_bounds);
            OA_CHECK(live::build(ordinary_inputs, ordinary, battle.error));
            OA_CHECK(live::build(cached_inputs, cached, battle.error));
            check_root_prefix_bounds_frame(ordinary, cached);
            if (pieces == 8 && cached.unit_detail.size() == 1) {
                const auto& detail = cached.unit_detail[0];
                const auto selected =
                    detail.body_lod == 1 ? detail.body_piece_mask : detail.body_medium_piece_mask;
                strict_subset |= detail.body_lod != 0 && selected != record.visible_mask;
            }
            OA_CHECK(root_prefix_bounds_payload(cached.root_prefix_bounds) == payload);
            OA_CHECK(!cached.root_prefix_bounds.draws[0].recipe.geometry);
            OA_CHECK(ordinary.root_prefix_bounds.draws.empty());
        }
    OA_CHECK(strict_subset);
}

/// Every changed key bypasses poisoned bounds rather than reusing an earlier recipe.
void root_prefix_bounds_key_misses() {
    for (unsigned change = 0; change < 9; ++change) {
        RootPrefixSceneFixture fixture;
        auto& battle = fixture.battle;
        auto& draw = battle.draws.models[0];
        live::Scene cached, ordinary;
        auto inputs = battle.inputs;
        live::begin_root_prefix_bounds(inputs, cached);
        OA_CHECK(live::root_prefix_supported(inputs, draw, *draw.root_prefix));
        OA_CHECK(cached.root_prefix_bounds.draws.size() == 1);
        if (cached.root_prefix_bounds.draws.empty())
            continue;
        auto& record = cached.root_prefix_bounds.draws[0];
        record.full_view.low.fill(-2000);
        record.full_view.high.fill(-1900);
        record.full_view.picture.fill(-2000);
        for (auto& piece : cached.root_prefix_bounds.pieces) {
            piece.fixed = {
                {-100 * 65536, -100 * 65536, -100 * 65536}, {-90 * 65536, -90 * 65536, -90 * 65536}
            };
            piece.low.fill(-2000);
            piece.high.fill(-1900);
        }
        auto& recipe = *draw.root_prefix;
        switch (change) {
        case 0:
            recipe.geometry = std::make_shared<oa::app::RootPrefixGeometry>(*recipe.geometry);
            break;
        case 1:
            ++recipe.rotation.sine;
            break;
        case 2:
            --recipe.rotation.cosine;
            break;
        case 3:
            ++recipe.placement.x;
            break;
        case 4:
            draw.shown_position = fixture.unit.position;
            ++draw.shown_position->x;
            break;
        case 5:
            inputs.clip_projection[1] = -0.0F;
            break;
        case 6:
            inputs.clip_projection[0] = std::nextafter(inputs.clip_projection[0], 1.0F);
            break;
        case 7:
            fixture.instance.pieces()[1].flags &=
                ~static_cast<uint16_t>(oa::sim::model_runtime::PieceFlag::visible);
            break;
        case 8:
            ++inputs.root_prefix_bounds_epoch;
            break;
        }
        auto ordinary_inputs = inputs;
        live::begin_root_prefix_bounds(ordinary_inputs, ordinary, 0);
        OA_CHECK(live::build(ordinary_inputs, ordinary, battle.error));
        OA_CHECK(live::build(inputs, cached, battle.error));
        check_root_prefix_bounds_frame(ordinary, cached);
    }
}

/// Admission keeps live map and unit gates, and foreign draws cannot seed an epoch.
void root_prefix_bounds_live_admission() {
    RootPrefixSceneFixture fixture;
    auto& battle = fixture.battle;
    auto& draw = battle.draws.models[0];
    live::Scene scene;
    auto inputs = battle.inputs;
    live::begin_root_prefix_bounds(inputs, scene);
    const auto copied = draw;
    OA_CHECK(live::root_prefix_supported(inputs, copied, *copied.root_prefix));
    OA_CHECK(scene.root_prefix_bounds.draws.size() == 1);
    if (scene.root_prefix_bounds.draws.empty())
        return;
    OA_CHECK(scene.root_prefix_bounds.draws[0].epoch == 0);
    OA_CHECK(live::root_prefix_supported(inputs, draw, *draw.root_prefix));
    fixture.unit.state_flags |= oa::present::model::unit_state_cloaked;
    OA_CHECK(!live::root_prefix_supported(inputs, draw, *draw.root_prefix));
    fixture.unit.state_flags &= ~oa::present::model::unit_state_cloaked;
    const auto attributes = battle.map.attributes;
    battle.map.attributes.clear();
    OA_CHECK(!live::root_prefix_supported(inputs, draw, *draw.root_prefix));
    battle.map.attributes = attributes;
    fixture.unit.position.y = 4 * oa::app::root_prefix_fixed_scale;
    inputs.sea_level = 2;
    for (auto& attribute : battle.map.attributes)
        attribute.height = 3;
    live::begin_root_prefix_bounds(inputs, scene);
    OA_CHECK(live::root_prefix_supported(inputs, draw, *draw.root_prefix));
    for (auto& attribute : battle.map.attributes)
        attribute.height = 0;
    OA_CHECK(!live::root_prefix_supported(inputs, draw, *draw.root_prefix));
    for (auto& attribute : battle.map.attributes)
        attribute.height = 3;
    auto replacement = std::make_shared<oa::app::RootPrefixGeometry>(*fixture.recipe.geometry);
    draw.root_prefix->geometry = replacement;
    live::begin_root_prefix_bounds(inputs, scene);
    OA_CHECK(live::root_prefix_supported(inputs, draw, *draw.root_prefix));
    std::weak_ptr<const oa::app::RootPrefixGeometry> old_owner = replacement;
    replacement.reset();
    draw.root_prefix->geometry = fixture.recipe.geometry;
    live::begin_root_prefix_bounds(inputs, scene);
    OA_CHECK(old_owner.expired());
    replacement = std::make_shared<oa::app::RootPrefixGeometry>(*fixture.recipe.geometry);
    draw.root_prefix->geometry = replacement;
    live::begin_root_prefix_bounds(inputs, scene);
    OA_CHECK(live::root_prefix_supported(inputs, draw, *draw.root_prefix));
    std::weak_ptr<const oa::app::RootPrefixGeometry> aborted_owner = replacement;
    replacement.reset();
    draw.root_prefix->geometry = fixture.recipe.geometry;
    inputs.root_prefix_enabled = false;
    live::begin_root_prefix_bounds(inputs, scene);
    OA_CHECK(aborted_owner.expired() && !scene.root_prefix_bounds.prepared);
    OA_CHECK(inputs.root_prefix_bounds == nullptr && inputs.root_prefix_bounds_epoch == 0);
}

/// Epochs, moved Scenes and refused allocations retain the uncached frame.
void root_prefix_bounds_lifecycle() {
    RootPrefixSceneFixture fixture;
    auto& battle = fixture.battle;
    const auto& draw = battle.draws.models[0];
    live::Scene ordinary;
    auto ordinary_inputs = battle.inputs;
    live::begin_root_prefix_bounds(ordinary_inputs, ordinary, 0);
    OA_CHECK(live::build(ordinary_inputs, ordinary, battle.error));
    live::Scene capped;
    auto capped_inputs = battle.inputs;
    live::begin_root_prefix_bounds(
        capped_inputs,
        capped,
        sizeof(live::RootPrefixBoundsMemo) + sizeof(live::RootPrefixBoundsRecord)
    );
    OA_CHECK(capped.root_prefix_bounds.draws.empty() && capped.root_prefix_bounds.pieces.empty());
    OA_CHECK(live::build(capped_inputs, capped, battle.error));
    check_root_prefix_bounds_frame(ordinary, capped);
    for (const size_t failed_allocation : {size_t{0}, size_t{1}}) {
        live::Scene scene;
        auto inputs = battle.inputs;
        ground_allocations = refused_ground_allocations = 0;
        ground_allocation_to_refuse = failed_allocation;
        watch_ground_allocations = true;
        live::begin_root_prefix_bounds(inputs, scene);
        watch_ground_allocations = false;
        ground_allocation_to_refuse = std::numeric_limits<size_t>::max();
        OA_CHECK(refused_ground_allocations == 1);
        OA_CHECK(scene.root_prefix_bounds.draws.empty() && scene.root_prefix_bounds.pieces.empty());
        OA_CHECK(live::root_prefix_supported(inputs, draw, *draw.root_prefix));
        OA_CHECK(live::build(inputs, scene, battle.error));
        check_root_prefix_bounds_frame(ordinary, scene);
    }
    live::Scene consumed;
    auto consumed_inputs = battle.inputs;
    live::begin_root_prefix_bounds(consumed_inputs, consumed);
    const auto prepared = consumed.root_prefix_bounds.epoch;
    OA_CHECK(live::build(consumed_inputs, consumed, battle.error));
    OA_CHECK(
        consumed.root_prefix_bounds.epoch == prepared && !consumed.root_prefix_bounds.prepared
    );
    OA_CHECK(live::build(consumed_inputs, consumed, battle.error));
    OA_CHECK(consumed.root_prefix_bounds.epoch != prepared);
    check_root_prefix_bounds_frame(ordinary, consumed);
    consumed = live::Scene{};
    OA_CHECK(live::build(consumed_inputs, consumed, battle.error));
    check_root_prefix_bounds_frame(ordinary, consumed);
    live::Scene source;
    auto inputs = battle.inputs;
    live::begin_root_prefix_bounds(inputs, source);
    OA_CHECK(live::root_prefix_supported(inputs, draw, *draw.root_prefix));
    const auto epoch = source.root_prefix_bounds.epoch;
    live::Scene moved = std::move(source);
    OA_CHECK(live::build(inputs, moved, battle.error));
    OA_CHECK(moved.root_prefix_bounds.epoch != epoch);
    check_root_prefix_bounds_frame(ordinary, moved);
    const auto consumed_epoch = moved.root_prefix_bounds.epoch;
    OA_CHECK(live::build(inputs, moved, battle.error));
    OA_CHECK(moved.root_prefix_bounds.epoch != consumed_epoch);
    check_root_prefix_bounds_frame(ordinary, moved);
}

/// A changed floating-point control cannot reuse earlier floating bounds.
void root_prefix_bounds_rounding() {
    const int saved = std::fegetround();
    OA_CHECK(saved != -1);
    if (saved == -1)
        return;

    struct RestoreRounding {
        int mode{};

        ~RestoreRounding() { std::fesetround(mode); }
    } restore{saved};

    const bool nearest = std::fesetround(FE_TONEAREST) == 0;
    OA_CHECK(nearest);
    if (!nearest)
        return;
    RootPrefixSceneFixture fixture;
    auto& battle = fixture.battle;
    const auto& draw = battle.draws.models[0];
    live::Scene cached, ordinary;
    auto inputs = battle.inputs;
    live::begin_root_prefix_bounds(inputs, cached);
    OA_CHECK(live::root_prefix_supported(inputs, draw, *draw.root_prefix));
    if (cached.root_prefix_bounds.draws.empty())
        return;
    cached.root_prefix_bounds.draws[0].full_view.picture.fill(-2000);
    OA_CHECK(std::fesetround(FE_UPWARD) == 0);
    auto ordinary_inputs = inputs;
    live::begin_root_prefix_bounds(ordinary_inputs, ordinary, 0);
    OA_CHECK(live::build(ordinary_inputs, ordinary, battle.error));
    OA_CHECK(live::build(inputs, cached, battle.error));
    check_root_prefix_bounds_frame(ordinary, cached);
}

/// Keeps owned recipes through separated worker intervals and actual material pauses.
/// @param ordered_packing enables the Enhanced ordered model-material pass
void root_prefix_scene_multiple_ranges(bool ordered_packing) {
    MultipleModelRangeFixture fixture;
    RootPrefixSceneFixture prefix;
    auto& battle = fixture.bodies.battle;
    battle.inputs.body_lod_enabled = ordered_packing;
    battle.inputs.root_prefix_enabled = true;
    battle.inputs.nanolathe_lighting = false;
    constexpr std::array gaps{
        MultipleModelRangeFixture::first_gap,
        MultipleModelRangeFixture::second_gap,
        MultipleModelRangeFixture::suffix
    };
    for (uint32_t index = 0; index < MultipleModelRangeFixture::population; ++index) {
        if (std::find(gaps.begin(), gaps.end(), index) != gaps.end())
            continue;
        auto& draw = battle.draws.models[index];
        draw.model.instance = &prefix.instance;
        draw.model.prepared = &prefix.prepared;
        draw.model.state = &prefix.state;
        draw.root_prefix = prefix.recipe;
    }
    auto suffix_material = fixture.unique_material;
    constexpr uint8_t suffix_color = 4;
    for (auto& object : suffix_material.objects)
        for (auto& primitive : object.primitives)
            primitive.color = suffix_color;
    std::fill_n(battle.palette.begin() + suffix_color * oa::palette_entry_bytes, 3, uint8_t{190});
    const auto canonical = fixture.units;
    const auto revision = prefix.instance.materialization_revision();
    oa::platform::job_pool::Pool pool(4);
    live::Scene serial, parallel;
    const auto compare = [&] {
        battle.inputs.pool = nullptr;
        live::begin_root_prefix_bounds(battle.inputs, serial, 0);
        OA_CHECK(live::build(battle.inputs, serial, battle.error));
        battle.inputs.pool = &pool;
        live::begin_root_prefix_bounds(battle.inputs, parallel);
        for (const auto& draw : battle.draws.models)
            if (draw.root_prefix)
                OA_CHECK(live::root_prefix_supported(battle.inputs, draw, *draw.root_prefix));
        const auto payload = root_prefix_bounds_payload(parallel.root_prefix_bounds);
        OA_CHECK(live::build(battle.inputs, parallel, battle.error));
        OA_CHECK(root_prefix_bounds_payload(parallel.root_prefix_bounds) == payload);
        OA_CHECK(battle.error.empty());
        check_body_material_frame(serial, parallel);
        OA_CHECK(serial.model_count == parallel.model_count);
        OA_CHECK(serial.shadow_count == parallel.shadow_count);
        OA_CHECK(serial.translucent_vertices.size() == parallel.translucent_vertices.size());
        if (serial.translucent_vertices.size() == parallel.translucent_vertices.size() &&
            !serial.translucent_vertices.empty())
            OA_CHECK(
                std::memcmp(
                    serial.translucent_vertices.data(),
                    parallel.translucent_vertices.data(),
                    serial.translucent_vertices.size() * sizeof(serial.translucent_vertices[0])
                ) == 0
            );
        OA_CHECK(
            std::equal(
                serial.translucent_ranges.begin(),
                serial.translucent_ranges.end(),
                parallel.translucent_ranges.begin(),
                parallel.translucent_ranges.end(),
                [](const auto& left, const auto& right) {
                    return left.unit_id == right.unit_id &&
                           left.first_vertex == right.first_vertex &&
                           left.vertex_count == right.vertex_count;
                }
            )
        );
        OA_CHECK(serial.cards.units.size() == parallel.cards.units.size());
        for (std::size_t at = 0;
             at < std::min(serial.cards.units.size(), parallel.cards.units.size());
             ++at) {
            const auto& left = serial.cards.units[at];
            const auto& right = parallel.cards.units[at];
            OA_CHECK(
                std::tie(
                    left.unit_id,
                    left.index_count,
                    left.root_prefix,
                    left.left,
                    left.top,
                    left.right,
                    left.bottom,
                    left.bounded,
                    left.displayed_anchor
                ) ==
                std::tie(
                    right.unit_id,
                    right.index_count,
                    right.root_prefix,
                    right.left,
                    right.top,
                    right.right,
                    right.bottom,
                    right.bounded,
                    right.displayed_anchor
                )
            );
        }
        OA_CHECK(
            std::count_if(
                parallel.cards.units.begin(), parallel.cards.units.end(), [](const auto& unit) {
                    return unit.root_prefix;
                }
            ) == MultipleModelRangeFixture::candidate_slots
        );
        OA_CHECK(serial.cards.casts.size() == parallel.cards.casts.size());
        for (std::size_t at = 0;
             at < std::min(serial.cards.casts.size(), parallel.cards.casts.size());
             ++at) {
            const auto& left = serial.cards.casts[at];
            const auto& right = parallel.cards.casts[at];
            OA_CHECK(
                std::tie(
                    left.kind,
                    left.base,
                    left.ground_half,
                    left.least_height,
                    left.light,
                    left.depth,
                    left.across,
                    left.down
                ) ==
                std::tie(
                    right.kind,
                    right.base,
                    right.ground_half,
                    right.least_height,
                    right.light,
                    right.depth,
                    right.across,
                    right.down
                )
            );
        }
        OA_CHECK(root_prefix_shadow_points(serial) == root_prefix_shadow_points(parallel));
        OA_CHECK(!parallel.cards.root_prefix_points.empty());
        OA_CHECK(!parallel.cards.root_prefix_recipes.empty());
        for (const auto& recipe : parallel.cards.root_prefix_recipes)
            OA_CHECK(recipe.geometry == prefix.recipe.geometry);
        OA_CHECK(prefix.instance.materialization_revision() == revision);
        for (const auto& piece : prefix.instance.pieces())
            OA_CHECK(piece.transformed_vertices.empty());
        OA_CHECK(
            std::memcmp(
                canonical.data(), fixture.units.data(), canonical.size() * sizeof(canonical[0])
            ) == 0
        );
    };
    const auto accepted = [&](bool packed = false) {
        const auto& work = parallel.model_work_counts;
        OA_CHECK(work.candidate_bands == 4 && work.accepted_bands == 4);
        OA_CHECK(work.candidate_slots == MultipleModelRangeFixture::candidate_slots);
        OA_CHECK(work.accepted_slots == MultipleModelRangeFixture::candidate_slots);
        OA_CHECK(work.fallback_frames == 0);
        if (packed) {
            OA_CHECK(parallel.passes.models.materials_packed > 0);
            OA_CHECK(parallel.passes.models.texels_packed > 0);
        } else {
            OA_CHECK(parallel.passes.models.materials_packed == 0);
            OA_CHECK(parallel.passes.models.texels_packed == 0);
        }
    };
    compare();
    compare();
    accepted();
    // Only the serial middle draw requests this cold material. Enhanced
    // ordered packing retains the joined packets; the false gate keeps
    // the original complete serial retry and the same geometry reference.
    battle.draws.models[MultipleModelRangeFixture::first_gap].model.prepared =
        &fixture.unique_material;
    compare();
    if (ordered_packing) {
        accepted(true);
    } else {
        OA_CHECK(parallel.model_work_counts.candidate_bands == 4);
        OA_CHECK(parallel.model_work_counts.accepted_bands == 0);
        OA_CHECK(parallel.model_work_counts.accepted_slots == 0);
        OA_CHECK(parallel.model_work_counts.fallback_frames == 1);
        OA_CHECK(parallel.passes.models.materials_packed > 0);
        OA_CHECK(parallel.passes.models.texels_packed > 0);
    }
    compare();
    accepted();
    // Both policies retain complete joined intervals before a cold suffix.
    battle.draws.models[MultipleModelRangeFixture::suffix].model.prepared = &suffix_material;
    compare();
    accepted(true);
    compare();
    accepted();
}

/// The same owned-geometry reference covers ordered packing and the old false gate.
void root_prefix_scene_multiple_ranges() {
    root_prefix_scene_multiple_ranges(false);
    root_prefix_scene_multiple_ranges(true);
}

} // namespace

int main() {
    root_prefix_bounds_exact_frames();
    root_prefix_bounds_key_misses();
    root_prefix_bounds_live_admission();
    root_prefix_bounds_lifecycle();
    root_prefix_bounds_rounding();
    root_prefix_scene_owned_geometry();
    root_prefix_scene_proxy_symmetry();
    root_prefix_scene_clear_geometry();
    root_prefix_scene_virtual_image_frames();
    root_prefix_scene_admission();
    root_prefix_scene_incomplete_terrain();
    root_prefix_scene_conservative_admission();
    root_prefix_scene_card_rollback();
    root_prefix_scene_memo_saturation();
    root_prefix_scene_parallel_packets();
    root_prefix_scene_multiple_ranges();
    omitted_model_snapshots();
    omitted_model_material_retries();
    interior_model_cull_tests();
    body_detail_pose_geometry();
    body_lod_geometry_tests();
    body_lod_card_tests();
    cast_corner_counts_tests();
    animated_body_lod_scene();
    crowded_animated_body_lod();
    crowded_body_position_budget();
    offscreen_body_surface_skip();
    caster_index_piece_policy();
    caster_index_building_walls();
    caster_index_one_group();
    caster_index_past_the_budget();
    caster_index_coarse_equivalence();
    water_surface_bounds();
    sea_bed_follows_swells();
    water_art_keeps_banks_still();
    water_disturbance_visibility();
    naval_reflection_visibility();
    model_shade_parity();
    model_shade_seams();
    projectile_world_depth();
    underwater_effect_altitude();
    underwater_features();
    painted_projection();
    canonical_terrain_grid();
    twisted_terrain_follows_simulation();
    clipped_texture_bounds();
    fog_materials();
    terrain_mip_colours();
    terrain_wider_than_atlas();
    terrain_demand_exact_sources();
    terrain_demand_fog_sources();
    terrain_demand_other_frame_inputs();
    terrain_demand_rounding_control();
    terrain_demand_room_and_empty_views();
    terrain_demand_storage_fallback();
    terrain_room_remembered();
    reserved_rows_keep_full_ground();
    terrain_detail_returns();
    picture_rows_keep_ground_detail();
    picture_rows_leave_the_ground_its_edges();
    turned_cliff_art();
    continuous_bank({48, 72, 96}, 72, 80, 76);
    continuous_bank({48, 76, 104}, 72, 76);
    continuous_bank({52, 76, 100}, 70, 78);
    continuous_bank({48, 79, 110}, 72, 73);
    continuous_bank({48, 78, 108}, 72, 74);
    tall_bank_walks(TallBack::hillside);
    tall_bank_walks(TallBack::wall);
    tall_bank_walks(TallBack::steps);
    tall_bank_walks(TallBack::corner);
    tall_bank_walks(TallBack::bridge);
    walked_bank_is_whole();
    bank_leaves_snow_at_its_foot();
    bank_shows_a_faint_change_once();
    isolated_summit();
    high_map_edge();
    moving_ground_detail();
    terrain_held_while_moving();
    terrain_outgrown_while_moving();
    terrain_square_given_back();
    terrain_squares_given_back_whole();
    coarse_ground_far_out();
    terrain_beyond_picture();
    ground_kept_while_moving();
    contained_camera_ground();
    edge_of_sight_as_from_above();
    smooth_fog_boundary();
    terrain_zoom_detail();
    particle_zoom_detail();
    atlas_reuse();
    terrain_material_mutation();
    ground_kept_while_unchanged();
    atlas_repack_rows();
    emptied_atlas_uploads_packed_rows();
    pictures_beyond_atlas();
    rest_packs_a_full_atlas_once();
    terrain_material_repack();
    planned_model_visibility();
    directional_preview_scan();
    preview_sweep_hides_far_faces();
    unit_model_at_the_edge_of_sight();
    model_key_walls_and_cloak();
    model_pack_shading();
    model_material_lifetime();
    animated_frames_follow_classic_tiers();
    terrain_decals();
    sprite_material_lifetime();
    persistent_material_sources();
    cropped_ground_sprites();
    building_foundations();
    foundations_cut_once();
    foundations_recut_where_plots_change();
    foundation_candidates();
    structure_base_above_ground();
    cached_unit_shadows();
    frame_rows_hold_unit_shadows();
    frame_rows_grow_for_spilled_shadows();
    frame_rows_hold_effects();
    frame_rows_begin_for_tall_effects();
    frame_rows_kept_beside_wide_ground();
    frame_effect_fallbacks();
    ground_index_reuse();
    ground_index_build_diagnostics();
    ground_index_build_record_storage();
    ground_index_card_queries();
    ground_points_preserve_queries();
    ground_index_bounds_on_threads();
    ground_index_bounds_revision_reuse();
    ground_query_preparation();
    ground_query_preparation_sources();
    ground_query_preparation_owns_sources();
    ground_query_preparation_allocation_recovery();
    passes_on_threads();
    ground_drawn_ahead_on_threads();
    moving_camera_comes_back_to_its_picture();
    models_on_card();
    shared_model_positions();
    shared_model_coordinate_rounding();
    card_placement_records();
    placed_models_match_processor_floats();
    indexed_model_vertex_projection();
    high_indexed_model_vertex_projection();
    strategic_unit_markers_without_models();
    strategic_unit_marker_visibility();
    strategic_unit_marker_visibility_controls();
    strategic_unit_marker_population();
    strategic_unit_markers_on_threads();
    strategic_unit_markers_on_card();
    strategic_unit_marker_mixed_passes();
    strategic_unit_marker_water_budget();
    projected_unit_detail();
    shared_unit_detail_bounds();
    unit_detail_bounds_every_place();
    shared_unit_detail_texture_visibility();
    unit_detail_on_threads();
    crowded_unit_detail();
    large_shared_model_scene();
    shadows_on_card();
    ground_shadows_in_view();
    preplanned_omission_validation();
    geometry_shadow_frame_policy();
    physical_model_bands();
    physical_model_multiple_ranges();
    parallel_model_card_join();
    aircraft_shadow_altitude();
    aircraft_shadow_as_the_game_casts_it();
    flash_masks_and_effect_altitude();
    spatial_particles();
    particle_screen_bounds();
    surface_explosions();
    flash_ground_work();
    flash_lies_round_its_fireball();
    explosions_whole_in_a_tilted_view();
    dying_features_face_the_camera();
    model_face_winding();
    bounds_and_invalid_inputs();
    second_game_scene_tests();
    ridges_hide_blasts();
    slopes_hide_no_fire_before_them();
    return oa::test::check_exit_status();
}
