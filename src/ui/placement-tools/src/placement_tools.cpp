// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/placement_tools/placement_tools.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <utility>

namespace oa::ui::placement_tools {
namespace {

/// Map pixels to cells.
constexpr double cursor_to_cells = 1.0 / 16.0;

} // namespace

int32_t click_snap_radius(int32_t setting, int32_t maximum) noexcept {
    const auto bound = std::min(std::max(maximum, 0), click_snap_radius_limit);
    return std::clamp(setting, 0, bound);
}

std::optional<std::array<int32_t, 3>> snap_cell(
    std::array<int32_t, 2> cell,
    int32_t radius,
    double cursor_x,
    double cursor_z,
    const SnapScore& score
) {
    struct Candidate {
        double distance{};
        int32_t score{};
        int32_t dz{};
        int32_t dx{};
    };

    std::vector<Candidate> candidates;
    const double cell_x = cursor_x * cursor_to_cells;
    const double cell_z = cursor_z * cursor_to_cells;
    for (int32_t dx = -radius; dx <= radius; ++dx)
        for (int32_t dz = -radius; dz <= radius; ++dz) {
            const auto x = cell[0] + dx;
            const auto z = cell[1] + dz;
            const auto value = score(x, z);
            // From the cell's middle to the cursor, in cells.
            const double across = static_cast<double>(x) - cell_x + 0.5;
            const double down = static_cast<double>(z) - cell_z + 0.5;
            const double distance = down * down + across * across;
            if (value > 0)
                candidates.push_back({distance, value, dz, dx});
        }
    if (candidates.empty())
        return std::nullopt;
    int32_t best_score = candidates.front().score;
    for (const auto& candidate : candidates)
        best_score = std::max(best_score, candidate.score);
    const Candidate* nearest = nullptr;
    for (const auto& candidate : candidates)
        if (candidate.score == best_score &&
            (nearest == nullptr || candidate.distance < nearest->distance))
            nearest = &candidate;
    return std::array<int32_t, 3>{cell[0] + nearest->dx, cell[1] + nearest->dz, best_score};
}

int32_t footprint_first_offset(int32_t size) noexcept {
    return -(size / 2);
}

int32_t footprint_last_offset(int32_t size) noexcept {
    return size % 2 == 0 ? size / 2 - 1 : size / 2;
}

std::optional<BuildLine> line_build_slots(
    int32_t start_x,
    int32_t start_z,
    int32_t end_x,
    int32_t end_z,
    int32_t footprint_x,
    int32_t footprint_z,
    int32_t spacing
) {
    // Cells between the two, the pixel difference divided by 16 toward zero.
    const int32_t across = (end_x - start_x) / 16;
    const int32_t down = (end_z - start_z) / 16;
    const int32_t cell_x = across < 0 ? -16 : 16;
    const int32_t cell_z = down < 0 ? -16 : 16;
    const int32_t span_x = across < 0 ? -across : across;
    const int32_t span_z = down < 0 ? -down : down;
    const int32_t step_x = footprint_x + spacing;
    const int32_t step_z = footprint_z + spacing;
    BuildLine line{};
    int32_t x = start_x;
    int32_t z = start_z;
    const auto lay = [&](int32_t steps, int32_t minor_span, auto&& advance, auto&& shift) {
        if (steps > build_line_step_limit)
            return false;
        line.slots.reserve(static_cast<std::size_t>(steps) + 1);
        int32_t error = 2 * minor_span - steps;
        for (int32_t index = 0; index <= steps; ++index) {
            line.slots.push_back({static_cast<int16_t>(x), static_cast<int16_t>(z)});
            while (error >= 0 && steps != 0) {
                shift();
                error -= 2 * steps;
            }
            error += 2 * minor_span;
            advance();
        }
        return true;
    };
    bool laid = false;
    if (span_x > span_z) {
        line.axis = LineAxis::across;
        const int32_t steps = span_x / step_x;
        laid = lay(steps, span_z, [&] { x += step_x * cell_x; }, [&] { z += cell_z; });
    } else {
        line.axis = LineAxis::down;
        const int32_t steps = span_z / step_z;
        laid = lay(steps, span_x, [&] { z += step_z * cell_z; }, [&] { x += cell_x; });
    }
    if (!laid)
        return std::nullopt;
    return line;
}

std::optional<std::vector<BuildSlot>> grid_build_slots(
    int32_t start_x,
    int32_t start_z,
    int32_t end_x,
    int32_t end_z,
    int32_t footprint_x,
    int32_t footprint_z,
    int32_t spacing
) {
    constexpr int32_t cell_pixels = 16;
    const int32_t step_x = (footprint_x + spacing) * cell_pixels;
    const int32_t step_z = (footprint_z + spacing) * cell_pixels;
    const int32_t columns = std::abs(end_x - start_x) / step_x + 1;
    const int32_t rows = std::abs(end_z - start_z) / step_z + 1;
    if (int64_t{columns} * rows > build_grid_limit)
        return std::nullopt;
    const int32_t toward_x = end_x < start_x ? -step_x : step_x;
    const int32_t toward_z = end_z < start_z ? -step_z : step_z;
    std::vector<BuildSlot> slots;
    slots.reserve(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows));
    for (int32_t row = 0; row < rows; ++row)
        for (int32_t place = 0; place < columns; ++place) {
            const int32_t column = (row & 1) == 0 ? place : columns - 1 - place;
            slots.push_back(
                {static_cast<int16_t>(start_x + column * toward_x),
                 static_cast<int16_t>(start_z + row * toward_z)}
            );
        }
    return slots;
}

void optimize_dt_rows(BuildLine& line) noexcept {
    auto& slots = line.slots;
    const auto last = static_cast<int32_t>(slots.size()) - 1;
    if (last <= 2)
        return;
    // Along a line across, the rows across it are its z; along a line down,
    // its x.
    const auto row = [&](int32_t index) {
        const auto& slot = slots[static_cast<std::size_t>(index)];
        return line.axis == LineAxis::across ? slot.z : slot.x;
    };
    const auto swap_places = [&](int32_t a, int32_t b) {
        auto& first = slots[static_cast<std::size_t>(a)];
        auto& second = slots[static_cast<std::size_t>(b)];
        if (line.axis == LineAxis::across)
            std::swap(first.x, second.x);
        else
            std::swap(first.z, second.z);
    };
    for (int32_t index = 1; index <= last - 2;) {
        if (row(index) == row(index + 2)) {
            swap_places(index, index + 2);
            index += 3;
        } else if (row(index) == row(index + 1)) {
            swap_places(index, index + 1);
            index += 2;
        } else {
            ++index;
        }
    }
}

std::vector<BuildSlot> ring_build_slots(
    int32_t x,
    int32_t z,
    int32_t width,
    int32_t height,
    int32_t footprint_x,
    int32_t footprint_z,
    bool full_rings
) {
    const bool small = footprint_x < 3 && footprint_z < 3;
    const int32_t across =
        width / footprint_x + (width % footprint_x != 0 && full_rings && small ? 2 : 1);
    const int32_t down =
        height / footprint_z + (height % footprint_z != 0 && full_rings && small ? 2 : 1);
    std::vector<BuildSlot> slots;
    const auto add = [&](int32_t slot_x, int32_t slot_z) {
        slots.push_back(
            {static_cast<int16_t>(static_cast<uint16_t>(slot_x)),
             static_cast<int16_t>(static_cast<uint16_t>(slot_z))}
        );
    };
    const int32_t half_x = footprint_x * 8;
    const int32_t half_z = footprint_z * 8;
    for (int32_t i = 0; i < across; ++i)
        add(x + i * footprint_x * 16 + half_x, z - half_z);
    for (int32_t j = 0; j < down; ++j)
        add(x + width * 16 + half_x, z + half_z + j * footprint_z * 16);
    for (int32_t i = 0; i < across; ++i)
        add(x + (width - i * footprint_x) * 16 - half_x, z + height * 16 + half_z);
    for (int32_t j = 0; j < down; ++j)
        add(x - half_x, z + (height - j * footprint_z) * 16 - half_z);
    return slots;
}

void lay_row(BuildTool& tool, bool grid) {
    if (!tool.drawing_line)
        return;
    tool.grid = grid;
    if (grid) {
        auto laid = grid_build_slots(
            tool.start_x,
            tool.start_z,
            tool.end_x,
            tool.end_z,
            tool.footprint_x,
            tool.footprint_z,
            tool.spacing
        );
        tool.layout.slots = laid ? std::move(*laid) : std::vector<BuildSlot>{};
        return;
    }
    if (auto line = line_build_slots(
            tool.start_x,
            tool.start_z,
            tool.end_x,
            tool.end_z,
            tool.footprint_x,
            tool.footprint_z,
            tool.spacing
        ))
        tool.layout = std::move(*line);
}

void lay_ring(
    BuildTool& tool, int32_t cell_x, int32_t cell_z, int32_t width, int32_t depth, bool full_rings
) {
    constexpr int32_t cell_pixels = 16;
    tool.layout.slots = ring_build_slots(
        (cell_x - tool.spacing) * cell_pixels,
        (cell_z - tool.spacing) * cell_pixels,
        width + 2 * tool.spacing,
        depth + 2 * tool.spacing,
        tool.footprint_x,
        tool.footprint_z,
        full_rings
    );
}

void change_spacing(BuildTool& tool, int32_t step) noexcept {
    tool.spacing = std::clamp(tool.spacing + step, 0, build_tool_spacing_limit);
}

} // namespace oa::ui::placement_tools
