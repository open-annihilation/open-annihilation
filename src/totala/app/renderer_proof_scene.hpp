// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "renderer_proof_gpu.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace oa::app::renderer_proof_scene {

/// Fixed viewport dimensions for the installed-asset comparison.
inline constexpr uint32_t scene_width = 640;
inline constexpr uint32_t scene_height = 480;

/// A material's pixel rectangle in the common atlas.
struct AtlasRect {
    uint32_t x{};
    uint32_t y{};
    uint32_t width{};
    uint32_t height{};
};

/// Places texture rectangles in rows below a painted terrain page.
struct AtlasShelf {
    uint32_t width{}, limit{}, y{}, x{}, row_height{};

    /// @param w material width in pixels
    /// @param h material height in pixels
    /// @return the next available rectangle, throwing if the page is full
    AtlasRect place(uint32_t w, uint32_t h);
};

/// Adds an upright textured rectangle with its hotspot on the terrain.
/// @param[out] vertices world triangles in submission order
/// @param rectangle source texels with transparent holes
/// @param left painted x coordinate at the left edge
/// @param top painted y coordinate at the top edge
/// @param anchor painted y coordinate at the foot
/// @param height world elevation of the foot
/// @param width_px atlas width in texels
/// @param height_px atlas height in texels
void append_cutout(
    std::vector<renderer_proof_gpu::Vertex>& vertices,
    AtlasRect rectangle,
    float left,
    float top,
    float anchor,
    float height,
    uint32_t width_px,
    uint32_t height_px
);

/// Adds a painted crop as two world triangles per height cell.
/// @param[out] vertices vertices with positions and atlas coordinates
/// @param width crop width in pixels, a whole number of cells
/// @param height crop height in pixels, a whole number of cells
/// @param cell_size cell edge in pixels, positive
/// @param texture_width atlas width in texels
/// @param texture_height atlas height in texels
/// @param elevation height in pixels at a crop corner, including the far edges
template <class Vertex, class Elevation>
void append_ground(
    std::vector<Vertex>& vertices,
    uint32_t width,
    uint32_t height,
    uint32_t cell_size,
    uint32_t texture_width,
    uint32_t texture_height,
    Elevation elevation
) {
    const auto vertex = [&](uint32_t x, uint32_t y) {
        const float altitude = elevation(x, y);
        return Vertex{
            static_cast<float>(x),
            altitude,
            static_cast<float>(y) + altitude * 0.5F,
            static_cast<float>(x) / static_cast<float>(texture_width),
            static_cast<float>(y) / static_cast<float>(texture_height)
        };
    };
    for (uint32_t y = 0; y < height; y += cell_size) {
        for (uint32_t x = 0; x < width; x += cell_size) {
            const Vertex top_left = vertex(x, y);
            const Vertex top_right = vertex(x + cell_size, y);
            const Vertex bottom_left = vertex(x, y + cell_size);
            const Vertex bottom_right = vertex(x + cell_size, y + cell_size);
            vertices.insert(
                vertices.end(),
                {top_left, top_right, bottom_right, top_left, bottom_right, bottom_left}
            );
        }
    }
}

/// Owned geometry, atlas and independently rasterised reference images.
struct Scene {
    uint32_t width{scene_width};
    uint32_t height{scene_height};
    std::vector<renderer_proof_gpu::Vertex> vertices{};
    std::size_t terrain_vertex_count{};
    std::vector<uint8_t> texture_rgba{};
    uint32_t texture_width{};
    uint32_t texture_height{};
    std::vector<uint8_t> classic_rgba{};
    std::vector<uint8_t> classic_terrain_rgba{};
    std::string description{};
};

/// Builds a fixed terrain, unit and wreck scene from an installed game.
///
/// Terrain geometry lifts painted coordinates by half the sampled height;
/// this is an approximation, not the map's own geometry.
/// The classic reference uses the existing terrain and model rasterisers.
///
/// @param game_dir directory containing the player's installed game archives
/// @param[out] scene the completed scene; unchanged on failure
/// @param[out] error the failure reason, or empty on success
/// @return true when the scene and both reference images were built
[[nodiscard]] bool build(const std::filesystem::path& game_dir, Scene& scene, std::string& error);

} // namespace oa::app::renderer_proof_scene
