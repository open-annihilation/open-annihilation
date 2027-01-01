// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only
#include "renderer_effects_mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace oa::app::renderer_effects_mesh {
namespace {

using renderer_effects::Source;

/// The least a sample moves that shows: under a step of a channel between
/// the two most different colours.
constexpr float least_moved = 1.0F / 256;
/// The nodes across the radius of the smallest heat, and the closest and
/// widest they stand, in pixels.
constexpr float nodes_a_radius = 8;
constexpr float closest_nodes = 2;
constexpr float widest_nodes = 16;
constexpr float channel_steps = 255;
constexpr std::size_t indices_a_quad = 6;

/// A source's reach over the part, as compose() bounds it.
struct Reach {
    float radius{};
    float radius_y{};
    bool over{}; ///< some of it lies over the part
};

Reach reach_of(const Source& source, const View& view) {
    Reach reach;
    if (!renderer_effects::valid_source(source))
        return reach;
    reach.radius = std::min(source.radius_pixels, renderer_effects::max_radius);
    reach.radius_y = source.radius_y_pixels > 0
                         ? std::min(source.radius_y_pixels, renderer_effects::max_radius)
                         : reach.radius;
    reach.over = source.screen_x + reach.radius >= 0 && source.screen_y + reach.radius_y >= 0 &&
                 source.screen_x - reach.radius < static_cast<float>(view.width) &&
                 source.screen_y - reach.radius_y < static_cast<float>(view.height);
    return reach;
}

/// A source's strength held to what compose() draws.
float strength(float value) {
    return std::clamp(value, 0.0F, 2.0F);
}

bool seen_whole(const Sight& sight, const Source& source, const Reach& reach) {
    return sight.open == nullptr || sight.open(
                                        sight.context,
                                        source.screen_x - reach.radius,
                                        source.screen_y - reach.radius_y,
                                        source.screen_x + reach.radius + 1,
                                        source.screen_y + reach.radius_y + 1
                                    );
}

/// Adds the two triangles of a quad whose corners were added last, in the
/// order top left, top right, bottom left, bottom right.
void add_quad(std::vector<int>& indices, int top_left, int top_right, int low_left, int low_right) {
    const std::array<int, indices_a_quad> quad{
        top_left, top_right, low_right, top_left, low_right, low_left
    };
    indices.insert(indices.end(), quad.begin(), quad.end());
}

/// Sums every heated source's ripple at the nodes, then draws each row
/// between the nodes it moves.
void lay_out_heat(
    std::span<const Source> sources,
    double simulation_seconds,
    const View& view,
    const Sight& sight,
    Scratch& scratch,
    full_effects::CardMesh& mesh
) {
    float least_radius = renderer_effects::max_radius;
    int top = view.height;
    int bottom = 0;
    for (const auto& source : sources) {
        const Reach reach = reach_of(source, view);
        if (!reach.over || source.heat < renderer_effects::minimum_heat)
            continue;
        least_radius = std::min(least_radius, reach.radius);
        top = std::min(top, std::max(0, int(source.screen_y - reach.radius_y)));
        bottom = std::max(bottom, std::min(view.height, int(source.screen_y + reach.radius_y) + 1));
    }
    if (top >= bottom)
        return;
    const float pitch =
        std::clamp(std::floor(least_radius / nodes_a_radius), closest_nodes, widest_nodes);
    const auto nodes = static_cast<uint32_t>(std::ceil(float(view.width) / pitch)) + 1;
    const auto rows = static_cast<uint32_t>(bottom - top);
    scratch.moves.assign(std::size_t{nodes} * rows, 0.0F);
    scratch.first.assign(rows, nodes);
    scratch.last.assign(rows, 0);
    const float time = float(std::fmod(simulation_seconds, renderer_effects::animation_period));
    for (const auto& source : sources) {
        const Reach reach = reach_of(source, view);
        if (!reach.over || source.heat < renderer_effects::minimum_heat)
            continue;
        const bool open = seen_whole(sight, source, reach);
        const int first_row = std::max(top, int(std::ceil(source.screen_y - reach.radius_y)));
        const int last_row = std::min(bottom - 1, int(source.screen_y + reach.radius_y));
        for (int y = first_row; y <= last_row; ++y) {
            const float dy = (float(y) - source.screen_y) / reach.radius_y;
            if (dy * dy >= 1)
                continue;
            const float move = std::sin(
                                   float(y) * renderer_effects::heat_spatial_frequency -
                                   time * renderer_effects::heat_temporal_frequency + source.phase
                               ) *
                               renderer_effects::max_displacement * strength(source.heat);
            // A node stands at the edge of a pixel, half a pixel before the
            // centre compose() measures that pixel's distance from.
            const float centre = source.screen_x + 0.5F;
            const float half_width = reach.radius * std::sqrt(1 - dy * dy);
            const auto first =
                static_cast<uint32_t>(std::max(0.0F, std::ceil((centre - half_width) / pitch)));
            const auto last = static_cast<uint32_t>(
                std::clamp(std::floor((centre + half_width) / pitch) + 1, 0.0F, float(nodes))
            );
            if (first >= last)
                continue;
            const auto row = static_cast<std::size_t>(y - top);
            float* const moves = scratch.moves.data() + row * nodes;
            for (uint32_t node = first; node < last; ++node) {
                const float x = float(node) * pitch;
                const float dx = (x - centre) / reach.radius;
                const float falloff = std::max(0.0F, 1 - dx * dx - dy * dy);
                const float share = open ? 1 : sight.share(sight.context, x, float(y) + 0.5F);
                moves[node] += move * falloff * falloff * share;
            }
            scratch.first[row] = std::min(scratch.first[row], first);
            scratch.last[row] = std::max(scratch.last[row], last);
        }
    }
    const SDL_FColor whole{1, 1, 1, 1};
    for (uint32_t row = 0; row < rows; ++row) {
        if (scratch.first[row] >= scratch.last[row])
            continue;
        const float* const moves = scratch.moves.data() + std::size_t{row} * nodes;
        const float y0 = view.top + float(top + int(row));
        const float v0 = y0 / view.target_height;
        const float v1 = (y0 + 1) / view.target_height;
        // The cells from before the row's first node moved to after its last.
        const uint32_t begin = scratch.first[row] > 0 ? scratch.first[row] - 1 : 0;
        const uint32_t end = std::min(scratch.last[row], nodes - 1);
        bool joined = false;
        const auto add_node = [&](uint32_t node) {
            const float x = std::min(float(node) * pitch, float(view.width));
            const float move = std::clamp(moves[node], -most_moved, most_moved);
            // No sample is taken from past the battlefield's own edges.
            const float u = (view.left + std::clamp(x + move, 0.5F, float(view.width) - 0.5F)) /
                            view.target_width;
            mesh.heat.push_back({{view.left + x, y0}, whole, {u, v0}});
            mesh.heat.push_back({{view.left + x, y0 + 1}, whole, {u, v1}});
        };
        for (uint32_t cell = begin; cell < end; ++cell) {
            if (std::abs(moves[cell]) < least_moved && std::abs(moves[cell + 1]) < least_moved) {
                joined = false;
                continue;
            }
            if (!joined)
                add_node(cell);
            add_node(cell + 1);
            joined = true;
            const int corner = int(mesh.heat.size()) - 4;
            add_quad(mesh.heat_indices, corner, corner + 2, corner + 1, corner + 3);
        }
    }
}

/// Draws the falloff picture over an ellipse about a source, whole where the
/// ground under it is seen, else cut along the sight's lines and dimmed.
void add_light(
    const Source& source,
    float radius,
    float radius_y,
    float energy,
    bool open,
    const View& view,
    const Sight& sight,
    full_effects::CardMesh& mesh
) {
    const float centre_x = source.screen_x + 0.5F;
    const float centre_y = source.screen_y + 0.5F;
    const float left = centre_x - radius;
    const float top = centre_y - radius_y;
    const float right = centre_x + radius;
    const float bottom = centre_y + radius_y;
    const auto corner = [&](float x, float y, float level) {
        const float share = open ? 1 : sight.share(sight.context, x, y);
        const auto colour = [&](float channel) {
            return std::clamp(channel, 0.0F, 1.0F) * level * share;
        };
        mesh.lights.push_back(
            {{view.left + x, view.top + y},
             {colour(source.red), colour(source.green), colour(source.blue), 1},
             {(x - left) / (2 * radius), (y - top) / (2 * radius_y)}}
        );
    };
    // A renderer may hold a vertex's colour to 1: brighter light is drawn
    // over itself.
    for (float rest = energy / channel_steps; rest > 0; rest -= 1) {
        const float level = std::min(rest, 1.0F);
        if (open || view.grid_pixels <= 0) {
            const int first = int(mesh.lights.size());
            corner(left, top, level);
            corner(right, top, level);
            corner(left, bottom, level);
            corner(right, bottom, level);
            add_quad(mesh.light_indices, first, first + 1, first + 2, first + 3);
            continue;
        }
        const float shown_left = std::max(left, 0.0F);
        const float shown_top = std::max(top, 0.0F);
        const float shown_right = std::min(right, float(view.width));
        const float shown_bottom = std::min(bottom, float(view.height));
        // The next of the sight's lines past a point, by the line's number: a
        // point on a line may round to before it, and must not find it again.
        const auto line_from = [&](float at, float through) {
            return std::floor((at - through) / view.grid_pixels);
        };
        const auto line_after = [&](float at, float through, float& line) {
            float place = at;
            while (place <= at)
                place = ++line * view.grid_pixels + through;
            return place;
        };
        int above = -1;
        float line_y = line_from(shown_top, view.grid_y);
        for (float y = shown_top; y <= shown_bottom;) {
            const int row = int(mesh.lights.size());
            int across = 0;
            float line_x = line_from(shown_left, view.grid_x);
            for (float x = shown_left; x <= shown_right; ++across) {
                corner(x, y, level);
                if (above >= 0 && across > 0)
                    add_quad(
                        mesh.light_indices,
                        above + across - 1,
                        above + across,
                        row + across - 1,
                        row + across
                    );
                if (x >= shown_right)
                    break;
                x = std::min(line_after(x, view.grid_x, line_x), shown_right);
            }
            above = row;
            if (y >= shown_bottom)
                break;
            y = std::min(line_after(y, view.grid_y, line_y), shown_bottom);
        }
    }
}

} // namespace

void lay_out(
    std::span<const Source> sources,
    renderer_effects::Settings settings,
    double simulation_seconds,
    const View& view,
    const Sight& sight,
    Scratch& scratch,
    full_effects::CardMesh& mesh
) {
    mesh.clear();
    if (view.width <= 0 || view.height <= 0 || view.target_width <= 0 || view.target_height <= 0 ||
        !std::isfinite(simulation_seconds))
        return;
    sources = sources.first(std::min(sources.size(), renderer_effects::max_sources));
    if (settings.heat_sizzle)
        lay_out_heat(sources, simulation_seconds, view, sight, scratch, mesh);
    for (const auto& source : sources) {
        const Reach reach = reach_of(source, view);
        if (!reach.over)
            continue;
        const float light = settings.coloured_lighting ? strength(source.light) : 0;
        const float glow = settings.wreck_glow ? strength(source.glow) : 0;
        if (light <= 0 && glow <= 0)
            continue;
        const bool open = seen_whole(sight, source, reach);
        add_light(
            source,
            reach.radius,
            reach.radius_y,
            light * renderer_effects::light_energy,
            open,
            view,
            sight,
            mesh
        );
        add_light(
            source,
            reach.radius * renderer_effects::glow_radius_fraction,
            reach.radius_y * renderer_effects::glow_radius_fraction,
            glow * renderer_effects::glow_energy,
            open,
            view,
            sight,
            mesh
        );
    }
}

} // namespace oa::app::renderer_effects_mesh
