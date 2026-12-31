// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the brains of a Brain Lab match draw with brain.debug, over its
// battlefield: each seat's last brain turn, as the streams read it from the
// turn's brain log. Lines and circles follow the ground, text sits at its
// point, and a mark rings its unit where the frame shows it, while the
// unit's slot still holds it, with its text above. The shapes are drawn
// after the fog, where the order overlays are, so the panels lie over them.
// Nothing here writes the match.

#include "oa/app/brain_lab_desk.hpp"

#include "oa/app/brain_lab/streams.hpp"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <string_view>
#include <vector>

namespace oa::app {
namespace {

/// World units between the points a line is laid on the ground by.
constexpr int32_t kLineStep = 16;
/// The most pieces one line or one circle is drawn in.
constexpr int32_t kMostPieces = 256;
/// The fewest pieces a circle is drawn in.
constexpr int32_t kLeastCirclePieces = 12;
/// World units of a circle's edge one piece covers.
constexpr int32_t kCircleStep = 8;
/// World units a mark's ring lies outside the unit's footprint.
constexpr int32_t kMarkMargin = 6;
/// The smallest ring a mark draws, in world units.
constexpr int32_t kLeastMarkRadius = 12;

/// Returns a 0xRRGGBB colour's bytes.
///
/// @param rgb the colour
/// @return red, green and blue
std::array<uint8_t, 3> colour_bytes(uint32_t rgb) {
    return {
        static_cast<uint8_t>((rgb >> 16) & 0xffU),
        static_cast<uint8_t>((rgb >> 8) & 0xffU),
        static_cast<uint8_t>(rgb & 0xffU)
    };
}

} // namespace

std::size_t BrainLabDesk::draw(const BrainLabCanvas& canvas) const {
    if (!drawing_shown())
        return 0;
    // World units as 16.16, held inside the coordinates' range.
    const auto fixed = [](int64_t count) {
        return static_cast<int32_t>(std::clamp<int64_t>(count, INT32_MIN, INT32_MAX));
    };
    const auto whole = [&](int64_t units) { return fixed(units * 65536); };
    // A point of the ground, where the frame shows it.
    const auto at = [&](int32_t x, int32_t z) { return canvas.place(canvas.context, x, z); };
    // A line between two frame points, as thick as the frame's lines are.
    const auto segment = [&](BrainLabScreenPoint from,
                             BrainLabScreenPoint to,
                             const std::array<uint8_t, 3>& colour) {
        const bool across = std::abs(to.x - from.x) >= std::abs(to.y - from.y);
        for (int32_t offset = 0; offset < canvas.thickness; ++offset) {
            const int32_t shift = offset - canvas.thickness / 2;
            const int32_t dx = across ? 0 : shift;
            const int32_t dy = across ? shift : 0;
            canvas.line(canvas.context, {from.x + dx, from.y + dy}, {to.x + dx, to.y + dy}, colour);
        }
    };
    // A circle on the ground around a point, in world units.
    const auto ring = [&](
                          int32_t x, int32_t z, int32_t radius, const std::array<uint8_t, 3>& colour
                      ) {
        const int32_t pieces = std::clamp(
            static_cast<int32_t>(2.0 * std::numbers::pi * radius / kCircleStep),
            kLeastCirclePieces,
            kMostPieces
        );
        BrainLabScreenPoint before{};
        for (int32_t piece = 0; piece <= pieces; ++piece) {
            const double angle = 2.0 * std::numbers::pi * piece / pieces;
            const BrainLabScreenPoint shown =
                at(fixed(int64_t{x} * 65536 + std::llround(std::sin(angle) * radius * 65536.0)),
                   fixed(int64_t{z} * 65536 + std::llround(std::cos(angle) * radius * 65536.0)));
            if (piece > 0)
                segment(before, shown, colour);
            before = shown;
        }
    };

    /// A text drawn once every shape is, so none covers it.
    struct Label {
        std::string_view text{};         ///< the text
        BrainLabScreenPoint point{};     ///< the point it sits at
        std::array<uint8_t, 3> colour{}; ///< its colour
        bool above{};                    ///< it stands over the point, not on it
    };

    std::vector<Label> labels;

    std::size_t drawn = 0;
    const std::size_t seats = std::min(state_.setup.seats.size(), brain_lab_stream_seats);
    for (std::size_t seat = 0; seat < seats; ++seat) {
        if ((state_.console_seats & (1U << seat)) == 0)
            continue;
        const BrainLabDrawing& drawing = state_.streams.drawing(static_cast<uint8_t>(seat));
        if (drawing.shapes.empty())
            continue;
        const std::array<uint8_t, 3> seat_colour =
            hooks_.face(hooks_.context, static_cast<uint8_t>(seat)).colour;
        for (const BrainLabShape& shape : drawing.shapes) {
            const auto colour = shape.seat_colour ? seat_colour : colour_bytes(shape.colour);
            switch (shape.kind) {
            case BrainLabShapeKind::line: {
                // Laid on the ground every kLineStep world units.
                const int64_t dx = int64_t{shape.to_x} - shape.x;
                const int64_t dz = int64_t{shape.to_z} - shape.z;
                const int64_t length = std::max(std::abs(dx), std::abs(dz));
                const auto pieces = static_cast<int32_t>(
                    std::clamp<int64_t>((length + kLineStep - 1) / kLineStep, 1, kMostPieces)
                );
                BrainLabScreenPoint before = at(whole(shape.x), whole(shape.z));
                for (int32_t piece = 1; piece <= pieces; ++piece) {
                    const BrainLabScreenPoint shown =
                        at(fixed(int64_t{shape.x} * 65536 + dx * 65536 * piece / pieces),
                           fixed(int64_t{shape.z} * 65536 + dz * 65536 * piece / pieces));
                    segment(before, shown, colour);
                    before = shown;
                }
                break;
            }
            case BrainLabShapeKind::circle:
                ring(shape.x, shape.z, shape.radius, colour);
                break;
            case BrainLabShapeKind::text:
                labels.push_back({shape.text, at(whole(shape.x), whole(shape.z)), colour, false});
                break;
            case BrainLabShapeKind::mark: {
                // While the handle's slot still holds its unit, at the
                // place the frame shows it.
                BrainLabMarked unit;
                if (!hooks_.marked(hooks_.context, shape.unit, shape.generation, unit))
                    continue;
                const int32_t radius = std::max(kLeastMarkRadius, unit.radius + kMarkMargin);
                ring(unit.x, unit.z, radius, colour);
                if (!shape.text.empty())
                    labels.push_back(
                        {shape.text, at(whole(unit.x), whole(unit.z - radius)), colour, true}
                    );
                break;
            }
            }
            ++drawn;
        }
    }

    if (canvas.measure == nullptr || canvas.text == nullptr)
        return drawn;
    for (const Label& label : labels) {
        const std::array<int32_t, 2> size = canvas.measure(canvas.context, label.text);
        const int32_t left = label.point.x - size[0] / 2;
        const int32_t top = label.above ? label.point.y - size[1] - canvas.thickness * 2
                                        : label.point.y - size[1] / 2;
        canvas.text(canvas.context, left, top, label.text, label.colour);
    }
    return drawn;
}

} // namespace oa::app
