// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "replay.hpp"

#include "oa/present/model_pipeline.hpp"
#include "oa/present/model_pipeline/mesh_raster.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace oa::fixture_game {
namespace {

namespace drawing = oa::present::drawing;
namespace pipeline = oa::present::model_pipeline;
namespace scene = oa::present::scene;
using oa::present::PictureUse;

constexpr int32_t word_bytes = 4;

/// A colour of a draw as a word.
uint32_t word_of(const scene::Rgb& colour) noexcept {
    return 0xff000000U | uint32_t{colour[0]} << 16 | uint32_t{colour[1]} << 8 | colour[2];
}

/// Copies a plane of indices, but for the clear ones, in its colours.
void copy_indices(
    const Picture& to,
    const drawing::Plane<const uint8_t>& from,
    int32_t x,
    int32_t y,
    const oa::present::ColourTables& colours
) {
    drawing::copy_plane_clipped(to, from, x, y, [&](uint32_t* out, uint8_t index) {
        if (index != 0)
            *out = fixture_game::word_of(colours, index);
    });
}

void draw_ground(
    const scene::View& view, const oa::present::GameRenderProfile& rules, const Picture& to
) {
    const auto& ground = *rules.terrain;
    const auto colours = rules.colours(rules.context, PictureUse::terrain, 0);
    constexpr int32_t edge = scene::terrain_cell_edge;
    const int32_t last_x = std::min(ground.cells_x - 1, (view.camera_x + to.width) / edge);
    const int32_t last_y = std::min(ground.cells_y - 1, (view.camera_y + to.height) / edge);
    for (int32_t y = std::max(0, view.camera_y / edge); y <= last_y; ++y)
        for (int32_t x = std::max(0, view.camera_x / edge); x <= last_x; ++x) {
            const auto cell = ground.cell(ground.context, x, y);
            copy_indices(
                to,
                {ground.indices(ground.context, cell.picture), ground.picture_side, edge, edge},
                x * edge - view.camera_x,
                y * edge - view.camera_y,
                colours
            );
        }
}

void draw_model(
    const scene::Frame& frame,
    const scene::MeshDraw& mesh,
    const oa::present::GameRenderProfile& rules,
    const Picture& to
) {
    // Room for the tower round its position, which lies on this pixel.
    constexpr int32_t side = 80;
    constexpr int32_t origin_x = 40;
    constexpr int32_t origin_y = 56;
    constexpr int32_t fixed_shift = 16;
    std::array<uint8_t, std::size_t{side} * side> indices{};
    std::array<uint8_t, std::size_t{side} * side> depth{};
    const auto colours = rules.colours(rules.context, PictureUse::unit, mesh.colour_set);
    pipeline::MeshLook look;
    look.policy = &rules.model;
    look.shade = colours.shade;
    look.team = mesh.team;
    look.lit = mesh.lit;
    pipeline::draw_mesh(
        {indices.data(), depth.data(), side, side},
        *mesh.model,
        scene::pieces_of(frame, mesh),
        {},
        look,
        [](void*, const scene::FixedPoint& point) {
            auto placed = pipeline::project_fixed(point.x, point.y, point.z, 1, false, false);
            placed.x += origin_x;
            placed.y += origin_y;
            // The planes keep a height of 0 for a pixel no face covers.
            ++placed.depth;
            return placed;
        },
        nullptr
    );
    const auto& at = mesh.position;
    copy_indices(
        to,
        {indices.data(), side, side, side},
        (at.x >> fixed_shift) - frame.view.camera_x - origin_x,
        ((at.z - at.y / 2) >> fixed_shift) - frame.view.camera_y - origin_y,
        colours
    );
}

void draw_line(const scene::LineDraw& line, const Picture& to) {
    const int32_t across = line.x1 - line.x0;
    const int32_t down = line.y1 - line.y0;
    const int32_t steps = std::max({std::abs(across), std::abs(down), 1});
    for (int32_t step = 0; step <= steps; ++step) {
        const int32_t x = line.x0 + across * step / steps;
        const int32_t y = line.y0 + down * step / steps;
        if (x >= 0 && y >= 0 && x < to.width && y < to.height)
            *drawing::pixel_at(to.pixels, to.pitch, x, y) = word_of(line.color);
    }
}

void draw_square(const scene::SquareDraw& square, const Picture& to) {
    for (int32_t y = square.top; y < square.bottom; ++y)
        std::fill_n(
            drawing::pixel_at(to.pixels, to.pitch, square.left, y),
            std::max(0, square.right - square.left),
            word_of(square.color)
        );
}

} // namespace

uint32_t word_of(const oa::present::ColourTables& colours, uint8_t index) noexcept {
    const auto* from = colours.palette.data() + std::size_t{index} * 4;
    return 0xff000000U | uint32_t{from[0]} << 16 | uint32_t{from[1]} << 8 | from[2];
}

void fixture_replay_frame(
    const scene::Frame& frame, const oa::present::GameRenderProfile& rules, Picture target
) {
    const auto unscaled = [&](int32_t pixels) {
        return static_cast<int32_t>(std::ceil(static_cast<float>(pixels) / frame.view.scale));
    };
    const int32_t width = unscaled(target.width);
    const int32_t height = unscaled(target.height);
    std::vector<uint32_t> words(
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0xff000000U
    );
    const Picture at_map_scale{words.data(), width * word_bytes, width, height};
    draw_ground(frame.view, rules, at_map_scale);
    for (const auto& draw : frame.draws) {
        if (draw.kind == scene::DrawKind::model)
            draw_model(frame, frame.meshes[draw.index], rules, at_map_scale);
        else if (draw.kind == scene::DrawKind::selection_line)
            draw_line(frame.lines[draw.index], at_map_scale);
        else if (draw.kind != scene::DrawKind::pixel_square)
            throw std::logic_error("The fixture plans no draw of this kind.");
    }
    for (int32_t y = 0; y < target.height; ++y) {
        const auto* from =
            words.data() + static_cast<std::ptrdiff_t>(
                               static_cast<int32_t>(static_cast<float>(y) / frame.view.scale)
                           ) * width;
        auto* to = drawing::pixel_at(target.pixels, target.pitch, 0, y);
        for (int32_t x = 0; x < target.width; ++x)
            to[x] = from[static_cast<int32_t>(static_cast<float>(x) / frame.view.scale)];
    }
    for (const auto& draw : frame.draws)
        if (draw.kind == scene::DrawKind::pixel_square)
            draw_square(frame.squares[draw.index], target);
}

} // namespace oa::fixture_game
