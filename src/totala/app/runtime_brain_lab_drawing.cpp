// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the brains of a Brain Lab match draw with brain.debug, over its
// battlefield: each seat's last brain turn, as the streams read it from the
// turn's brain log. Lines and circles follow the ground, text sits at its
// point, and a mark rings its unit where the frame shows it, while the
// unit's slot still holds it, with its text above. The shapes are drawn
// after the fog, where the order overlays are, so the panels lie over them.
// Nothing here writes the match.

#include "oa/app/runtime.hpp"

#include "brain_lab_state.hpp"
#include "match_models.hpp"
#include "oa/app/brain_lab_streams.hpp"
#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/world.h"
#include "oa/sim/brains/handles.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/ui/hud/order_overlays.hpp"
#include "oa/ui/hud/shared_views.hpp"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace hud = oa::ui::hud;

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
/// The ring of a unit whose type has no footprint, in world units.
constexpr int32_t kLeastMarkRadius = 12;
/// World units of a footprint cell.
constexpr int32_t kFootprintCell = 16;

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

bool Runtime::brain_lab_drawing_shown() const noexcept {
    return brain_lab_running() && brain_lab_->drawing_shown;
}

void Runtime::show_brain_lab_drawing(bool shown) {
    if (!brain_lab_running())
        return;
    brain_lab_->drawing_shown = shown;
}

std::size_t Runtime::draw_brain_lab_drawing(
    oa::present::world_renderer::Surface& destination,
    const oa::present::world_renderer::BattlefieldViewport& viewport
) {
    if (!brain_lab_drawing_shown() || match_ == nullptr)
        return 0;
    const BrainLabState& state = *brain_lab_;
    oa::World& world = match_->state();
    const bool live = live_renderer_active();
    const float scale = live || viewport.scale == 0.0F ? 1.0F : viewport.scale;
    // As thick as the game's one-pixel lines are at the frame's size: one
    // pixel for each 480 rows the window has, with the graphics card, and
    // the view's zoom otherwise.
    const int thickness = live ? std::max(1, static_cast<int>(match_layout_.height) / 480)
                               : std::max(1, static_cast<int>(std::lround(scale)));

    hud::OverlayView view;
    view.camera_x = static_cast<int32_t>(viewport.source_x);
    view.camera_y = static_cast<int32_t>(viewport.source_y);
    if (live) {
        view.projection_user = this;
        view.project = [](void* user, const FixedVec3& point) {
            const auto p = static_cast<Runtime*>(user)->live_project_world(
                static_cast<int32_t>(point.x) / 65536.0F,
                static_cast<int32_t>(point.y) / 65536.0F,
                static_cast<int32_t>(point.z) / 65536.0F
            );
            return hud::ScreenPoint{p.x, p.y};
        };
    }
    // A point of the map, on the ground, where the frame shows it.
    const auto at = [&](FixedVec3 point) {
        const int32_t ground =
            match_->map_height(static_cast<uint32_t>(point.x), static_cast<uint32_t>(point.z));
        point.y = static_cast<int32_t>(static_cast<uint32_t>(ground) << 16);
        const hud::ScreenPoint shown = hud::overlay_project(view, point);
        if (live)
            return oa::present::world_renderer::ScreenPoint{
                shown.x - match_layout_.left, shown.y - match_layout_.top
            };
        return oa::present::world_renderer::ScreenPoint{
            viewport.destination_x +
                static_cast<int32_t>(std::lround((shown.x - hud::kBattlefieldLeft) * scale)),
            viewport.destination_y +
                static_cast<int32_t>(std::lround((shown.y - hud::kBattlefieldTop) * scale))
        };
    };
    // World units as 16.16, held inside the coordinates' range.
    const auto fixed = [](int64_t count) {
        return static_cast<int32_t>(std::clamp<int64_t>(count, INT32_MIN, INT32_MAX));
    };
    const auto whole = [&](int64_t units) { return fixed(units * 65536); };
    // A line between two frame points, as thick as the frame's lines are.
    const auto segment = [&](oa::present::world_renderer::ScreenPoint from,
                             oa::present::world_renderer::ScreenPoint to,
                             const std::array<uint8_t, 3>& colour) {
        const bool across = std::abs(to.x - from.x) >= std::abs(to.y - from.y);
        for (int offset = 0; offset < thickness; ++offset) {
            const int shift = offset - thickness / 2;
            const int dx = across ? 0 : shift;
            const int dy = across ? shift : 0;
            draw_match_line(destination, from.x + dx, from.y + dy, to.x + dx, to.y + dy, colour);
        }
    };
    // A circle on the ground around a point, in world units.
    const auto ring =
        [&](int32_t x, int32_t z, int32_t radius, const std::array<uint8_t, 3>& colour) {
            const int32_t pieces = std::clamp(
                static_cast<int32_t>(2.0 * std::numbers::pi * radius / kCircleStep),
                kLeastCirclePieces,
                kMostPieces
            );
            oa::present::world_renderer::ScreenPoint before{};
            for (int32_t piece = 0; piece <= pieces; ++piece) {
                const double angle = 2.0 * std::numbers::pi * piece / pieces;
                const FixedVec3 edge{
                    fixed(int64_t{x} * 65536 + std::llround(std::sin(angle) * radius * 65536.0)),
                    0,
                    fixed(int64_t{z} * 65536 + std::llround(std::cos(angle) * radius * 65536.0))
                };
                const auto shown = at(edge);
                if (piece > 0)
                    segment(before, shown, colour);
                before = shown;
            }
        };

    struct Label {
        std::string_view text;
        oa::present::world_renderer::ScreenPoint point;
        std::array<uint8_t, 3> colour;
        bool above;
    };

    std::vector<Label> labels;

    std::size_t drawn = 0;
    const std::size_t seats = std::min(state.setup.seats.size(), std::size_t{OA_PLAYER_COUNT});
    for (std::size_t seat = 0; seat < seats; ++seat) {
        if ((state.console_seats & (1U << seat)) == 0)
            continue;
        const BrainLabDrawing& drawing = state.streams.drawing(static_cast<uint8_t>(seat));
        if (drawing.shapes.empty())
            continue;
        const auto seat_colour =
            palette_rgb(hud::player_dot_color(world, static_cast<uint8_t>(seat)));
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
                auto before = at({whole(shape.x), 0, whole(shape.z)});
                for (int32_t piece = 1; piece <= pieces; ++piece) {
                    const FixedVec3 point{
                        fixed(int64_t{shape.x} * 65536 + dx * 65536 * piece / pieces),
                        0,
                        fixed(int64_t{shape.z} * 65536 + dz * 65536 * piece / pieces)
                    };
                    const auto shown = at(point);
                    segment(before, shown, colour);
                    before = shown;
                }
                break;
            }
            case BrainLabShapeKind::circle:
                ring(shape.x, shape.z, shape.radius, colour);
                break;
            case BrainLabShapeKind::text:
                labels.push_back(
                    {shape.text, at({whole(shape.x), 0, whole(shape.z)}), colour, false}
                );
                break;
            case BrainLabShapeKind::mark: {
                // While the handle's slot still holds its unit, at the
                // place the frame shows it.
                if (!oa::sim::brains::unit_current(*match_, {shape.unit, shape.generation}))
                    continue;
                const oa::Unit* unit = oa::world_unit_at(&world, shape.unit);
                if (unit == nullptr)
                    continue;
                int32_t radius = kLeastMarkRadius;
                if (unit->type_index != 0 && unit->type_index < world.unit_def_count) {
                    const oa::UnitDef& type = world.unit_defs[unit->type_index];
                    radius = std::max(
                        radius,
                        static_cast<int32_t>(std::max(type.footprint_x, type.footprint_z)) *
                                kFootprintCell / 2 +
                            kMarkMargin
                    );
                }
                const FixedVec3 place = shown_unit_position(match_models(), world, shape.unit);
                const int32_t x = place.x >> 16;
                const int32_t z = place.z >> 16;
                ring(x, z, radius, colour);
                if (!shape.text.empty())
                    labels.push_back(
                        {shape.text, at({whole(x), 0, whole(z - radius)}), colour, true}
                    );
                break;
            }
            }
            ++drawn;
        }
    }

    if (!labels.empty()) {
        const oa::formats::fnt::Font* font = match_label_font();
        if (font != nullptr) {
            renderer::Surface text{
                destination.width, destination.height, std::move(destination.rgb)
            };
            auto* const kept_target = overlay_target_;
            overlay_target_ = &text;
            for (const Label& label : labels) {
                const int width = match_text_width(*font, label.text, thickness);
                const int height = static_cast<int>(font->nominal_height) * thickness;
                const int left = label.point.x - width / 2;
                const int top = label.above ? label.point.y - height - thickness * 2
                                            : label.point.y - height / 2;
                paint_text(*font, left, top, label.text, label.colour, thickness);
            }
            overlay_target_ = kept_target;
            destination.rgb = std::move(text.rgb);
        }
    }
    return drawn;
}

} // namespace oa::app
