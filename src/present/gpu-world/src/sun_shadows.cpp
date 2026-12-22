// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A map's sun projected onto a height grid. Each caster's box is tested
// once per ground cell it can reach, along the ray that walks with the
// sun. Receivers then read the cell. The ray is half-open on every edge.
#include "oa/present/gpu_world/sun_shadows.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace oa::present::gpu_world {
namespace {

int signed_sun(uint8_t byte) noexcept {
    return static_cast<int>(byte) - 128;
}

bool contains(const SunCaster& box, int32_t x, int32_t y, int32_t z) noexcept {
    return x >= box.x0 && x < box.x1 && y >= box.y0 && y < box.y1 && z >= box.z0 && z < box.z1;
}

// True when o + u * d lies in the half-open box for some u >= 0.
// Each bound is a fraction with a positive denominator.
bool ray_hits(
    int32_t ox, int32_t oy, int32_t oz, int dx, int dy, int dz, const SunCaster& box
) noexcept {
    int64_t enter_n = 0;
    int64_t enter_d = 1;
    bool limited = false;
    int64_t exit_n = 0;
    int64_t exit_d = 1;
    const auto raise_enter = [&](int64_t numer, int64_t denom) {
        if (enter_n * denom < numer * enter_d) {
            enter_n = numer;
            enter_d = denom;
        }
    };
    const auto lower_exit = [&](int64_t numer, int64_t denom) {
        if (!limited || numer * exit_d < exit_n * denom) {
            exit_n = numer;
            exit_d = denom;
            limited = true;
        }
    };
    const auto axis = [&](int32_t origin, int direction, int32_t lo, int32_t hi) {
        if (direction == 0)
            return origin >= lo && origin < hi;
        const int64_t denom = std::abs(direction);
        int64_t near_n = 0;
        int64_t far_n = 0;
        if (direction > 0) {
            near_n = static_cast<int64_t>(lo) - origin;
            far_n = static_cast<int64_t>(hi) - origin;
        } else {
            near_n = static_cast<int64_t>(origin) - hi;
            far_n = static_cast<int64_t>(origin) - lo;
        }
        raise_enter(near_n, denom);
        lower_exit(far_n, denom);
        return true;
    };
    if (!axis(ox, dx, box.x0, box.x1))
        return false;
    if (!axis(oy, dy, box.y0, box.y1))
        return false;
    if (!axis(oz, dz, box.z0, box.z1))
        return false;
    if (!limited)
        return true;
    if (exit_n <= 0)
        return false;
    return enter_n * exit_d < exit_n * enter_d;
}

// Floor of (coord - origin) / cell. A negative remainder is the part
// toward-zero division dropped, so that cell is one lower.
int32_t cell_of(int32_t coord, int32_t origin, int32_t cell) noexcept {
    const int64_t delta = static_cast<int64_t>(coord) - origin;
    const int64_t quotient = delta / cell;
    const int64_t remainder = delta % cell;
    const int64_t negative = static_cast<int64_t>(remainder < 0);
    return static_cast<int32_t>(quotient - negative);
}

int32_t clamp_cell(int32_t index, int32_t count) noexcept {
    const int32_t raised = std::max(index, 0);
    return std::min(raised, count);
}

void paint_caster(
    const SunCaster& box, int sx, int sy, int sz, const SunShadowGrid& grid, std::span<uint8_t> mask
) noexcept {
    int32_t lowest = 0;
    const std::size_t cells =
        static_cast<std::size_t>(grid.columns) * static_cast<std::size_t>(grid.rows);
    const std::size_t known = std::min(cells, grid.heights.size());
    if (known > 0)
        lowest = grid.heights[0];
    for (std::size_t index = 1; index < known; ++index)
        lowest = std::min(lowest, static_cast<int32_t>(grid.heights[index]));
    int32_t rise = box.y1 - (lowest + 1);
    if (rise < 0)
        rise = 0;
    int32_t reach_x = 0;
    int32_t reach_z = 0;
    if (sy > 0) {
        reach_x = static_cast<int32_t>(static_cast<int64_t>(rise) * std::abs(sx) / sy);
        reach_z = static_cast<int32_t>(static_cast<int64_t>(rise) * std::abs(sz) / sy);
    }
    int32_t x_lo = box.x0;
    int32_t x_hi = box.x1;
    int32_t z_lo = box.z0;
    int32_t z_hi = box.z1;
    const int32_t pad = grid.cell;
    if (sx > 0)
        x_lo -= reach_x + pad;
    else if (sx < 0)
        x_hi += reach_x + pad;
    if (sz > 0)
        z_lo -= reach_z + pad;
    else if (sz < 0)
        z_hi += reach_z + pad;
    const int32_t col0 = clamp_cell(cell_of(x_lo, grid.origin_x, grid.cell), grid.columns);
    const int32_t col1 = clamp_cell(cell_of(x_hi - 1, grid.origin_x, grid.cell) + 1, grid.columns);
    const int32_t row0 = clamp_cell(cell_of(z_lo, grid.origin_z, grid.cell), grid.rows);
    const int32_t row1 = clamp_cell(cell_of(z_hi - 1, grid.origin_z, grid.cell) + 1, grid.rows);
    const int32_t half = grid.cell / 2;
    for (int32_t row = row0; row < row1; ++row) {
        for (int32_t column = col0; column < col1; ++column) {
            const std::size_t index =
                static_cast<std::size_t>(row) * static_cast<std::size_t>(grid.columns) +
                static_cast<std::size_t>(column);
            const uint8_t height = index < grid.heights.size() ? grid.heights[index] : 0;
            const int32_t x = grid.origin_x + column * grid.cell + half;
            const int32_t y = static_cast<int32_t>(height) + 1;
            const int32_t z = grid.origin_z + row * grid.cell + half;
            if (ray_hits(x, y, z, sx, sy, sz, box))
                mask[index] = 0;
        }
    }
}

void store_i32(uint8_t* texel, int32_t value) noexcept {
    const uint32_t bits = static_cast<uint32_t>(value);
    texel[0] = static_cast<uint8_t>(bits);
    texel[1] = static_cast<uint8_t>(bits >> 8);
    texel[2] = static_cast<uint8_t>(bits >> 16);
    texel[3] = static_cast<uint8_t>(bits >> 24);
}

struct CardStore {
    std::vector<uint8_t> texels{};
    uint32_t width{};
    uint32_t height{};
    bool draw{false};
};

CardStore& card_store() noexcept {
    static CardStore held;
    return held;
}

} // namespace

SunCasterSelection::SunCasterSelection(const SunShadowField& field) noexcept
    : centre_x_((static_cast<double>(field.left) + field.right) / 2),
      centre_z_((static_cast<double>(field.top) + field.bottom) / 2) {
}

void SunCasterSelection::consider(const SunCaster& box, SunCasterKind kind) noexcept {
    const double dx = (static_cast<double>(box.x0) + box.x1) / 2 - centre_x_;
    const double dz = (static_cast<double>(box.z0) + box.z1) / 2 - centre_z_;
    const std::size_t order = seen_++;
    const Candidate next{{kind, dx * dx + dz * dz, order}, box};
    if (order < kept_.size()) {
        kept_[order] = next;
        return;
    }
    // Only overflow changes the draw order. The worst retained box stays
    // at the front so a late unit can displace even the first feature.
    if (order == kept_.size())
        std::ranges::make_heap(kept_, {}, &Candidate::priority);
    if (next.priority < kept_.front().priority) {
        std::ranges::pop_heap(kept_, {}, &Candidate::priority);
        kept_.back() = next;
        std::ranges::push_heap(kept_, {}, &Candidate::priority);
    }
}

void SunCasterSelection::finish(std::vector<SunCaster>& casters) {
    if (seen_ > kept_.size())
        std::ranges::sort_heap(kept_, {}, &Candidate::priority);
    casters.resize(std::min(seen_, kept_.size()));
    for (std::size_t index = 0; index < casters.size(); ++index)
        casters[index] = kept_[index].box;
    seen_ = 0;
}

uint8_t sun_shadow_of_point(
    const materials::MapLight& light,
    std::span<const SunCaster> casters,
    int32_t x,
    int32_t y,
    int32_t z,
    bool skip_containing
) noexcept {
    if (!light.enabled)
        return 255;
    const int sun_x = signed_sun(light.sun_x);
    const int sun_y = signed_sun(light.sun_y);
    const int sun_z = signed_sun(light.sun_z);
    if (sun_y <= 0)
        return 255;
    const std::size_t used =
        std::min(casters.size(), static_cast<std::size_t>(sun_shadow_caster_limit));
    if (used == 0)
        return 255;
    for (std::size_t index = 0; index < used; ++index) {
        if (skip_containing && contains(casters[index], x, y, z))
            continue;
        if (ray_hits(x, y, z, sun_x, sun_y, sun_z, casters[index]))
            return 0;
    }
    return 255;
}

bool cast_sun_shadows(const SunShadowRequest& request, std::span<uint8_t> mask) noexcept {
    const int32_t columns = request.grid.columns;
    const int32_t rows = request.grid.rows;
    const int32_t cell = request.grid.cell;
    if (columns < 1)
        return false;
    if (rows < 1)
        return false;
    if (cell < 1)
        return false;
    const uint64_t count64 = static_cast<uint64_t>(columns) * static_cast<uint64_t>(rows);
    if (count64 > mask.size())
        return false;
    const std::size_t count = static_cast<std::size_t>(count64);
    if (columns > sun_shadow_grid_limit) {
        std::fill_n(mask.begin(), count, static_cast<uint8_t>(255));
        return false;
    }
    if (rows > sun_shadow_grid_limit) {
        std::fill_n(mask.begin(), count, static_cast<uint8_t>(255));
        return false;
    }
    const int sun_y = signed_sun(request.light.sun_y);
    if (!request.light.enabled) {
        std::fill_n(mask.begin(), count, static_cast<uint8_t>(255));
        return true;
    }
    if (sun_y <= 0) {
        std::fill_n(mask.begin(), count, static_cast<uint8_t>(255));
        return true;
    }
    std::fill_n(mask.begin(), count, static_cast<uint8_t>(255));
    if (request.casters.empty())
        return true;
    const int sun_x = signed_sun(request.light.sun_x);
    const int sun_z = signed_sun(request.light.sun_z);
    const std::size_t used =
        std::min(request.casters.size(), static_cast<std::size_t>(sun_shadow_caster_limit));
    for (std::size_t index = 0; index < used; ++index)
        paint_caster(request.casters[index], sun_x, sun_y, sun_z, request.grid, mask);
    return true;
}

uint8_t
sun_shadow_at(const SunShadowGrid& grid, std::span<const uint8_t> mask, float x, float z) noexcept {
    if (grid.cell < 1)
        return 255;
    if (grid.columns < 1)
        return 255;
    if (grid.rows < 1)
        return 255;
    const int32_t column = static_cast<int32_t>(
        std::floor((x - static_cast<float>(grid.origin_x)) / static_cast<float>(grid.cell))
    );
    const int32_t row = static_cast<int32_t>(
        std::floor((z - static_cast<float>(grid.origin_z)) / static_cast<float>(grid.cell))
    );
    if (column < 0)
        return 255;
    if (row < 0)
        return 255;
    if (column >= grid.columns)
        return 255;
    if (row >= grid.rows)
        return 255;
    const std::size_t index =
        static_cast<std::size_t>(row) * static_cast<std::size_t>(grid.columns) +
        static_cast<std::size_t>(column);
    if (index >= mask.size())
        return 255;
    return mask[index];
}

uint8_t sun_shadow_receiver(
    const materials::MapLight& light,
    std::span<const SunCaster> casters,
    const SunShadowGrid& grid,
    std::span<const uint8_t> mask,
    int32_t x,
    int32_t y,
    int32_t z
) noexcept {
    const std::size_t used =
        std::min(casters.size(), static_cast<std::size_t>(sun_shadow_caster_limit));
    for (std::size_t index = 0; index < used; ++index) {
        if (contains(casters[index], x, y, z))
            return sun_shadow_of_point(light, casters, x, y, z, true);
    }
    return sun_shadow_at(grid, mask, static_cast<float>(x), static_cast<float>(z));
}

float brightness_in_sun_shadow(float brightness, uint8_t mask, bool enabled) noexcept {
    if (!enabled)
        return brightness;
    if (mask == 255)
        return brightness;
    const float share = static_cast<float>(128 + static_cast<int>(mask) / 2);
    return brightness * share / 255.0f;
}

void release_sun_shadow_card() noexcept {
    CardStore& held = card_store();
    held.texels.clear();
    held.texels.shrink_to_fit();
    held.width = 0;
    held.height = 0;
    held.draw = false;
}

void publish_sun_shadow_card(const SunShadowGrid& grid, std::span<const uint8_t> mask) noexcept {
    CardStore& held = card_store();
    const uint32_t columns = static_cast<uint32_t>(grid.columns);
    const uint32_t rows = static_cast<uint32_t>(grid.rows);
    const uint32_t width = std::max(columns, static_cast<uint32_t>(sun_shadow_card_header));
    const uint32_t height = rows + 1;
    held.texels.assign(
        static_cast<std::size_t>(width) * height * static_cast<uint32_t>(sun_shadow_card_header),
        255
    );
    store_i32(held.texels.data(), grid.origin_x);
    store_i32(held.texels.data() + sun_shadow_card_header, grid.origin_z);
    store_i32(held.texels.data() + sun_shadow_card_header + sun_shadow_card_header, grid.cell);
    held.texels[static_cast<std::size_t>(sun_shadow_flag_index)] = 1;
    for (uint32_t row = 0; row < rows; ++row) {
        for (uint32_t column = 0; column < columns; ++column) {
            const std::size_t src =
                static_cast<std::size_t>(row) * columns + static_cast<std::size_t>(column);
            const std::size_t dst =
                (static_cast<std::size_t>(row + 1) * width + static_cast<std::size_t>(column)) *
                static_cast<std::size_t>(sun_shadow_card_header);
            held.texels[dst] = src < mask.size() ? mask[src] : static_cast<uint8_t>(255);
        }
    }
    held.width = width;
    held.height = height;
    held.draw = true;
}

SunShadowCardImage sun_shadow_card() noexcept {
    const CardStore& held = card_store();
    SunShadowCardImage image{};
    image.texels = held.texels;
    image.width = held.width;
    image.height = held.height;
    image.draw = held.draw;
    return image;
}

std::size_t sun_shadow_card_bytes() noexcept {
    const CardStore& held = card_store();
    if (!held.draw)
        return 0;
    return held.texels.size();
}

namespace {

constexpr int32_t sun_shadow_cell_ceiling = 1 << 30;

bool crop_cells(
    int32_t cell,
    int32_t left,
    int32_t top,
    int32_t right,
    int32_t bottom,
    int32_t& origin_x,
    int32_t& origin_z,
    int32_t& columns,
    int32_t& rows
) noexcept {
    if (cell < 1)
        return false;
    const int64_t edge = cell;
    const int64_t origin_x64 = (static_cast<int64_t>(left) / edge) * edge;
    const int64_t origin_z64 = (static_cast<int64_t>(top) / edge) * edge;
    if (origin_x64 < INT32_MIN || origin_x64 > INT32_MAX)
        return false;
    if (origin_z64 < INT32_MIN || origin_z64 > INT32_MAX)
        return false;
    const int64_t column_count = (static_cast<int64_t>(right) - origin_x64 + edge - 1) / edge;
    const int64_t row_count = (static_cast<int64_t>(bottom) - origin_z64 + edge - 1) / edge;
    if (column_count < 1 || row_count < 1)
        return false;
    if (column_count > INT32_MAX || row_count > INT32_MAX)
        return false;
    origin_x = static_cast<int32_t>(origin_x64);
    origin_z = static_cast<int32_t>(origin_z64);
    columns = static_cast<int32_t>(column_count);
    rows = static_cast<int32_t>(row_count);
    return true;
}

uint8_t source_height(
    const SunShadowField& field, int32_t sample_x, int32_t sample_z, int32_t source_cell
) noexcept {
    if (source_cell < 1)
        return 0;
    if (field.height_columns < 1 || field.height_rows < 1)
        return 0;
    const int32_t column = cell_of(sample_x, field.height_origin_x, source_cell);
    const int32_t row = cell_of(sample_z, field.height_origin_z, source_cell);
    if (column < 0 || row < 0)
        return 0;
    if (column >= field.height_columns || row >= field.height_rows)
        return 0;
    const std::size_t index =
        static_cast<std::size_t>(row) * static_cast<std::size_t>(field.height_columns) +
        static_cast<std::size_t>(column);
    if (index >= field.heights.size())
        return 0;
    return field.heights[index];
}

} // namespace

SunShadowLaid lay_sun_shadows(const SunShadowField& field, bool enabled) {
    if (!enabled) {
        release_sun_shadow_card();
        return {};
    }
    const materials::MapLight light = materials::draw_light();
    const int sun_y = static_cast<int>(light.sun_y) - 128;
    if (!light.enabled || sun_y <= 0 || field.cell < 1 || field.right <= field.left ||
        field.bottom <= field.top) {
        release_sun_shadow_card();
        return {};
    }
    int32_t cell = field.cell;
    if (cell > sun_shadow_cell_ceiling) {
        release_sun_shadow_card();
        return {};
    }
    int32_t origin_x = 0;
    int32_t origin_z = 0;
    int32_t columns = 0;
    int32_t rows = 0;
    if (!crop_cells(
            cell,
            field.left,
            field.top,
            field.right,
            field.bottom,
            origin_x,
            origin_z,
            columns,
            rows
        )) {
        release_sun_shadow_card();
        return {};
    }
    while (columns > sun_shadow_grid_limit || rows > sun_shadow_grid_limit) {
        if (cell > sun_shadow_cell_ceiling / 2) {
            release_sun_shadow_card();
            return {};
        }
        cell *= 2;
        if (!crop_cells(
                cell,
                field.left,
                field.top,
                field.right,
                field.bottom,
                origin_x,
                origin_z,
                columns,
                rows
            )) {
            release_sun_shadow_card();
            return {};
        }
    }
    SunShadowLaid laid;
    const std::size_t cells = static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows);
    laid.heights.assign(cells, 0);
    const int32_t source_cell = field.cell;
    const int32_t half = cell / 2;
    for (int32_t row = 0; row < rows; ++row) {
        for (int32_t column = 0; column < columns; ++column) {
            const int64_t sample_x =
                static_cast<int64_t>(origin_x) + static_cast<int64_t>(column) * cell + half;
            const int64_t sample_z =
                static_cast<int64_t>(origin_z) + static_cast<int64_t>(row) * cell + half;
            if (sample_x < INT32_MIN || sample_x > INT32_MAX)
                continue;
            if (sample_z < INT32_MIN || sample_z > INT32_MAX)
                continue;
            const std::size_t at =
                static_cast<std::size_t>(row) * static_cast<std::size_t>(columns) +
                static_cast<std::size_t>(column);
            laid.heights[at] = source_height(
                field, static_cast<int32_t>(sample_x), static_cast<int32_t>(sample_z), source_cell
            );
        }
    }
    const std::size_t used =
        std::min(field.casters.size(), static_cast<std::size_t>(sun_shadow_caster_limit));
    laid.casters.assign(
        field.casters.begin(), field.casters.begin() + static_cast<std::ptrdiff_t>(used)
    );
    laid.mask.assign(cells, 255);
    laid.grid.origin_x = origin_x;
    laid.grid.origin_z = origin_z;
    laid.grid.cell = cell;
    laid.grid.columns = columns;
    laid.grid.rows = rows;
    laid.grid.heights = laid.heights;
    SunShadowRequest request;
    request.light = light;
    request.casters = laid.casters;
    request.grid = laid.grid;
    if (!cast_sun_shadows(request, laid.mask)) {
        release_sun_shadow_card();
        return {};
    }
    laid.grid.heights = laid.heights;
    publish_sun_shadow_card(laid.grid, laid.mask);
    laid.draw = true;
    return laid;
}

} // namespace oa::present::gpu_world
