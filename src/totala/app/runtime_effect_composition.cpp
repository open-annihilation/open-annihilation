// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/runtime.hpp"
#include "bench_timers.hpp"
#include "renderer_effect_sources.hpp"
#include "renderer_effects.hpp"
#include "renderer_effects_mesh.hpp"
#include "renderer_water.hpp"
#include "renderer_water_effects.hpp"
#include "oa/present/world_renderer/world_fog.hpp"
#include "oa/sim/visibility_state.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>

namespace oa::app {
namespace {
constexpr float minimum_light_strength = 1.0F / renderer_effects::light_energy;
constexpr float minimum_glow_strength = 1.0F / renderer_effects::glow_energy;
constexpr float minimum_heat_strength = renderer_effects::minimum_heat;

/// Select a source's light independently from its heat distortion.
float light_intensity(
    const ui::engine_settings::EngineSettings& settings, renderer_effect_sources::Kind kind
) {
    switch (kind) {
    case renderer_effect_sources::Kind::weapon:
        return std::min(settings.weapon_lighting, 200U) / 100.0F;
    case renderer_effect_sources::Kind::nanolathe:
        return std::min(settings.nanolathe_lighting, 200U) / 100.0F;
    case renderer_effect_sources::Kind::wreck:
        return std::min(settings.wreck_glow, 200U) / 100.0F;
    }
    return 0;
}

/// The ground the view player is shown, by the fog's cells, and how far an
/// effect over it fades toward ground that is not.
class EffectSight {
  public:

    /// A cell's edge, in map pixels.
    static constexpr float cell = present::world_renderer::fog_cell_pixels;
    /// Bit (dz + 1) * 3 + dx + 1 holds whether the cell dx, dz from a
    /// point's own cell is in sight; bit 4 is the point's own cell.
    static constexpr uint16_t own_cell = 1U << 4;
    static constexpr uint16_t every_cell = 0x1ff;

    /// Reads the sight of a match.
    ///
    /// @param match the match
    /// @param player the view player
    /// @param line_of_sight the match keeps ground out of sight unseen
    /// @param mapping the match keeps ground never seen black
    /// @param shared_mapped the mapped bits of the players whose ground it is shown
    EffectSight(
        const sim::match_runtime::Match& match,
        uint8_t player,
        bool line_of_sight,
        bool mapping,
        uint16_t shared_mapped
    )
        : sight_(match.sight()), coverage_(match.player_coverage(player)),
          rules_{line_of_sight, mapping, shared_mapped},
          own_(static_cast<uint16_t>(1U << (player & 0x1fU))),
          bit_(static_cast<uint16_t>(own_ | shared_mapped)) {}

    /// @param column the cell's column
    /// @param row the cell's row
    /// @return which of the cell and its eight neighbours are in sight
    [[nodiscard]] uint16_t around(int column, int row) const {
        uint16_t in_sight = 0;
        for (int dz = -1; dz <= 1; ++dz)
            for (int dx = -1; dx <= 1; ++dx)
                if (visible(column + dx, row + dz))
                    in_sight |= static_cast<uint16_t>(1U << ((dz + 1) * 3 + dx + 1));
        return in_sight;
    }

    /// Fades toward unseen neighbours without adding light to their pixels.
    ///
    /// @param map_x the point, in map pixels
    /// @param map_y the point, in map pixels
    /// @param column its cell's column
    /// @param row its cell's row
    /// @param in_sight what around() gives for the cell
    /// @return the share of an effect shown there, from 0 through 1
    [[nodiscard]] static float
    share(float map_x, float map_y, int column, int row, uint16_t in_sight) {
        float attenuation = 1;
        for (int dz = -1; dz <= 1; ++dz)
            for (int dx = -1; dx <= 1; ++dx)
                if ((in_sight & (1U << ((dz + 1) * 3 + dx + 1))) == 0) {
                    const float distance_x = std::max(
                        {(column + dx) * cell - map_x, map_x - (column + dx + 1) * cell, 0.0F}
                    );
                    const float distance_y =
                        std::max({(row + dz) * cell - map_y, map_y - (row + dz + 1) * cell, 0.0F});
                    attenuation = std::min(
                        attenuation,
                        std::clamp(std::hypot(distance_x, distance_y) / (cell * 0.5F), 0.0F, 1.0F)
                    );
                }
        return attenuation;
    }

    /// @param column the cell's column
    /// @param row the cell's row
    /// @return whether the cell is in sight
    [[nodiscard]] bool visible(int column, int row) const {
        if (column < 0 || row < 0 || column >= sight_.width || row >= sight_.height)
            return false;
        const auto index = static_cast<std::size_t>(row) * sight_.width + column;
        if (rules_.mapping &&
            (index >= sight_.player_bits.size() || (sight_.player_bits[index] & bit_) == 0))
            return false;
        return present::scene::cell_shown_in_sight(
            index < coverage_.size() ? coverage_[index] : uint16_t{0},
            index < sight_.player_bits.size() ? sight_.player_bits[index] : uint16_t{0},
            own_,
            rules_
        );
    }

  private:

    const sim::visibility_state::PlayerSightGrid& sight_;
    std::span<const uint16_t> coverage_;
    present::scene::FogOptions rules_;
    /// The view player's mapped bit, and with it those of the players whose
    /// ground it is shown under allied vision.
    uint16_t own_{};
    uint16_t bit_{};
};
} // namespace

bool Runtime::match_effects_enabled() {
    return match_effects_in_view(false);
}

bool Runtime::match_effects_distort() {
    return match_effects_in_view(true);
}

bool Runtime::match_effects_in_view(bool distortion_only) {
    if (!match_)
        return false;
    const auto& settings = engine_settings();
    const auto place = drawn_view_place();
    const float zoom = match_zoom();
    for (const auto& source : match_effect_sources()) {
        const auto detail = renderer_effects::detail_strength(source.radius * zoom, zoom);
        const float light_scale = light_intensity(settings, source.kind);
        const float heat_scale = std::min(settings.heat_distortion, 200U) / 100.0F;
        const bool lights =
            std::clamp(source.intensity, 0.0F, 1.0F) * detail[0] * light_scale >=
                minimum_light_strength ||
            std::clamp(source.glow, 0.0F, 1.0F) * detail[0] * light_scale >= minimum_glow_strength;
        const bool distorts =
            std::clamp(source.heat, 0.0F, 1.0F) * detail[1] * heat_scale >= minimum_heat_strength;
        if (distorts || (lights && !distortion_only)) {
            float x = (source.x - static_cast<float>(place[0])) * zoom;
            float y = (source.z - source.height * 0.5F - static_cast<float>(place[1])) * zoom;
            if (live_renderer_active()) {
                const auto point = live_project_world(source.x, source.height, source.z);
                x = static_cast<float>(point.x - match_layout_.left);
                y = static_cast<float>(point.y - match_layout_.top);
            }
            // The camera's vertical projection stretches a world sphere by sqrt(1.25).
            constexpr float vertical_projection_scale = 1.11803399F;
            const float radius =
                source.radius * zoom * (live_renderer_active() ? vertical_projection_scale : 1.0F);
            if (x + radius >= 0 && y + radius >= 0 &&
                x - radius < match_layout_.battlefield_width() &&
                y - radius < match_layout_.battlefield_height())
                return true;
        }
    }
    return false;
}

void Runtime::compose_match_effects(renderer::Surface& surface, bool live) {
    compose_match_effect_pixels(
        surface.rgb, surface.width, surface.height, surface.width * 3, 3, 0, 0, 1, 1, live
    );
}

void Runtime::compose_match_effect_pixels(
    std::span<uint8_t> pixels,
    uint32_t width,
    uint32_t height,
    uint32_t pitch,
    uint32_t channels,
    float origin_x,
    float origin_y,
    float scale_x,
    float scale_y,
    bool live,
    float effect_row_offset
) {
    const auto projected = project_match_effects(
        width, height, origin_x, origin_y, scale_x, scale_y, live, effect_row_offset
    );
    compose_projected_match_effects(
        pixels,
        width,
        height,
        pitch,
        channels,
        origin_x,
        origin_y,
        scale_x,
        scale_y,
        live,
        projected
    );
}

renderer_effects::Settings Runtime::match_effect_settings() {
    return {true, true, engine_settings().heat_distortion != 0};
}

std::vector<renderer_effects::Source> Runtime::project_match_effects(
    uint32_t width,
    uint32_t height,
    float origin_x,
    float origin_y,
    float scale_x,
    float scale_y,
    bool live,
    float effect_row_offset
) {
    std::vector<renderer_effects::Source> projected;
    if (!match_ || !selected_tnt_ || !match_effects_enabled() || width == 0 || height == 0 ||
        width > 8192 || height > 8192 || !std::isfinite(scale_x) || !std::isfinite(scale_y) ||
        scale_x <= 0 || scale_y <= 0)
        return projected;
    const float zoom = match_zoom();
    if (!std::isfinite(zoom) || zoom <= 0)
        return projected;
    const auto place = drawn_view_place();
    const auto& settings = engine_settings();
    // Underwater shimmer's strength, which a lava sea leaves at none.
    const float shimmer = std::min(water_levels().shimmer, 2.0F);
    projected.reserve(match_effect_sources().size());
    float depth_scale = 1;
    if (live) {
        const float zero = live_project_depth(0, 0, 0);
        const float dx = live_project_depth(1, 0, 0) - zero;
        const float dy = live_project_depth(0, 1, 0) - zero;
        const float dz = live_project_depth(0, 0, 1) - zero;
        depth_scale = std::sqrt(dx * dx + dy * dy + dz * dz);
    }
    for (const auto& source : match_effect_sources()) {
        const auto detail = renderer_effects::detail_strength(source.radius * zoom, zoom);
        const float light_scale = light_intensity(settings, source.kind);
        const float heat_scale = std::min(settings.heat_distortion, 200U) / 100.0F;
        const float light = std::clamp(source.intensity, 0.0F, 1.0F) * detail[0] * light_scale;
        const float glow = std::clamp(source.glow, 0.0F, 1.0F) * detail[0] * light_scale;
        const auto water = renderer_water_effects::source(
            source.red,
            source.green,
            source.blue,
            source.x,
            source.z,
            float(selected_tnt_->sea_level) - source.height,
            match_->simulation().tick / 30.0,
            shimmer * std::clamp((zoom - 0.25F) / 0.25F, 0.0F, 1.0F)
        );
        const float heat = std::clamp(source.heat, 0.0F, 1.0F) * detail[1] * heat_scale * water[3];
        if (light < minimum_light_strength && glow < minimum_glow_strength &&
            heat < minimum_heat_strength)
            continue;
        float x = (source.x - static_cast<float>(place[0])) * zoom;
        float y = (source.z - source.height * 0.5F - static_cast<float>(place[1])) * zoom;
        float depth{};
        if (live) {
            const auto point = live_project_world(source.x, source.height, source.z);
            x = static_cast<float>(point.x - match_layout_.left);
            y = static_cast<float>(point.y - match_layout_.top);
            depth = live_project_depth(source.x, source.height, source.z);
        }
        const float radius = source.radius * zoom * std::max(scale_x, scale_y);
        const float radius_y = radius * (live ? depth_scale : 1.0F);
        x = (x - origin_x) * scale_x;
        y = (y - origin_y) * scale_y;
        if (x + radius < 0 || y + radius_y < 0 || x - radius >= width || y - radius_y >= height)
            continue;
        projected.push_back(
            {x,
             y,
             depth,
             radius,
             source.radius * depth_scale,
             water[0],
             water[1],
             water[2],
             light,
             glow,
             heat,
             source.x * 0.13F + source.z * 0.17F +
                 effect_row_offset * renderer_effects::heat_spatial_frequency,
             radius_y}
        );
    }
    return projected;
}

void Runtime::compose_projected_match_effects(
    std::span<uint8_t> pixels,
    uint32_t width,
    uint32_t height,
    uint32_t pitch,
    uint32_t channels,
    float origin_x,
    float origin_y,
    float scale_x,
    float scale_y,
    bool live,
    std::span<const renderer_effects::Source> projected
) {
    if (projected.empty() || !match_ || width == 0 || height == 0 || width > 8192 ||
        height > 8192 || !std::isfinite(scale_x) || !std::isfinite(scale_y) || scale_x <= 0 ||
        scale_y <= 0)
        return;
    const float zoom = match_zoom();
    const auto place = drawn_view_place();
    // Only pixels reached by an effect need visibility sampling, and only
    // the effects compose draws: the first max_sources of them.
    std::vector<uint32_t> row_left(height, width), row_right(height, 0);
    std::vector<std::array<uint32_t, 4>> regions;
    for (const auto& source :
         projected.first(std::min(projected.size(), renderer_effects::max_sources))) {
        constexpr float maximum_radius = 256;
        constexpr float heat_sample_margin = 4;
        const float radius = std::min(source.radius_pixels, maximum_radius) + heat_sample_margin;
        const float radius_y =
            std::min(source.radius_y_pixels, maximum_radius) + heat_sample_margin;
        if (!std::isfinite(source.screen_x) || !std::isfinite(source.screen_y) ||
            !std::isfinite(radius) || radius <= 0 || !std::isfinite(radius_y) || radius_y <= 0)
            continue;
        const auto left = static_cast<uint32_t>(
            std::clamp(std::floor(source.screen_x - radius), 0.0F, float(width))
        );
        const auto right = static_cast<uint32_t>(
            std::clamp(std::ceil(source.screen_x + radius + 1), 0.0F, float(width))
        );
        const auto top = static_cast<uint32_t>(
            std::clamp(std::floor(source.screen_y - radius_y), 0.0F, float(height))
        );
        const auto bottom = static_cast<uint32_t>(
            std::clamp(std::ceil(source.screen_y + radius_y + 1), 0.0F, float(height))
        );
        regions.push_back({left, top, right, bottom});
        for (auto y = top; y < bottom; ++y) {
            row_left[y] = std::min(row_left[y], left);
            row_right[y] = std::max(row_right[y], right);
        }
    }
    std::vector<uint8_t> visibility;
    std::vector<float> depths;
    if (live) {
        // renderer_effects::compose reads a light's pixels on the rows its
        // ellipse crosses, to a column beyond the ellipse's width on either
        // side, and heat moves a sample at most four columns along its row.
        // Each light asks for those columns of each row, and one more on
        // either side to spare, rather than its whole rectangle.
        std::vector<uint32_t> reach_left(height, width), reach_right(height, 0);
        std::vector<std::array<uint32_t, 3>> reaches;
        std::size_t reach_pixels = 0;
        std::size_t lights = 0;
        for (const auto& source :
             projected.first(std::min(projected.size(), renderer_effects::max_sources))) {
            const float radius = std::min(source.radius_pixels, renderer_effects::max_radius);
            const float radius_y =
                source.radius_y_pixels > 0
                    ? std::min(source.radius_y_pixels, renderer_effects::max_radius)
                    : radius;
            if (!std::isfinite(source.screen_x) || !std::isfinite(source.screen_y) ||
                !std::isfinite(radius) || radius <= 0 || !std::isfinite(radius_y) || radius_y <= 0)
                continue;
            ++lights;
            const auto top = static_cast<uint32_t>(
                std::clamp(std::floor(source.screen_y - radius_y), 0.0F, float(height))
            );
            const auto bottom = static_cast<uint32_t>(
                std::clamp(std::ceil(source.screen_y + radius_y) + 1, 0.0F, float(height))
            );
            for (auto y = top; y < bottom; ++y) {
                const float dy = (float(y) - source.screen_y) / radius_y;
                constexpr float row_spare = 1.0F / 1024;
                if (dy * dy >= 1 + row_spare)
                    continue;
                const float half_width = radius * std::sqrt(std::max(0.0F, 1 - dy * dy));
                constexpr float column_spare = 6;
                const auto left = static_cast<uint32_t>(std::clamp(
                    std::floor(source.screen_x - half_width) - column_spare, 0.0F, float(width)
                ));
                const auto right = static_cast<uint32_t>(std::clamp(
                    std::ceil(source.screen_x + half_width) + column_spare + 1, 0.0F, float(width)
                ));
                if (left >= right)
                    continue;
                reaches.push_back({y, left, right});
                reach_pixels += right - left;
                reach_left[y] = std::min(reach_left[y], left);
                reach_right[y] = std::max(reach_right[y], right);
            }
        }
        std::size_t span_pixels = 0;
        for (uint32_t y = 0; y < height; ++y)
            if (reach_right[y] > reach_left[y])
                span_pixels += reach_right[y] - reach_left[y];
        std::vector<uint8_t> requested_pixels;
        // A row interval can bridge distant lights. Keep the simple row path
        // when their reaches overlap or leave little unused space.
        constexpr std::size_t sparse_region_margin = 4;
        if (lights > 1 && span_pixels > reach_pixels + reach_pixels / sparse_region_margin) {
            requested_pixels.resize(static_cast<std::size_t>(width) * height);
            for (const auto& [y, left, right] : reaches) {
                const auto offset = static_cast<std::size_t>(y) * width;
                std::fill(
                    requested_pixels.begin() + offset + left,
                    requested_pixels.begin() + offset + right,
                    1
                );
            }
        }
        bench_timers::Span testing(bench_timers::Stage::effect_visibility);
        live_scene_visibility(visibility, depths, false, reach_left, reach_right, requested_pixels);
        testing.stop();
        if (visibility.size() != static_cast<std::size_t>(width) * height)
            return;
    } else {
        const EffectSight sight(
            *match_,
            match_view_player(),
            match_line_of_sight_on(),
            match_mapping_on(),
            allied_mapped_bits()
        );
        constexpr float cell = EffectSight::cell;
        constexpr uint16_t own_cell = EffectSight::own_cell;
        constexpr uint16_t every_cell = EffectSight::every_cell;
        visibility.resize(static_cast<std::size_t>(width) * height);
        // The compose reads only pixels inside the lights' rectangles. Each
        // pixel column's map position and cell are worked out once, and a
        // cell's sight and its eight neighbours' once along a row.
        uint32_t reach_left = width;
        uint32_t reach_right = 0;
        for (uint32_t y = 0; y < height; ++y)
            if (row_left[y] < row_right[y]) {
                reach_left = std::min(reach_left, row_left[y]);
                reach_right = std::max(reach_right, row_right[y]);
            }
        std::vector<float> map_xs;
        std::vector<int> columns;
        for (uint32_t x = reach_left; x < reach_right; ++x) {
            const float map_x =
                static_cast<float>(place[0]) + (origin_x + (x + 0.5F) / scale_x) / zoom;
            map_xs.push_back(map_x);
            columns.push_back(static_cast<int>(std::floor(map_x / cell)));
        }
        std::vector<std::array<uint32_t, 2>> spans;
        for (uint32_t y = 0; y < height; ++y) {
            if (row_left[y] >= row_right[y])
                continue;
            const float map_y =
                static_cast<float>(place[1]) + (origin_y + (y + 0.5F) / scale_y) / zoom;
            const int row = static_cast<int>(std::floor(map_y / cell));
            spans.clear();
            for (const auto& region : regions)
                if (region[1] <= y && y < region[3] && region[0] < region[2])
                    spans.push_back({region[0], region[2]});
            std::sort(spans.begin(), spans.end());
            bool sight_known = false;
            int sight_column = 0;
            uint16_t in_sight = 0;
            uint32_t filled = 0;
            for (const auto& span : spans) {
                for (uint32_t x = std::max(span[0], filled); x < span[1]; ++x) {
                    const int column = columns[x - reach_left];
                    if (!sight_known || column != sight_column) {
                        in_sight = sight.around(column, row);
                        sight_known = true;
                        sight_column = column;
                    }
                    if ((in_sight & own_cell) == 0)
                        continue;
                    uint8_t& pixel_visibility = visibility[static_cast<std::size_t>(y) * width + x];
                    if (in_sight == every_cell) {
                        pixel_visibility = 255;
                        continue;
                    }
                    const float attenuation =
                        EffectSight::share(map_xs[x - reach_left], map_y, column, row, in_sight);
                    pixel_visibility = static_cast<uint8_t>(attenuation * 255);
                }
                filled = std::max(filled, span[1]);
            }
        }
    }
    renderer_effects::compose(
        {pixels,
         static_cast<int>(width),
         static_cast<int>(height),
         static_cast<int>(pitch),
         static_cast<int>(channels),
         visibility,
         depths},
        projected,
        match_effect_settings(),
        static_cast<double>(match_->simulation().tick) / 30.0,
        draw_pool_.get()
    );
}

void Runtime::lay_out_card_effects(
    const full_effects::Place& place,
    float shift_x,
    float shift_y,
    float effect_row_offset,
    renderer_effects_mesh::Scratch& scratch,
    full_effects::CardMesh& mesh
) {
    mesh.clear();
    const float origin_x = place.origin_x + shift_x;
    const float origin_y = place.origin_y + shift_y;
    const auto projected = project_match_effects(
        static_cast<uint32_t>(place.area.w),
        static_cast<uint32_t>(place.area.h),
        origin_x,
        origin_y,
        place.scale_x,
        place.scale_y,
        false,
        effect_row_offset
    );
    if (projected.empty())
        return;
    const auto shown = drawn_view_place();
    const float zoom = match_zoom();

    // The ground a pixel of the area lies over.
    struct Ground {
        EffectSight sight;
        float left{};
        float top{};
        float across{}; ///< map pixels a pixel
        float down{};
    };

    const Ground ground{
        EffectSight(
            *match_,
            match_view_player(),
            match_line_of_sight_on(),
            match_mapping_on(),
            allied_mapped_bits()
        ),
        static_cast<float>(shown[0]) + origin_x / zoom,
        static_cast<float>(shown[1]) + origin_y / zoom,
        1 / (place.scale_x * zoom),
        1 / (place.scale_y * zoom)
    };
    const renderer_effects_mesh::Sight sight{
        &ground,
        [](const void* context, float left, float top, float right, float bottom) {
            const auto& at = *static_cast<const Ground*>(context);
            const auto cell_of = [](float map) {
                return static_cast<int>(std::floor(map / EffectSight::cell));
            };
            // Unseen ground dims what lies within half a cell of it.
            const int last_column = cell_of(at.left + right * at.across) + 1;
            const int last_row = cell_of(at.top + bottom * at.down) + 1;
            for (int row = cell_of(at.top + top * at.down) - 1; row <= last_row; ++row)
                for (int column = cell_of(at.left + left * at.across) - 1; column <= last_column;
                     ++column)
                    if (!at.sight.visible(column, row))
                        return false;
            return true;
        },
        [](const void* context, float x, float y) {
            const auto& at = *static_cast<const Ground*>(context);
            const float map_x = at.left + x * at.across;
            const float map_y = at.top + y * at.down;
            const int column = static_cast<int>(std::floor(map_x / EffectSight::cell));
            const int row = static_cast<int>(std::floor(map_y / EffectSight::cell));
            const uint16_t in_sight = at.sight.around(column, row);
            if ((in_sight & EffectSight::own_cell) == 0)
                return 0.0F;
            return in_sight == EffectSight::every_cell
                       ? 1.0F
                       : EffectSight::share(map_x, map_y, column, row, in_sight);
        }
    };
    // Four lines a cell follow the fade's shape.
    constexpr float line_pixels = EffectSight::cell / 4;
    renderer_effects_mesh::lay_out(
        projected,
        match_effect_settings(),
        static_cast<double>(match_->simulation().tick) / 30.0,
        {place.area.w,
         place.area.h,
         static_cast<float>(place.area.x),
         static_cast<float>(place.area.y),
         static_cast<float>(place.target_width),
         static_cast<float>(place.target_height),
         line_pixels / std::max(ground.across, ground.down),
         -ground.left / ground.across,
         -ground.top / ground.down},
        sight,
        scratch,
        mesh
    );
}

} // namespace oa::app
