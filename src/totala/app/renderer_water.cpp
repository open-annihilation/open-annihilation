// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only
#include "renderer_water.hpp"
#include "oa/present/card_scene/renderer_water_appearance.hpp"
#include <numbers>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <numeric>

namespace oa::app::renderer_water {
namespace {
/// Gives 0 below `from`, 1 above `to` and a smooth rise between.
float smooth_step(float from, float to, float value) {
    const float share = std::clamp((value - from) / (to - from), 0.0F, 1.0F);
    return share * share * (3 - 2 * share);
}

/// Gives a colour's CIE L*a*b* coordinates, from its sRGB bytes under the
/// D65 white: lightness from 0 to 100, then the red to green and yellow to
/// blue axes.
std::array<float, 3> lab_of(uint8_t red, uint8_t green, uint8_t blue) {
    const auto linear = [](uint8_t byte) {
        const float value = float(byte) / 255.0F;
        return value <= 0.04045F ? value / 12.92F : std::pow((value + 0.055F) / 1.055F, 2.4F);
    };
    const float r = linear(red), g = linear(green), b = linear(blue);
    const float x = (0.4124F * r + 0.3576F * g + 0.1805F * b) / 0.95047F;
    const float y = 0.2126F * r + 0.7152F * g + 0.0722F * b;
    const float z = (0.0193F * r + 0.1192F * g + 0.9505F * b) / 1.08883F;
    const auto f = [](float t) {
        return t > 0.008856F ? std::cbrt(t) : 7.787F * t + 16.0F / 116.0F;
    };
    const float fx = f(x), fy = f(y), fz = f(z);
    return {116 * fy - 16, 500 * (fx - fy), 200 * (fy - fz)};
}

/// Gives the shares of a sample's commonest colours: from the commonest
/// down, until they cover water_sample_cover of it or a colour makes up
/// less than water_sample_least of it; zero for every other colour.
std::array<float, 256> sample_core(const std::array<uint64_t, 256>& counts) {
    std::array<float, 256> shares{};
    const uint64_t total = std::accumulate(counts.begin(), counts.end(), uint64_t{0});
    if (total == 0)
        return shares;
    std::array<uint16_t, 256> order{};
    std::iota(order.begin(), order.end(), uint16_t{0});
    std::stable_sort(order.begin(), order.end(), [&](uint16_t a, uint16_t b) {
        return counts[a] > counts[b];
    });
    uint64_t covered = 0;
    for (const uint16_t index : order) {
        if (double(covered) >= double(water_sample_cover) * double(total) ||
            double(counts[index]) < double(water_sample_least) * double(total))
            break;
        shares[index] = float(double(counts[index]) / double(total));
        covered += counts[index];
    }
    return shares;
}

/// Gives the depth of a waterline that the coastal waves' foam takes as its
/// shore: the depth itself up to shore_full_depth, less and less of it to
/// none at shore_none_depth, and none above the sea.
float shore_value(float depth) {
    return depth > 0 ? depth * (1 - smooth_step(shore_full_depth, shore_none_depth, depth)) : 0;
}

/// Numbers the caches' samples, so that no two share one.
std::atomic<uint64_t> next_sample_number{0};
} // namespace

void WindState::reset(const formats::tnt::Map& map) noexcept {
    // Hash at most 1024 heights, keeping map-load work bounded even on huge maps.
    constexpr std::size_t maximum_samples = 1024;
    constexpr uint32_t hash_prime = 16777619U;
    uint32_t hash = 2166136261U;
    const auto append = [&](uint32_t word) {
        for (unsigned byte = 0; byte < 4; ++byte) {
            hash ^= (word >> (byte * 8)) & 255U;
            hash *= hash_prime;
        }
    };
    append(map.attribute_width);
    append(map.attribute_height);
    append(map.sea_level);
    const auto stride =
        std::max<std::size_t>(1, (map.attributes.size() + maximum_samples - 1) / maximum_samples);
    for (std::size_t index = 0; index < map.attributes.size(); index += stride)
        append(map.attributes[index].height);
    constexpr uint32_t direction_steps = 65536;
    const float angle =
        float(hash % direction_steps) * (2 * std::numbers::pi_v<float> / float(direction_steps));
    value = {std::cos(angle), std::sin(angle), .55F, 0, 0};
}

void WindState::advance(uint32_t now) noexcept {
    constexpr double ticks_per_second = 30;
    constexpr double maximum_pixels_per_second = 24;
    const double travel =
        double(now) * maximum_pixels_per_second * value.strength / ticks_per_second;
    value.drift_x = float(travel * value.x);
    value.drift_z = float(travel * value.z);
}

Levels shown_levels(const Sea& sea, const Levels& chosen) noexcept {
    return sea.lava ? Levels{} : chosen;
}

bool stirred_by_shots(const Sea& sea) noexcept {
    return !sea.lava && !sea.swallows_shots;
}

std::array<float, 3> foam_tint(const std::array<float, 3>& ground) noexcept {
    using namespace renderer_water_appearance;
    // Lightness as the eye weighs the three colours.
    const float lightness =
        std::clamp(0.2126F * ground[0] + 0.7152F * ground[1] + 0.0722F * ground[2], 0.0F, 1.0F);
    const float foam = lightness + (1 - lightness) * foam_lift;
    std::array<float, 3> colour{};
    for (std::size_t channel = 0; channel < colour.size(); ++channel)
        colour[channel] =
            std::clamp(foam + (ground[channel] - lightness) * foam_chroma, 0.0F, 1.0F);
    return colour;
}

float surface_strength(
    Kind kind, float height, float sea, bool water_weapon, bool crossed_surface
) noexcept {
    if (!std::isfinite(height) || !std::isfinite(sea))
        return 0;
    if (kind == Kind::water_impact && crossed_surface && height < sea)
        return 1;
    if (water_weapon)
        return 0;
    constexpr float maximum_deck_height = 64;
    constexpr float surface_tolerance = 4;
    if (kind == Kind::firing || kind == Kind::hit)
        return height >= sea && height <= sea + maximum_deck_height
                   ? (kind == Kind::firing ? .45F : 1.0F)
                   : 0;
    return std::abs(height - sea) <= surface_tolerance ? 1.0F : 0;
}

void History::advance(uint32_t now) noexcept {
    if (seen && now < tick)
        count = 0;
    tick = now;
    seen = true;
    std::size_t retained = 0;
    for (std::size_t i = 0; i < count; ++i)
        if (entries[i].birth <= now && now - entries[i].birth < lifetime_ticks)
            entries[retained++] = entries[i];
    count = retained;
}

void History::add(Disturbance event, bool visible) noexcept {
    if (!visible || !seen || event.birth > tick || tick - event.birth >= lifetime_ticks ||
        !std::isfinite(event.x) || !std::isfinite(event.z) || !std::isfinite(event.strength) ||
        event.strength <= 0)
        return;
    event.strength = std::min(event.strength, 1.0F);
    for (std::size_t i = count; i > 0; --i) {
        auto& prior = entries[i - 1];
        const float dx = prior.x - event.x, dz = prior.z - event.z;
        if (prior.kind == event.kind && event.birth >= prior.birth &&
            event.birth - prior.birth <= 3 && dx * dx + dz * dz <= 144) {
            prior.strength = std::min(1.0F, prior.strength + event.strength * .25F);
            return;
        }
    }
    if (count == capacity) {
        std::move(entries.begin() + 1, entries.end(), entries.begin());
        --count;
    }
    entries[count++] = event;
}

std::span<const Disturbance> History::active() const noexcept {
    return {entries.data(), count};
}

void SurfaceCache::reset(const formats::tnt::Map& map, std::span<const uint8_t> palette) {
    sample_number_ = ++next_sample_number;
    reset_foam(map, palette);
    reset_water_art(map, palette);
    constexpr uint32_t maximum_edge = 256;
    constexpr float cell = 16;
    stride_ = std::max(
        1U, (std::max(map.attribute_width, map.attribute_height) + maximum_edge - 1) / maximum_edge
    );
    width_ = (map.attribute_width + stride_ - 1) / stride_;
    height_ = (map.attribute_height + stride_ - 1) / stride_;
    world_width_ = map.attribute_width * cell;
    world_height_ = map.attribute_height * cell;
    fetch_.assign(std::size_t(width_) * height_, 0);
    std::vector<uint8_t> wet(fetch_.size());
    for (uint32_t z = 0; z < height_; ++z)
        for (uint32_t x = 0; x < width_; ++x) {
            const auto mx = std::min(map.attribute_width - 1, x * stride_ + stride_ / 2);
            const auto mz = std::min(map.attribute_height - 1, z * stride_ + stride_ / 2);
            const auto index = std::size_t(mz) * map.attribute_width + mx;
            wet[std::size_t(z) * width_ + x] =
                index < map.attributes.size() && map.attributes[index].height < map.sea_level;
        }
    std::vector<std::size_t> body;
    body.reserve(fetch_.size());
    for (std::size_t start = 0; start < wet.size(); ++start) {
        if (wet[start] != 1)
            continue;
        body.clear();
        body.push_back(start);
        wet[start] = 2;
        for (std::size_t n = 0; n < body.size(); ++n) {
            const auto index = body[n];
            const auto x = index % width_, z = index / width_;
            const auto visit = [&](std::size_t next) {
                if (wet[next] == 1) {
                    wet[next] = 2;
                    body.push_back(next);
                }
            };
            if (x > 0)
                visit(index - 1);
            if (x + 1 < width_)
                visit(index + 1);
            if (z > 0)
                visit(index - width_);
            if (z + 1 < height_)
                visit(index + width_);
        }
        const float body_factor =
            std::clamp(std::sqrt(float(body.size())) * float(stride_) / 32.0F, .08F, 1.0F);
        for (const auto index : body) {
            const int x = int(index % width_), z = int(index / width_);
            int open = 0;
            constexpr int reach = 8;
            for (const auto direction : {std::array<int, 2>{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
                for (int step = 1; step <= reach; ++step) {
                    const int sx = x + direction[0] * step, sz = z + direction[1] * step;
                    if (sx < 0 || sz < 0 || sx >= int(width_) || sz >= int(height_) ||
                        wet[std::size_t(sz) * width_ + sx] == 0)
                        break;
                    ++open;
                }
            fetch_[index] = body_factor * (.2F + .8F * float(open) / float(4 * reach));
        }
    }
}

float SurfaceCache::fetch(float x, float z) const noexcept {
    if (!std::isfinite(x) || !std::isfinite(z) || x < 0 || z < 0 || x >= world_width_ ||
        z >= world_height_)
        return 0;
    const auto index =
        std::size_t(z / (16.0F * stride_)) * width_ + std::size_t(x / (16.0F * stride_));
    return index < fetch_.size() ? fetch_[index] : 0;
}

float SurfaceCache::smooth_fetch(float x, float z) const noexcept {
    if (!std::isfinite(x) || !std::isfinite(z) || x < 0 || z < 0 || x >= world_width_ ||
        z >= world_height_ || width_ == 0 || height_ == 0 ||
        fetch_.size() < std::size_t(width_) * height_)
        return 0;
    const float edge = 16.0F * float(stride_);
    const float across = x / edge - 0.5F, down = z / edge - 0.5F;
    const int column = int(std::floor(across)), row = int(std::floor(down));
    const float tx = across - float(column), tz = down - float(row);
    const auto at = [&](int c, int r) {
        c = std::clamp(c, 0, int(width_) - 1);
        r = std::clamp(r, 0, int(height_) - 1);
        return fetch_[std::size_t(r) * width_ + std::size_t(c)];
    };
    const float upper = at(column, row) + (at(column + 1, row) - at(column, row)) * tx;
    const float lower = at(column, row + 1) + (at(column + 1, row + 1) - at(column, row + 1)) * tx;
    return upper + (lower - upper) * tz;
}

void SurfaceCache::reset_foam(const formats::tnt::Map& map, std::span<const uint8_t> palette) {
    namespace tnt_layout = formats::tnt::layout;
    foam_.clear();
    foam_width_ = foam_height_ = 0;
    constexpr std::size_t palette_bytes = 256 * 3;
    const auto tile_edge = uint32_t(tnt_layout::tile_edge_pixels);
    if (palette.size() < palette_bytes || map.tile_width == 0 || map.tile_height == 0 ||
        map.tile_indices.size() < std::size_t(map.tile_width) * map.tile_height)
        return;
    // Cells of 16 picture pixels, or of a multiple of 16 that keeps the
    // grid at most 512 cells a side; each averages 4 by 4 of its pixels.
    constexpr uint32_t maximum_edge = 512;
    constexpr uint32_t samples = 4;
    const uint32_t picture_width = map.tile_width * tile_edge;
    const uint32_t picture_height = map.tile_height * tile_edge;
    const uint32_t cells_across = map.tile_width * tnt_layout::attribute_cells_per_tile_edge;
    const uint32_t cells_down = map.tile_height * tnt_layout::attribute_cells_per_tile_edge;
    const uint32_t stride =
        std::max(1U, (std::max(cells_across, cells_down) + maximum_edge - 1) / maximum_edge);
    const uint32_t span = 16 * stride;
    const uint32_t width = (cells_across + stride - 1) / stride;
    const uint32_t height = (cells_down + stride - 1) / stride;
    const std::array<float, 3> plain{
        renderer_water_appearance::foam_red,
        renderer_water_appearance::foam_green,
        renderer_water_appearance::foam_blue
    };
    std::vector<std::array<float, 3>> ground(std::size_t(width) * height, plain);
    for (uint32_t row = 0; row < height; ++row)
        for (uint32_t column = 0; column < width; ++column) {
            std::array<float, 3> sum{};
            uint32_t count = 0;
            for (uint32_t down = 0; down < samples; ++down)
                for (uint32_t along = 0; along < samples; ++along) {
                    const uint32_t x = column * span + (2 * along + 1) * span / (2 * samples);
                    const uint32_t y = row * span + (2 * down + 1) * span / (2 * samples);
                    if (x >= picture_width || y >= picture_height)
                        continue;
                    const auto tile =
                        map.tile_indices
                            [std::size_t(y / tile_edge) * map.tile_width + x / tile_edge];
                    const auto pixel = std::size_t(tile) * tnt_layout::tile_bytes +
                                       std::size_t(y % tile_edge) * tile_edge + x % tile_edge;
                    if (pixel >= map.tile_palette_indices.size())
                        continue;
                    const auto entry = std::size_t(map.tile_palette_indices[pixel]) * 3;
                    for (std::size_t channel = 0; channel < sum.size(); ++channel)
                        sum[channel] += palette[entry + channel];
                    ++count;
                }
            if (count != 0)
                for (std::size_t channel = 0; channel < sum.size(); ++channel)
                    ground[std::size_t(row) * width + column][channel] =
                        sum[channel] / (255.0F * float(count));
        }
    // Each cell's foam from the ground of the three by three cells around
    // it, so that the foam takes the shore's colour rather than one cell's.
    foam_.resize(ground.size());
    for (uint32_t row = 0; row < height; ++row)
        for (uint32_t column = 0; column < width; ++column) {
            std::array<float, 3> sum{};
            float count = 0;
            for (int dr = -1; dr <= 1; ++dr)
                for (int dc = -1; dc <= 1; ++dc) {
                    const int r = int(row) + dr, c = int(column) + dc;
                    if (r < 0 || c < 0 || r >= int(height) || c >= int(width))
                        continue;
                    const auto& colour = ground[std::size_t(r) * width + std::size_t(c)];
                    for (std::size_t channel = 0; channel < sum.size(); ++channel)
                        sum[channel] += colour[channel];
                    ++count;
                }
            for (auto& channel : sum)
                channel /= count;
            const auto foam = foam_tint(sum);
            auto& cell = foam_[std::size_t(row) * width + column];
            for (std::size_t channel = 0; channel < cell.size(); ++channel)
                cell[channel] = uint8_t(std::lround(foam[channel] * 255.0F));
        }
    foam_width_ = width;
    foam_height_ = height;
    foam_cell_ = float(span);
}

void SurfaceCache::reset_water_art(const formats::tnt::Map& map, std::span<const uint8_t> palette) {
    namespace tnt_layout = formats::tnt::layout;
    art_share_.clear();
    art_shore_.clear();
    art_width_ = art_height_ = 0;
    art_cell_ = float(tnt_layout::attribute_cell_pixels);
    water_colours_.fill(false);
    constexpr std::size_t palette_bytes = 256 * 3;
    constexpr uint32_t quadrants = 4;
    const auto tile_edge = uint32_t(tnt_layout::tile_edge_pixels);
    const auto cell_pixels = uint32_t(tnt_layout::attribute_cell_pixels);
    const uint32_t cells_across = map.tile_width * tnt_layout::attribute_cells_per_tile_edge;
    const uint32_t cells_down = map.tile_height * tnt_layout::attribute_cells_per_tile_edge;
    const auto heights_across = int32_t(map.attribute_width);
    const auto heights_down = int32_t(map.attribute_height);
    const auto tiles = uint32_t(
        std::min<std::size_t>(
            map.tile_count, map.tile_palette_indices.size() / tnt_layout::tile_bytes
        )
    );
    if (palette.size() < palette_bytes || map.sea_level == 0 || cells_across == 0 ||
        cells_down == 0 || heights_across <= 0 || heights_down <= 0 || tiles == 0 ||
        map.tile_indices.size() < std::size_t(map.tile_width) * map.tile_height ||
        map.attributes.size() < std::size_t(heights_across) * std::size_t(heights_down))
        return;
    const uint32_t stride = std::max(
        1U,
        (std::max(cells_across, cells_down) + water_art_maximum_edge - 1) / water_art_maximum_edge
    );
    const uint32_t width = (cells_across + stride - 1) / stride;
    const uint32_t height = (cells_down + stride - 1) / stride;
    const std::size_t cells = std::size_t(width) * height;
    // The depth of the ground at a height cell, clamped to the map.
    const auto ground_depth = [&](int32_t column, int32_t row) {
        column = std::clamp(column, 0, heights_across - 1);
        row = std::clamp(row, 0, heights_down - 1);
        return int32_t(map.sea_level) -
               int32_t(map.attributes
                           [std::size_t(row) * std::size_t(heights_across) + std::size_t(column)]
                               .height);
    };
    // Each cell's picture cell, the water plane's depth under it (the
    // picture's row y shows the water plane at y + sea / 2), the least and
    // the most depth of the three by three height cells about that, and its
    // tile's quarter: its tile times four plus its quarter, or none.
    std::vector<int16_t> depth(cells), least(cells), most(cells);
    std::vector<int32_t> quarter(cells, -1);
    for (uint32_t row = 0; row < height; ++row)
        for (uint32_t column = 0; column < width; ++column) {
            const std::size_t cell = std::size_t(row) * width + column;
            const uint32_t picture_column =
                std::min(cells_across - 1, column * stride + stride / 2);
            const uint32_t picture_row = std::min(cells_down - 1, row * stride + stride / 2);
            const auto height_row = int32_t(
                std::floor(
                    (float(picture_row * cell_pixels + cell_pixels / 2) +
                     float(map.sea_level) * 0.5F) /
                    float(cell_pixels)
                )
            );
            const auto height_column = int32_t(picture_column);
            depth[cell] = int16_t(ground_depth(height_column, height_row));
            int32_t low = depth[cell], high = depth[cell];
            for (int32_t dr = -1; dr <= 1; ++dr)
                for (int32_t dc = -1; dc <= 1; ++dc) {
                    const int32_t near = ground_depth(height_column + dc, height_row + dr);
                    low = std::min(low, near);
                    high = std::max(high, near);
                }
            least[cell] = int16_t(low);
            most[cell] = int16_t(high);
            const uint16_t tile =
                map.tile_indices
                    [std::size_t(picture_row / 2) * map.tile_width + picture_column / 2];
            if (tile < tiles)
                quarter[cell] =
                    int32_t(tile * quadrants + (picture_row % 2) * 2 + picture_column % 2);
        }
    // The deepest water: cells whose three by three height cells all lie at
    // least as deep as the shallowest of the deepest water_sample_share of
    // the submerged cells. Dry land: cells whose height cells all stand
    // above the sea.
    std::vector<int16_t> submerged;
    submerged.reserve(cells);
    for (const int16_t value : least)
        if (value > 0)
            submerged.push_back(value);
    if (submerged.empty())
        return;
    const auto nth = submerged.begin() +
                     std::ptrdiff_t(
                         std::min<std::size_t>(
                             submerged.size() - 1,
                             std::size_t(double(submerged.size()) * double(1 - water_sample_share))
                         )
                     );
    std::nth_element(submerged.begin(), nth, submerged.end());
    const int16_t deep_enough = *nth;
    std::vector<uint32_t> deep_quarters(std::size_t(tiles) * quadrants);
    std::vector<uint32_t> dry_quarters(std::size_t(tiles) * quadrants);
    for (std::size_t cell = 0; cell < cells; ++cell) {
        if (quarter[cell] < 0)
            continue;
        if (least[cell] >= deep_enough)
            ++deep_quarters[std::size_t(quarter[cell])];
        else if (most[cell] < 0)
            ++dry_quarters[std::size_t(quarter[cell])];
    }
    // A quarter tile's texels, row by row.
    const auto each_texel = [&](std::size_t key, auto&& visit) {
        const std::size_t tile = key / quadrants, part = key % quadrants;
        const std::size_t first = tile * tnt_layout::tile_bytes +
                                  (part / 2) * cell_pixels * tile_edge + (part % 2) * cell_pixels;
        for (uint32_t down = 0; down < cell_pixels; ++down)
            for (uint32_t along = 0; along < cell_pixels; ++along)
                visit(map.tile_palette_indices[first + down * tile_edge + along]);
    };
    std::array<uint64_t, 256> water_counts{}, land_counts{};
    for (std::size_t key = 0; key < deep_quarters.size(); ++key) {
        if (deep_quarters[key] != 0)
            each_texel(key, [&](uint8_t index) { water_counts[index] += deep_quarters[key]; });
        if (dry_quarters[key] != 0)
            each_texel(key, [&](uint8_t index) { land_counts[index] += dry_quarters[key]; });
    }
    const auto water_core = sample_core(water_counts);
    const auto land_core = sample_core(land_counts);
    const bool water_known =
        std::any_of(water_core.begin(), water_core.end(), [](float s) { return s > 0; });
    if (!water_known)
        return;
    const bool land_known =
        std::any_of(land_core.begin(), land_core.end(), [](float s) { return s > 0; });
    std::array<std::array<float, 3>, 256> lab{};
    for (std::size_t index = 0; index < lab.size(); ++index)
        lab[index] = lab_of(palette[index * 3], palette[index * 3 + 1], palette[index * 3 + 2]);
    const auto nearest = [&](std::size_t index, const std::array<float, 256>& core) {
        float best = std::numeric_limits<float>::infinity();
        for (std::size_t other = 0; other < core.size(); ++other) {
            if (!(core[other] > 0))
                continue;
            const float lightness = (lab[index][0] - lab[other][0]) * water_lightness_weight;
            const float red_green = lab[index][1] - lab[other][1];
            const float yellow_blue = lab[index][2] - lab[other][2];
            best = std::min(
                best, lightness * lightness + red_green * red_green + yellow_blue * yellow_blue
            );
        }
        return best;
    };
    for (std::size_t index = 0; index < water_colours_.size(); ++index) {
        const bool in_water = water_core[index] > 0, on_land = land_core[index] > 0;
        if (in_water && on_land)
            water_colours_[index] = water_core[index] >= land_core[index];
        else if (in_water || on_land)
            water_colours_[index] = in_water;
        else
            water_colours_[index] =
                !land_known || nearest(index, water_core) < nearest(index, land_core);
    }
    // Each cell's share of water-coloured texels, each quarter tile counted
    // once; a cell outside the tiles counts as water.
    std::vector<int16_t> quarter_water(std::size_t(tiles) * quadrants, -1);
    std::vector<float> raw(cells, 1.0F);
    constexpr auto quarter_texels =
        float(tnt_layout::attribute_cell_pixels * tnt_layout::attribute_cell_pixels);
    for (std::size_t cell = 0; cell < cells; ++cell) {
        if (quarter[cell] < 0)
            continue;
        auto& water = quarter_water[std::size_t(quarter[cell])];
        if (water < 0) {
            int16_t count = 0;
            each_texel(std::size_t(quarter[cell]), [&](uint8_t index) {
                count = int16_t(count + (water_colours_[index] ? 1 : 0));
            });
            water = count;
        }
        raw[cell] = float(water) / quarter_texels;
    }
    // The mean of the three by three cells about each, inside the picture.
    const auto mean_about = [&](const auto& grid, uint32_t column, uint32_t row) {
        float total = 0;
        float count = 0;
        for (int32_t dr = -1; dr <= 1; ++dr)
            for (int32_t dc = -1; dc <= 1; ++dc) {
                const int32_t r = int32_t(row) + dr, c = int32_t(column) + dc;
                if (r < 0 || c < 0 || r >= int32_t(height) || c >= int32_t(width))
                    continue;
                total += float(grid[std::size_t(r) * width + std::size_t(c)]);
                ++count;
            }
        return total / count;
    };
    std::vector<float> share(cells);
    const auto even_out = [&] {
        for (uint32_t row = 0; row < height; ++row)
            for (uint32_t column = 0; column < width; ++column)
                share[std::size_t(row) * width + column] = smooth_step(
                    water_art_least_mean, water_art_whole_mean, mean_about(raw, column, row)
                );
    };
    even_out();
    // A patch of water art standing alone, smaller than
    // water_art_least_patch_cells, is ground's dark texels, such as the
    // shadows among a bank's rocks: it counts as ground, and the cells about
    // it are evened out again without it.
    std::vector<uint8_t> patched(cells, uint8_t{0});
    std::vector<std::size_t> patch;
    bool dropped = false;
    for (std::size_t start = 0; start < cells; ++start) {
        if (patched[start] != 0 || share[start] < 0.5F)
            continue;
        patch.clear();
        patch.push_back(start);
        patched[start] = 1;
        for (std::size_t next = 0; next < patch.size(); ++next) {
            const auto row = int32_t(patch[next] / width), column = int32_t(patch[next] % width);
            for (int32_t dr = -1; dr <= 1; ++dr)
                for (int32_t dc = -1; dc <= 1; ++dc) {
                    const int32_t r = row + dr, c = column + dc;
                    if (r < 0 || c < 0 || r >= int32_t(height) || c >= int32_t(width))
                        continue;
                    const std::size_t near = std::size_t(r) * width + std::size_t(c);
                    if (patched[near] == 0 && share[near] >= 0.5F) {
                        patched[near] = 1;
                        patch.push_back(near);
                    }
                }
        }
        if (patch.size() < water_art_least_patch_cells) {
            for (const std::size_t cell : patch)
                raw[cell] = 0;
            dropped = true;
        }
    }
    if (dropped)
        even_out();
    // What water art a cell of ground art keeps, it keeps only beside water
    // art: the share fades out across the cell next to the water's edge, and
    // the faint shares of a bank's dark texels further from it count for
    // nothing.
    const auto beside_water = [&](uint32_t column, uint32_t row) {
        for (int32_t dr = -1; dr <= 1; ++dr)
            for (int32_t dc = -1; dc <= 1; ++dc) {
                const int32_t r = int32_t(row) + dr, c = int32_t(column) + dc;
                if (r >= 0 && c >= 0 && r < int32_t(height) && c < int32_t(width) &&
                    share[std::size_t(r) * width + std::size_t(c)] >= 0.5F)
                    return true;
            }
        return false;
    };
    std::vector<std::size_t> alone;
    for (uint32_t row = 0; row < height; ++row)
        for (uint32_t column = 0; column < width; ++column) {
            const std::size_t cell = std::size_t(row) * width + column;
            if (share[cell] > 0 && share[cell] < 0.5F && !beside_water(column, row))
                alone.push_back(cell);
        }
    for (const std::size_t cell : alone)
        share[cell] = 0;
    // The shore: each cell of ground art beside water art is a painted
    // waterline at its own depth (shore_value), which each cell of water art
    // within shore_reach_cells takes from the nearest, fading with the
    // distance; ground art keeps its own.
    const auto is_water = [&](std::size_t cell) { return share[cell] >= 0.5F; };
    std::vector<float> shore(cells, 0.0F);
    std::vector<uint8_t> steps(cells, uint8_t{255});
    std::vector<std::size_t> queue;
    queue.reserve(cells);
    for (uint32_t row = 0; row < height; ++row)
        for (uint32_t column = 0; column < width; ++column) {
            const std::size_t cell = std::size_t(row) * width + column;
            if (is_water(cell))
                continue;
            shore[cell] = shore_value(float(depth[cell]));
            bool borders_water = false;
            for (int32_t dr = -1; dr <= 1 && !borders_water; ++dr)
                for (int32_t dc = -1; dc <= 1 && !borders_water; ++dc) {
                    const int32_t r = int32_t(row) + dr, c = int32_t(column) + dc;
                    borders_water = r >= 0 && c >= 0 && r < int32_t(height) && c < int32_t(width) &&
                                    is_water(std::size_t(r) * width + std::size_t(c));
                }
            if (borders_water) {
                steps[cell] = 0;
                queue.push_back(cell);
            }
        }
    std::vector<float> waterline(cells, 0.0F);
    for (const std::size_t cell : queue)
        waterline[cell] = shore[cell];
    for (std::size_t next = 0; next < queue.size(); ++next) {
        const std::size_t cell = queue[next];
        if (steps[cell] >= shore_reach_cells)
            continue;
        const auto row = int32_t(cell / width), column = int32_t(cell % width);
        for (int32_t dr = -1; dr <= 1; ++dr)
            for (int32_t dc = -1; dc <= 1; ++dc) {
                const int32_t r = row + dr, c = column + dc;
                if (r < 0 || c < 0 || r >= int32_t(height) || c >= int32_t(width))
                    continue;
                const std::size_t near = std::size_t(r) * width + std::size_t(c);
                if (steps[near] != 255 || !is_water(near))
                    continue;
                steps[near] = uint8_t(steps[cell] + 1);
                waterline[near] = waterline[cell];
                queue.push_back(near);
            }
    }
    for (std::size_t cell = 0; cell < cells; ++cell)
        if (is_water(cell) && steps[cell] != 255)
            shore[cell] = waterline[cell] *
                          (1 - smooth_step(1.0F, float(shore_reach_cells), float(steps[cell])));
    art_share_.resize(cells);
    art_shore_.resize(cells);
    for (uint32_t row = 0; row < height; ++row)
        for (uint32_t column = 0; column < width; ++column) {
            const std::size_t cell = std::size_t(row) * width + column;
            art_share_[cell] = uint8_t(std::lround(std::clamp(share[cell], 0.0F, 1.0F) * 255.0F));
            art_shore_[cell] =
                uint8_t(std::lround(std::clamp(mean_about(shore, column, row), 0.0F, 255.0F)));
        }
    art_width_ = width;
    art_height_ = height;
    art_cell_ = float(cell_pixels * stride);
}

float SurfaceCache::art_blend(const std::vector<uint8_t>& grid, float x, float y) const noexcept {
    const float across = x / art_cell_ - 0.5F, down = y / art_cell_ - 0.5F;
    const float left = std::floor(across), top = std::floor(down);
    const float tx = across - left, ty = down - top;
    // Far outside the picture a point takes its nearest edge cell.
    const auto at = [&](float column, float row) {
        const auto c = std::size_t(std::clamp(column, 0.0F, float(art_width_ - 1)));
        const auto r = std::size_t(std::clamp(row, 0.0F, float(art_height_ - 1)));
        return float(grid[r * art_width_ + c]);
    };
    const float upper = at(left, top) + (at(left + 1, top) - at(left, top)) * tx;
    const float lower = at(left, top + 1) + (at(left + 1, top + 1) - at(left, top + 1)) * tx;
    return upper + (lower - upper) * ty;
}

float SurfaceCache::water_art(float x, float y) const noexcept {
    if (art_width_ == 0 || art_height_ == 0 ||
        art_share_.size() < std::size_t(art_width_) * art_height_)
        return 1;
    if (!std::isfinite(x) || !std::isfinite(y))
        return 0;
    return art_blend(art_share_, x, y) / 255.0F;
}

float SurfaceCache::shore_depth(float x, float y) const noexcept {
    if (art_width_ == 0 || art_height_ == 0 ||
        art_shore_.size() < std::size_t(art_width_) * art_height_ || !std::isfinite(x) ||
        !std::isfinite(y))
        return 0;
    return art_blend(art_shore_, x, y);
}

bool SurfaceCache::water_colour(uint8_t index) const noexcept {
    return water_colours_[index];
}

uint64_t SurfaceCache::sample_number() const noexcept {
    return sample_number_;
}

std::array<float, 3> SurfaceCache::foam_colour(float x, float y) const noexcept {
    if (foam_width_ == 0 || foam_height_ == 0 ||
        foam_.size() < std::size_t(foam_width_) * foam_height_ || !std::isfinite(x) ||
        !std::isfinite(y))
        return {
            renderer_water_appearance::foam_red,
            renderer_water_appearance::foam_green,
            renderer_water_appearance::foam_blue
        };
    const float across = x / foam_cell_ - 0.5F, down = y / foam_cell_ - 0.5F;
    const float left = std::floor(across), top = std::floor(down);
    const float tx = across - left, ty = down - top;
    // Far outside the map a point takes its nearest edge cell.
    const auto clamped = [](float value, uint32_t count) {
        return std::size_t(std::clamp(value, 0.0F, float(count - 1)));
    };
    const auto at = [&](float c, float r, std::size_t channel) {
        return float(
                   foam_[clamped(r, foam_height_) * foam_width_ + clamped(c, foam_width_)][channel]
               ) /
               255.0F;
    };
    std::array<float, 3> colour{};
    for (std::size_t channel = 0; channel < colour.size(); ++channel) {
        const float upper =
            at(left, top, channel) + (at(left + 1, top, channel) - at(left, top, channel)) * tx;
        const float lower = at(left, top + 1, channel) +
                            (at(left + 1, top + 1, channel) - at(left, top + 1, channel)) * tx;
        colour[channel] = upper + (lower - upper) * ty;
    }
    return colour;
}
} // namespace oa::app::renderer_water
