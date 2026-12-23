// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "renderer_live_scene.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace oa::app::renderer_live_scene {

/// The frame's ground triangles listed by place along two axes of the
/// ground plane, so that a query of a point or of an area tests only the
/// triangles that may reach it rather than every triangle of the ground.
/// Each triangle is listed once, in the square bucket holding its least
/// place along both axes, and a query looks as many buckets before its area
/// as a listed triangle reaches past its own. The few triangles that reach
/// further are tested by every query instead, so that one stray triangle
/// cannot widen them all. Listed once foundations has cut the ground, it
/// stays true while the frame adds its other geometry after the ground.
class GroundIndex {
  public:

    /// Two axes of the ground plane: a world point x, z lies at
    /// axes[0] * x + axes[1] * z along the first and axes[2] * x + axes[3] * z
    /// along the second.
    using Axes = std::array<double, 4>;

    /// Lists the ground's triangles by their bounds.
    ///
    /// @param axes the axes the bounds lie along
    /// @param[in,out] memory the index's memory, holding each triangle's
    ///        bounds along the axes in drawing order
    /// @param reach the greatest distance of a ground vertex from the world's
    ///        origin along x or z, in map pixels
    GroundIndex(const Axes& axes, GroundIndexMemory& memory, double reach)
        : axes_(axes), memory_(&memory), reach_(reach) {
        const auto& bounds = memory.bounds;
        for (const auto& bound : bounds) {
            low_[0] = std::min(low_[0], double{bound[0]});
            high_[0] = std::max(high_[0], double{bound[1]});
            low_[1] = std::min(low_[1], double{bound[2]});
            high_[1] = std::max(high_[1], double{bound[3]});
        }
        auto& oversized = memory.oversized;
        oversized.clear();
        if (bounds.empty())
            return;
        const auto count = [&](std::size_t axis) {
            return std::floor((high_[axis] - low_[axis]) / edge_) + 1;
        };
        while (count(0) * count(1) > static_cast<double>(maximum_buckets))
            edge_ *= 2;
        inverse_edge_ = 1 / edge_;
        columns_ = static_cast<std::size_t>(count(0));
        rows_ = static_cast<std::size_t>(count(1));
        auto& listed = memory.buckets;
        auto& starts = memory.starts;
        auto& triangles = memory.triangles;
        listed.resize(bounds.size());
        // The triangles by the most buckets they reach past their own along
        // either axis; the last count holds those reaching further still.
        std::array<std::size_t, listed_reach_limit + 2> reaches{};
        const auto further = [](uint16_t last, uint16_t first) {
            return static_cast<uint8_t>(std::min(last - first, 255));
        };
        for (std::size_t triangle = 0; triangle < bounds.size(); ++triangle) {
            const auto& bound = bounds[triangle];
            const uint16_t column = bucket(bound[0], 0, columns_);
            const uint16_t row = bucket(bound[2], 1, rows_);
            const auto& entry = listed[triangle] = {
                static_cast<uint16_t>(row * columns_ + column),
                further(bucket(bound[1], 0, columns_), column),
                further(bucket(bound[3], 1, rows_), row)
            };
            ++reaches[std::min<std::size_t>(
                std::max(entry.columns, entry.rows), listed_reach_limit + 1
            )];
        }
        // The least reach a listed triangle may have that leaves few enough
        // for every query to test.
        std::size_t reach_limit{};
        std::size_t reaching_further = bounds.size() - reaches[0];
        while (reach_limit < listed_reach_limit && reaching_further > oversized_limit)
            reaching_further -= reaches[++reach_limit];
        starts.assign(columns_ * rows_ + 1, 0);
        for (std::size_t triangle = 0; triangle < bounds.size(); ++triangle) {
            const auto& entry = listed[triangle];
            if (std::max(entry.columns, entry.rows) > reach_limit) {
                oversized.push_back(static_cast<uint32_t>(triangle));
                continue;
            }
            listed_reach_[0] = std::max<std::size_t>(listed_reach_[0], entry.columns);
            listed_reach_[1] = std::max<std::size_t>(listed_reach_[1], entry.rows);
            const auto& bound = bounds[triangle];
            listed_extent_[0] = std::max(listed_extent_[0], double{bound[1]} - double{bound[0]});
            listed_extent_[1] = std::max(listed_extent_[1], double{bound[3]} - double{bound[2]});
            ++starts[entry.bucket + 1];
        }
        for (std::size_t index = 1; index < starts.size(); ++index)
            starts[index] += starts[index - 1];
        triangles.resize(starts.back());
        // Each bucket's start moves on as it is filled, to the next one's.
        for (std::size_t triangle = 0; triangle < bounds.size(); ++triangle) {
            const auto& entry = listed[triangle];
            if (std::max(entry.columns, entry.rows) <= reach_limit)
                triangles[starts[entry.bucket]++] = static_cast<uint32_t>(triangle);
        }
        for (std::size_t index = starts.size() - 1; index > 0; --index)
            starts[index] = starts[index - 1];
        starts[0] = 0;
    }

    /// Restores the scalar layout beside the same owned index buffers.
    /// @param axes the index's exact query axes
    /// @param memory its retained bounds and bucket lists
    /// @param layout the layout computed from those buffers
    GroundIndex(const Axes& axes, GroundIndexMemory& memory, const GroundIndexLayout& layout)
        : axes_(axes), memory_(&memory), reach_(layout.reach), low_(layout.low), high_(layout.high),
          edge_(layout.edge), inverse_edge_(layout.inverse_edge), columns_(layout.columns),
          rows_(layout.rows), listed_reach_(layout.listed_reach),
          listed_extent_(layout.listed_extent) {}

    /// Returns the scalar layout of the owned index buffers.
    /// @return the exact state required by the restoring constructor
    [[nodiscard]] GroundIndexLayout layout() const {
        return {
            reach_,
            low_,
            high_,
            edge_,
            inverse_edge_,
            columns_,
            rows_,
            listed_reach_,
            listed_extent_
        };
    }

    /// @return the axes the triangles are listed along
    [[nodiscard]] const Axes& axes() const { return axes_; }

    /// @return the greatest distance of a ground vertex from the world's
    ///         origin along x or z, in map pixels
    [[nodiscard]] double reach() const { return reach_; }

    /// Places a world point on the axes.
    ///
    /// @param x the point's world x, in map pixels
    /// @param z its world z, in map pixels
    /// @return its place along the first axis and along the second
    [[nodiscard]] std::array<double, 2> along(double x, double z) const {
        return {axes_[0] * x + axes_[1] * z, axes_[2] * x + axes_[3] * z};
    }

    /// Calls visit with the first vertex of each triangle whose bounds along
    /// the axes overlap an area, once each and in no set order.
    ///
    /// @param first_low the area's least place along the first axis
    /// @param first_high its greatest place along the first axis
    /// @param second_low its least place along the second axis
    /// @param second_high its greatest place along the second axis
    /// @param visit called with the index of a triangle's first vertex
    template <typename Visit>
    void visit(
        double first_low, double first_high, double second_low, double second_high, Visit&& visit
    ) const {
        if (columns_ == 0 || !(first_high >= low_[0] && first_low <= high_[0] &&
                               second_high >= low_[1] && second_low <= high_[1]))
            return;
        // A triangle whose bounds overlap the area ends in a bucket at or
        // after the area's first, as a larger place is never in an earlier
        // bucket, and is listed at most its reach before that, at or before
        // the area's last.
        const std::size_t low_column = bucket(first_low, 0, columns_);
        const std::size_t low_row = bucket(second_low, 1, rows_);
        const std::size_t first_column = low_column - std::min(low_column, listed_reach_[0]);
        const std::size_t first_row = low_row - std::min(low_row, listed_reach_[1]);
        const std::size_t last_column = bucket(first_high, 0, columns_);
        const std::size_t last_row = bucket(second_high, 1, rows_);
        const auto& bounds = memory_->bounds;
        const auto overlapping = [&](uint32_t triangle) {
            const auto& bound = bounds[triangle];
            if (bound[1] >= first_low && bound[0] <= first_high && bound[3] >= second_low &&
                bound[2] <= second_high)
                visit(std::size_t{triangle} * 3);
        };
        const auto& starts = memory_->starts;
        const auto& triangles = memory_->triangles;
        for (std::size_t row = first_row; row <= last_row; ++row) {
            const std::size_t row_start = row * columns_;
            for (std::size_t entry = starts[row_start + first_column];
                 entry < starts[row_start + last_column + 1];
                 ++entry)
                overlapping(triangles[entry]);
        }
        for (const uint32_t triangle : memory_->oversized)
            overlapping(triangle);
    }

    /// Calls visit with the first vertex of each triangle that may lie in an
    /// area along two other axes of the ground plane, once each and in no
    /// set order: at least every triangle whose least and greatest places
    /// along them, each worked out in doubles from its corners and rounded
    /// to a float, overlap the area, so that the caller's own test of those
    /// places finds just the triangles an index along the other axes would.
    ///
    /// @param other the other axes, as places along this index's axes: a
    ///        point at p along the first and q along the second lies at
    ///        other[0] * p + other[1] * q along the other first axis and
    ///        other[2] * p + other[3] * q along the other second
    /// @param first_low the area's least place along the other first axis
    /// @param first_high its greatest place along the other first axis
    /// @param second_low its least place along the other second axis
    /// @param second_high its greatest place along the other second axis
    /// @param visit called with the index of a triangle's first vertex
    template <typename Visit>
    void visit_along(
        const Axes& other,
        double first_low,
        double first_high,
        double second_low,
        double second_high,
        Visit&& visit
    ) const {
        const auto& bounds = memory_->bounds;
        if (bounds.empty())
            return;
        // A corner's place along an other axis is less than the reach times
        // the axis's scale from the origin, and rounds to a float by less
        // than a 2^-24 part of it; the area is widened by a 2^-16 part, which
        // also holds every rounding of the doubles worked out below.
        const std::array<double, 2> slack{
            (std::abs(other[0]) + std::abs(other[1])) * reach_ * rounding_share + least_margin,
            (std::abs(other[2]) + std::abs(other[3])) * reach_ * rounding_share + least_margin
        };
        const std::array<double, 4> area{
            first_low - slack[0],
            first_high + slack[0],
            second_low - slack[1],
            second_high + slack[1]
        };
        // A triangle's places along the other axes lie between those of its
        // bounds' corners, so a triangle whose places overlap the area has
        // bounds whose corners' places overlap it too.
        const auto may_overlap = [&](const std::array<float, 4>& bound) {
            const auto overlaps = [&](double along_first, double along_second, std::size_t axis) {
                const double low = along_first * (along_first < 0 ? bound[1] : bound[0]) +
                                   along_second * (along_second < 0 ? bound[3] : bound[2]);
                const double high = along_first * (along_first < 0 ? bound[0] : bound[1]) +
                                    along_second * (along_second < 0 ? bound[2] : bound[3]);
                return high >= area[axis * 2] && low <= area[axis * 2 + 1];
            };
            return overlaps(other[0], other[1], 0) && overlaps(other[2], other[3], 1);
        };
        // The middle of such a listed triangle's bounds then lies no further
        // outside the area, along each other axis, than half the greatest
        // listed extent reaches along it, and so within the bounds, along
        // this index's axes, of that wider area.
        const std::array<double, 2> half_extent{
            (std::abs(other[0]) * listed_extent_[0] + std::abs(other[1]) * listed_extent_[1]) / 2,
            (std::abs(other[2]) * listed_extent_[0] + std::abs(other[3]) * listed_extent_[1]) / 2
        };
        const std::array<double, 2> area_middle{(area[0] + area[1]) / 2, (area[2] + area[3]) / 2};
        const std::array<double, 2> half{
            (area[1] - area[0]) / 2 + half_extent[0], (area[3] - area[2]) / 2 + half_extent[1]
        };
        const double determinant = other[0] * other[3] - other[1] * other[2];
        const Axes inverse{
            other[3] / determinant,
            -other[1] / determinant,
            -other[2] / determinant,
            other[0] / determinant
        };
        std::array<double, 2> middle{}, spread{};
        for (std::size_t axis = 0; axis < 2; ++axis) {
            const double from_first = inverse[axis * 2] * area_middle[0];
            const double from_second = inverse[axis * 2 + 1] * area_middle[1];
            middle[axis] = from_first + from_second;
            spread[axis] =
                std::abs(inverse[axis * 2]) * half[0] + std::abs(inverse[axis * 2 + 1]) * half[1];
            spread[axis] +=
                (std::abs(from_first) + std::abs(from_second) + spread[axis]) * rounding_share +
                least_margin;
        }
        if (!std::isfinite(middle[0]) || !std::isfinite(middle[1]) || !std::isfinite(spread[0]) ||
            !std::isfinite(spread[1])) {
            for (std::size_t triangle = 0; triangle < bounds.size(); ++triangle)
                if (may_overlap(bounds[triangle]))
                    visit(triangle * 3);
            return;
        }
        const std::array<double, 4> listed{
            middle[0] - spread[0],
            middle[0] + spread[0],
            middle[1] - spread[1],
            middle[1] + spread[1]
        };
        this->visit(listed[0], listed[1], listed[2], listed[3], [&](std::size_t first) {
            if (may_overlap(bounds[first / 3]))
                visit(first);
        });
        // The triangles too large to be listed may lie anywhere; those whose
        // bounds overlap the listed area have been visited already.
        for (const uint32_t triangle : memory_->oversized) {
            const auto& bound = bounds[triangle];
            if (!(bound[1] >= listed[0] && bound[0] <= listed[1] && bound[3] >= listed[2] &&
                  bound[2] <= listed[3]) &&
                may_overlap(bound))
                visit(std::size_t{triangle} * 3);
        }
    }

  private:

    /// The buckets' edge to begin with, along either axis.
    static constexpr double first_edge = 32;
    /// The most buckets an index holds; a wider ground takes larger ones.
    static constexpr std::size_t maximum_buckets = std::size_t{1} << 16;
    /// The most buckets past its own a listed triangle may reach.
    static constexpr std::size_t listed_reach_limit = 15;
    /// The most triangles every query tests rather than listing them, unless
    /// more reach past listed_reach_limit.
    static constexpr std::size_t oversized_limit = 32;
    /// The part of a place's distance from the origin by which visit_along
    /// widens its area, far more than floats and doubles round it by.
    static constexpr double rounding_share = 0x1p-16;
    /// The least distance by which visit_along widens its area.
    static constexpr double least_margin = 0x1p-8;

    /// Finds the bucket that holds a place, never one before a smaller place's.
    ///
    /// @param place a place along an axis
    /// @param axis 0 for the first axis, 1 for the second
    /// @param count the buckets along that axis
    /// @return the bucket holding the place, or the nearest end one
    [[nodiscard]] uint16_t bucket(double place, std::size_t axis, std::size_t count) const {
        const double offset = (place - low_[axis]) * inverse_edge_;
        if (!(offset > 0))
            return 0;
        const double last = static_cast<double>(count - 1);
        return static_cast<uint16_t>(offset < last ? offset : last);
    }

    Axes axes_{};
    GroundIndexMemory* memory_{};
    double reach_{};
    std::array<double, 2> low_{
        std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity()
    };
    std::array<double, 2> high_{
        -std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()
    };
    double edge_{first_edge};
    double inverse_edge_{1 / first_edge};
    std::size_t columns_{};
    std::size_t rows_{};
    /// The most buckets past its own a listed triangle reaches along the
    /// first axis and along the second. Buckets are counted row by row, and
    /// each bucket's triangles are listed in drawing order, a triangle
    /// numbering its first vertex divided by three.
    std::array<std::size_t, 2> listed_reach_{};
    /// The greatest extent of a listed triangle's bounds along the first
    /// axis and along the second.
    std::array<double, 2> listed_extent_{};
};

} // namespace oa::app::renderer_live_scene
