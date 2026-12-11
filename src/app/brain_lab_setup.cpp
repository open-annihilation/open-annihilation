// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/brain_lab_setup.hpp"

#include "oa/ui/kit/chrome.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/mini_window.hpp"
#include "oa/ui/map_previews/map_previews.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app::brain_lab_setup {
namespace {

namespace kit = oa::ui::kit;
namespace previews = oa::ui::map_previews;

/// The preview's points to one side of a faint mark.
constexpr int32_t kFaintDivisor = 36;
/// A faint mark's least side, in points.
constexpr int32_t kLeastFaint = 4;
/// A faint mark's opacity in the colour of the seat that plays it, in 256ths.
constexpr uint32_t kSeatFaintOpacity = 176;
/// A faint mark's opacity in the text colour, in 256ths.
constexpr uint32_t kPlainFaintOpacity = 120;
/// The opacity of the dark edge round a faint mark, in 256ths, which keeps
/// it seen on light ground.
constexpr uint32_t kFaintEdgeOpacity = 128;

/// Returns a faint mark's side for a preview.
///
/// @param side the preview's side, in points
/// @return the mark's side, in points
int32_t faint_side(int32_t side) noexcept {
    return std::max(side / kFaintDivisor, kLeastFaint);
}

/// Returns a square of a side round a point, held inside a rectangle.
///
/// @param centre the point
/// @param side the square's side, in points
/// @param inside the rectangle it stays in
/// @return the square
kit::Rect square_round(kit::Point centre, int32_t side, const kit::Rect& inside) noexcept {
    kit::Rect square{centre.x - side / 2, centre.y - side / 2, side, side};
    square.x = std::clamp(square.x, inside.x, inside.x + std::max(inside.width - side, 0));
    square.y = std::clamp(square.y, inside.y, inside.y + std::max(inside.height - side, 0));
    return square;
}

/// Returns a rectangle grown by a margin on every side.
///
/// @param rect the rectangle
/// @param margin the margin, in points
/// @return the grown rectangle
kit::Rect grown(const kit::Rect& rect, int32_t margin) noexcept {
    return {rect.x - margin, rect.y - margin, rect.width + 2 * margin, rect.height + 2 * margin};
}

/// Returns how tall the map's column is: the preview, its name, its facts,
/// the start positions' lines and Choose map, with a gap after the preview
/// and before the button.
///
/// @param metrics the class's metrics
/// @param side the preview's side
/// @return the height, in points
int32_t column_height(const kit::Metrics& metrics, int32_t side) noexcept {
    return side + metrics.button_gap + metrics.regular_line + metrics.small_line +
           static_cast<int32_t>(start_lines) * metrics.small_line + metrics.button_gap +
           metrics.button_height;
}

/// Returns how tall the seats are: the seat count's row and one row a seat.
///
/// @param metrics the class's metrics
/// @param seats the seats
/// @return the height, in points
int32_t seats_height(const kit::Metrics& metrics, std::size_t seats) noexcept {
    return (1 + static_cast<int32_t>(seats)) * (metrics.button_height + metrics.button_gap);
}

} // namespace

std::optional<SeatControl> seat_of(kit::ControlId control) noexcept {
    if (control < seat_controls)
        return std::nullopt;
    const int32_t offset = control - seat_controls;
    SeatControl found;
    found.seat = static_cast<std::size_t>(offset / seat_parts);
    found.part = static_cast<SeatPart>(offset % seat_parts);
    return found;
}

std::optional<std::size_t>
pointed_seat(const kit::Interaction& interaction, std::size_t seats) noexcept {
    for (const kit::ControlId control :
         {interaction.hovered,
          kit::focus_ring_visible(interaction) ? interaction.focused : kit::no_control}) {
        if (const std::optional<SeatControl> found = seat_of(control); found && found->seat < seats)
            return found->seat;
    }
    return std::nullopt;
}

std::optional<std::size_t> seat_start(std::span<const Start> starts, std::size_t seat) noexcept {
    for (std::size_t place = 0; place < starts.size(); ++place)
        if (starts[place].index >= 0 && static_cast<std::size_t>(starts[place].index) == seat)
            return place;
    return std::nullopt;
}

kit::Rect map_area(const kit::Rect& square, int32_t squares_wide, int32_t squares_high) noexcept {
    if (squares_wide <= 0 || squares_high <= 0)
        return square;
    kit::Rect area = square;
    if (squares_wide >= squares_high)
        area.height = static_cast<int32_t>(
            std::max<int64_t>(1, static_cast<int64_t>(square.height) * squares_high / squares_wide)
        );
    else
        area.width = static_cast<int32_t>(
            std::max<int64_t>(1, static_cast<int64_t>(square.width) * squares_wide / squares_high)
        );
    area.x = square.x + (square.width - area.width) / 2;
    area.y = square.y + (square.height - area.height) / 2;
    return area;
}

kit::Point start_point(
    const kit::Rect& area, int32_t squares_wide, int32_t squares_high, int32_t x, int32_t z
) noexcept {
    const int64_t shown_wide =
        static_cast<int64_t>(squares_wide) * previews::world_pixels_per_square -
        previews::minimap_right_margin;
    const int64_t shown_high =
        static_cast<int64_t>(squares_high) * previews::world_pixels_per_square -
        previews::minimap_bottom_margin;
    // A map too small for the margins shows all of itself, as its thumbnail does.
    const int64_t wide = shown_wide > 0 ? shown_wide
                                        : static_cast<int64_t>(std::max(squares_wide, 1)) *
                                              previews::world_pixels_per_square;
    const int64_t high = shown_high > 0 ? shown_high
                                        : static_cast<int64_t>(std::max(squares_high, 1)) *
                                              previews::world_pixels_per_square;
    const int64_t east = std::clamp<int64_t>(x, 0, wide - 1);
    const int64_t south = std::clamp<int64_t>(z, 0, high - 1);
    return {
        area.x + static_cast<int32_t>(east * area.width / wide),
        area.y + static_cast<int32_t>(south * area.height / high),
    };
}

std::vector<StartMark> start_marks(
    const MapView& map,
    std::span<const SeatView> seats,
    std::optional<std::size_t> pointed,
    const kit::Rect& square
) {
    std::vector<StartMark> marks;
    if (map.squares_wide <= 0 || map.squares_high <= 0 || square.width <= 0)
        return marks;
    const kit::Rect area = map_area(square, map.squares_wide, map.squares_high);
    const int32_t faint = faint_side(square.width);
    const auto centre_of = [&](const Start& start) {
        return start_point(area, map.squares_wide, map.squares_high, start.x, start.z);
    };
    for (std::size_t place = 0; place < map.starts.size(); ++place) {
        const Start& start = map.starts[place];
        StartMark mark;
        mark.rect = square_round(centre_of(start), faint, square);
        mark.colour = kit::colour::text;
        if (!map.random && start.index >= 0 &&
            static_cast<std::size_t>(start.index) < seats.size() &&
            seats[static_cast<std::size_t>(start.index)].placed) {
            mark.colour = seats[static_cast<std::size_t>(start.index)].colour;
            mark.seat_colour = true;
        }
        mark.start = place;
        marks.push_back(mark);
    }
    if (!pointed || *pointed >= seats.size() || !seats[*pointed].placed)
        return marks;
    const kit::Colour colour = seats[*pointed].colour;
    if (map.random) {
        for (std::size_t place = 0; place < map.starts.size(); ++place) {
            StartMark mark;
            mark.rect = square_round(centre_of(map.starts[place]), 2 * faint + 2, square);
            mark.colour = colour;
            mark.kind = MarkKind::ring;
            mark.start = place;
            marks.push_back(mark);
        }
    } else if (const std::optional<std::size_t> own = seat_start(map.starts, *pointed)) {
        StartMark mark;
        mark.rect = square_round(centre_of(map.starts[*own]), 2 * faint, square);
        mark.colour = colour;
        mark.kind = MarkKind::seat;
        mark.start = *own;
        marks.push_back(mark);
    }
    return marks;
}

int32_t preview_side(int32_t width) noexcept {
    return std::clamp(width * preview_tenths / 10, least_preview, most_preview);
}

kit::Point window_size(const kit::Frame& frame, std::size_t seats) noexcept {
    const kit::Metrics& compact = kit::compact_metrics;
    const kit::Metrics& metrics = kit::metrics_of(frame.size_class);
    kit::Point size{metrics.dialog_width, 0};
    if (frame.area.width > 0)
        size.x = std::min(size.x, frame.area.width);
    const int32_t body =
        std::max(column_height(metrics, preview_side(size.x)), seats_height(metrics, seats));
    size.y = compact.edge + compact.header_height + 1 + metrics.padding + body + metrics.padding +
             2 * metrics.regular_line + compact.footer_height + compact.edge;
    if (frame.area.height > 0)
        size.y = std::min(size.y, frame.area.height);
    return size;
}

kit::DisplayList lay_out(
    const View& view,
    const Words& words,
    const kit::Interaction& interaction,
    const kit::Frame& frame,
    const kit::Fonts& fonts
) {
    const kit::Metrics& compact = kit::compact_metrics;
    const kit::Metrics& metrics = kit::metrics_of(frame.size_class);
    const kit::Point size = window_size(frame, view.seats.size());
    kit::DisplayList list;
    std::vector<kit::ControlId> order;

    const auto measure_in = [&](kit::FontRole role) {
        return [&fonts, role](std::string_view part) { return kit::text_width(fonts, role, part); };
    };
    const auto text = [&](kit::FontRole role,
                          std::string_view shown,
                          const kit::Rect& box,
                          kit::Align align,
                          kit::Colour ink) {
        if (shown.empty() || box.width <= 0 || box.height <= 0)
            return;
        kit::Item& item = list.items.emplace_back();
        item.role = kit::Role::text;
        item.rect = box;
        item.text = kit::fit(shown, box.width, measure_in(role));
        item.font = role;
        item.align = align;
        item.colour = ink;
    };
    const auto area = [&](kit::ControlId id,
                          const kit::Rect& rect,
                          std::string name,
                          std::string read,
                          bool takes_press) {
        kit::Control control;
        control.id = id;
        control.rect = rect;
        control.enabled = takes_press;
        control.focusable = false;
        control.name = std::move(name);
        control.kind = kit::ControlKind::area;
        control.text = std::move(read);
        list.controls.push_back(std::move(control));
    };
    const auto button = [&](kit::ControlId id,
                            const kit::Rect& rect,
                            std::string caption,
                            kit::ButtonStyle style,
                            kit::ButtonMark mark,
                            bool enabled,
                            std::string name,
                            std::string read) {
        kit::ButtonLook look;
        // The caption is cut to the button; automation reads it whole.
        const std::string whole = read.empty() ? caption : read;
        look.caption =
            caption.empty()
                ? std::string()
                : kit::fit(
                      caption, rect.width - 2 * metrics.button_gap, measure_in(kit::FontRole::small)
                  );
        look.style = style;
        look.mark = mark;
        look.enabled = enabled;
        look.hovered = enabled && interaction.hovered == id;
        look.held = look.hovered && interaction.pressed == id;
        kit::add_button(list, rect, look, id, std::move(name));
        list.controls.back().enabled = enabled;
        if (!whole.empty())
            list.controls.back().text = whole;
        if (enabled)
            order.push_back(id);
    };
    const auto caption_width = [&](std::string_view caption) {
        return std::max(
            kit::text_width(fonts, kit::FontRole::small, caption) + 2 * metrics.padding,
            metrics.button_width
        );
    };
    const std::string name_prefix(screen_name);

    // The header and its close mark.
    const int32_t right_inset = compact.button_height + compact.header_gap;
    kit::HeaderLook header;
    header.width = size.x;
    header.tracking = compact.heading_tracking;
    header.right_inset = right_inset;
    header.mark = true;
    // A window's title in tracked capitals, as Settings' and the Library's are.
    header.title = kit::mini_capitals(words.title);
    header.title_width =
        kit::tracked_width(fonts, kit::FontRole::regular, header.title, header.tracking);
    header.version = words.context;
    header.version_width = kit::text_width(fonts, kit::FontRole::small, header.version);
    const int32_t header_rule = compact.edge + compact.header_height;
    kit::Item& band = list.items.emplace_back();
    band.role = kit::Role::header;
    band.rect = {0, 0, size.x, header_rule + 1};
    band.look = std::move(header);

    const int32_t left = metrics.padding;
    const int32_t right = size.x - metrics.padding;
    const int32_t row_height = metrics.button_height;
    const int32_t row_step = row_height + metrics.button_gap;
    const int32_t body_top = header_rule + 1 + metrics.padding;
    const int32_t side = preview_side(size.x);
    const int32_t column_left = right - side;
    const int32_t seats_right = column_left - metrics.padding;
    const std::optional<std::size_t> pointed = pointed_seat(interaction, view.seats.size());

    // The map's column: the preview and its marks, the name, the facts, the
    // start positions' line and Choose map.
    int32_t top = body_top;
    const kit::Rect square{column_left, top, side, side};
    if (oa::ui::frontend_renderer::picture_drawable(view.map.picture)) {
        kit::Item& picture = list.items.emplace_back();
        picture.role = kit::Role::picture;
        picture.rect = square;
        picture.look = kit::PictureLook{view.map.picture};
    } else {
        kit::Item& well = list.items.emplace_back();
        well.role = kit::Role::fill;
        well.rect = square;
        well.colour = kit::colour::well;
        text(
            kit::FontRole::small,
            view.map.placeholder,
            {square.x,
             square.y + (square.height - metrics.small_line) / 2,
             square.width,
             metrics.small_line},
            kit::Align::centre,
            kit::colour::hint
        );
    }
    // The marks keep inside the preview, their edges and rings too.
    const std::size_t first_mark = list.items.size();
    for (const StartMark& mark : start_marks(view.map, view.seats, pointed, square)) {
        switch (mark.kind) {
        case MarkKind::faint: {
            kit::Item& halo = list.items.emplace_back();
            halo.role = kit::Role::blend;
            halo.rect = grown(mark.rect, 1);
            halo.colour = kit::colour::edge_dark;
            halo.opacity = kFaintEdgeOpacity;
            kit::Item& item = list.items.emplace_back();
            item.role = kit::Role::blend;
            item.rect = mark.rect;
            item.colour = mark.colour;
            item.opacity = mark.seat_colour ? kSeatFaintOpacity : kPlainFaintOpacity;
            break;
        }
        case MarkKind::seat: {
            // The seat's colour, a dark edge and a light ring round it, so it
            // shows on any ground.
            kit::Item& ring = list.items.emplace_back();
            ring.role = kit::Role::outline;
            ring.rect = grown(mark.rect, 2);
            ring.colour = kit::colour::text;
            kit::Item& edge = list.items.emplace_back();
            edge.role = kit::Role::outline;
            edge.rect = grown(mark.rect, 1);
            edge.colour = kit::colour::edge_dark;
            kit::Item& dot = list.items.emplace_back();
            dot.role = kit::Role::fill;
            dot.rect = mark.rect;
            dot.colour = mark.colour;
            break;
        }
        case MarkKind::ring: {
            kit::Item& edge = list.items.emplace_back();
            edge.role = kit::Role::outline;
            edge.rect = grown(mark.rect, 1);
            edge.colour = kit::colour::edge_dark;
            kit::Item& ring = list.items.emplace_back();
            ring.role = kit::Role::outline;
            ring.rect = mark.rect;
            ring.colour = mark.colour;
            break;
        }
        }
    }
    for (std::size_t marked = first_mark; marked < list.items.size(); ++marked)
        list.items[marked].clip = square;
    kit::Item& frame_edge = list.items.emplace_back();
    frame_edge.role = kit::Role::outline;
    frame_edge.rect = square;
    frame_edge.colour = kit::colour::control_border;
    area(map_preview, square, name_prefix + ".map", view.map.title, true);
    top += side + metrics.button_gap;
    text(
        kit::FontRole::regular,
        view.map.title,
        {column_left, top, side, metrics.regular_line},
        kit::Align::left,
        kit::colour::text
    );
    top += metrics.regular_line;
    text(
        kit::FontRole::small,
        view.map.facts,
        {column_left, top, side, metrics.small_line},
        kit::Align::left,
        kit::colour::text_secondary
    );
    top += metrics.small_line;
    // The start positions' line: the pointed seat's position, or what the
    // map's positions are.
    std::string start_line = view.map.start_line;
    kit::Colour start_ink = kit::colour::hint;
    if (pointed) {
        start_line = view.seats[*pointed].start_line;
        start_ink = view.seats[*pointed].placed ? kit::colour::text_secondary : kit::colour::lock;
    }
    const kit::Rect start_box{
        column_left, top, side, static_cast<int32_t>(start_lines) * metrics.small_line
    };
    kit::WrapRules rules;
    rules.most_lines = start_lines;
    rules.shorten_last = [&](std::string_view last) {
        return kit::fit(last, side, measure_in(kit::FontRole::small));
    };
    const std::vector<std::string> lines =
        kit::wrap(start_line, side, measure_in(kit::FontRole::small), rules);
    for (std::size_t line = 0; line < lines.size(); ++line)
        text(
            kit::FontRole::small,
            lines[line],
            {column_left,
             top + static_cast<int32_t>(line) * metrics.small_line,
             side,
             metrics.small_line},
            kit::Align::left,
            start_ink
        );
    if (!start_line.empty())
        area(start_text, start_box, name_prefix + ".map.starts", start_line, false);
    top += start_box.height + metrics.button_gap;
    button(
        choose_map,
        {column_left, top, side, row_height},
        words.choose_map,
        kit::ButtonStyle::plain,
        kit::ButtonMark::none,
        true,
        name_prefix + ".map.choose",
        {}
    );

    // The seat count: fewer, the count, more.
    top = body_top;
    int32_t label_width = kit::text_width(fonts, kit::FontRole::regular, words.seats);
    for (const SeatView& seat : view.seats)
        label_width =
            std::max(label_width, kit::text_width(fonts, kit::FontRole::regular, seat.label));
    const int32_t field = left + label_width + metrics.padding;
    text(
        kit::FontRole::regular,
        words.seats,
        {left, top, label_width, row_height},
        kit::Align::left,
        kit::colour::text_secondary
    );
    button(
        seats_fewer,
        {field, top, row_height, row_height},
        "-",
        kit::ButtonStyle::plain,
        kit::ButtonMark::none,
        view.fewer,
        name_prefix + ".seats.fewer",
        words.fewer
    );
    const int32_t count_width = 2 * row_height;
    const kit::Rect count_box{
        field + row_height + metrics.button_gap, top, count_width, row_height
    };
    text(kit::FontRole::regular, view.seat_count, count_box, kit::Align::centre, kit::colour::text);
    area(seats_text, count_box, name_prefix + ".seats", view.seat_count, false);
    button(
        seats_more,
        {count_box.x + count_width + metrics.button_gap, top, row_height, row_height},
        "+",
        kit::ButtonStyle::plain,
        kit::ButtonMark::none,
        view.more,
        name_prefix + ".seats.more",
        words.more
    );
    top += row_step;

    // One row a seat: its label, its player, its side and its team.
    int32_t side_width = metrics.button_width;
    int32_t team_width = caption_width(words.least_team);
    for (const SeatView& seat : view.seats) {
        side_width = std::max(side_width, caption_width(seat.side));
        team_width = std::max(team_width, caption_width(seat.team));
    }
    const int32_t player_width =
        std::max(seats_right - field - side_width - team_width - 2 * metrics.button_gap, 1);
    for (std::size_t seat = 0; seat < view.seats.size(); ++seat) {
        const SeatView& shown = view.seats[seat];
        const std::string seat_name = name_prefix + ".seat." + std::to_string(seat + 1);
        const kit::Rect label_box{left, top, label_width, row_height};
        const bool marked = pointed && *pointed == seat;
        text(
            kit::FontRole::regular,
            shown.label,
            label_box,
            kit::Align::left,
            !shown.placed ? kit::colour::lock
            : marked      ? kit::colour::text
                          : kit::colour::text_secondary
        );
        if (marked) {
            // The pointed seat's colour beside its label, as on the preview.
            const int32_t swatch = std::max(metrics.button_gap - 1, 2);
            kit::Item& item = list.items.emplace_back();
            item.role = kit::Role::fill;
            item.rect = {left - swatch - 2, top + 2, swatch, row_height - 4};
            item.colour = shown.colour;
        }
        area(
            seat_control(seat, SeatPart::label),
            label_box,
            seat_name,
            shown.start_line.empty() ? shown.label : shown.start_line,
            true
        );
        button(
            seat_control(seat, SeatPart::player),
            {field, top, player_width, row_height},
            shown.player,
            kit::ButtonStyle::plain,
            kit::ButtonMark::none,
            true,
            seat_name + ".player",
            {}
        );
        button(
            seat_control(seat, SeatPart::side),
            {field + player_width + metrics.button_gap, top, side_width, row_height},
            shown.side,
            kit::ButtonStyle::plain,
            kit::ButtonMark::none,
            true,
            seat_name + ".side",
            {}
        );
        button(
            seat_control(seat, SeatPart::team),
            {seats_right - team_width, top, team_width, row_height},
            shown.team,
            kit::ButtonStyle::plain,
            kit::ButtonMark::none,
            true,
            seat_name + ".team",
            {}
        );
        top += row_step;
    }

    // Why START is off, or what the watcher's keys are, under both columns.
    const int32_t body =
        std::max(column_height(metrics, side), seats_height(metrics, view.seats.size()));
    const kit::Rect line_box{
        left, body_top + body + metrics.button_gap, right - left, 2 * metrics.regular_line
    };
    const std::string& line = view.problem.empty() ? words.view_keys : view.problem;
    text(
        kit::FontRole::small,
        line,
        line_box,
        kit::Align::left,
        view.problem.empty() ? kit::colour::hint : kit::colour::lock
    );
    if (!view.problem.empty())
        area(problem_text, line_box, name_prefix + ".problem", view.problem, false);

    // The footer: a rule, then Cancel and Start at the right.
    const int32_t footer_top = size.y - compact.edge - compact.footer_height;
    kit::Item& rule = list.items.emplace_back();
    rule.role = kit::Role::rule;
    rule.rect = {0, footer_top, size.x, 1};
    rule.colour = kit::colour::rule;
    const int32_t button_top = footer_top + (compact.footer_height - row_height) / 2;
    const int32_t start_width = caption_width(words.start);
    const int32_t cancel_width = caption_width(words.cancel);
    button(
        cancel_button,
        {right - start_width - metrics.button_gap - cancel_width,
         button_top,
         cancel_width,
         row_height},
        words.cancel,
        kit::ButtonStyle::plain,
        kit::ButtonMark::none,
        true,
        name_prefix + ".cancel",
        {}
    );
    button(
        start_button,
        {right - start_width, button_top, start_width, row_height},
        words.start,
        kit::ButtonStyle::accent,
        kit::ButtonMark::none,
        view.problem.empty(),
        name_prefix + ".start",
        {}
    );
    const int32_t mark_side = compact.button_height;
    button(
        close_mark,
        {size.x - compact.edge - compact.padding - mark_side,
         compact.edge + (compact.header_height - mark_side) / 2,
         mark_side,
         mark_side},
        {},
        kit::ButtonStyle::quiet,
        kit::ButtonMark::close,
        true,
        name_prefix + ".close",
        words.close
    );
    list.tab_order = std::move(order);
    return list;
}

} // namespace oa::app::brain_lab_setup
