// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Whose view a running match shows, and the panels a profile's visual rules
// add to it: the resource panel and the clock, wind and tidal line
// (ui.resource-panel), and the other players' camera rectangles on the
// minimap (ui.camera-sharing).

#include "oa/app/runtime.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/ui/console/game_fields.hpp"
#include "oa/ui/display_layout.hpp"
#include "oa/ui/hud/kill_board.hpp"
#include "oa/ui/hud/resource_bar.hpp"
#include "oa/ui/hud/resource_panel.hpp"
#include "oa/ui/hud/shared_views.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string_view>

namespace oa::app {
namespace {

namespace console = oa::ui::console;
namespace hud = oa::ui::hud;

/// Palette index of the top bar line's labels, the wind's range and the
/// time: a light grey.
constexpr uint8_t kClockLineGrey = 0x55;
/// Source pixels between a replay's stats panel and the overlays' area's top
/// and right edges, and the playback bar under it.
constexpr int32_t kReplayPanelMargin = 6;

/// A wind generator's output, from the unit type the game's own wind
/// generator names; kDefaultWindGenerator without it.
int32_t wind_generator_output(const oa::World& world) {
    for (uint32_t index = 0; index < world.unit_def_count; ++index) {
        const auto& def = world.unit_defs[index];
        if (std::strncmp(def.unit_name, "ARMWIN", sizeof def.unit_name) == 0) {
            const auto output = static_cast<int32_t>(def.wind_generator);
            return output != 0 ? output : hud::kDefaultWindGenerator;
        }
    }
    return hud::kDefaultWindGenerator;
}

/// ui.resource-panel's clock line as written now.
struct ClockLines {
    char time[64]{};
    char wind[64]{};
    char tidal[64]{};
    /// The wind's readout with its amount at the map's most, which no
    /// amount the match reaches has more figures than.
    hud::WindReadout widest_wind{};
};

/// What each row of the resource panel shows.
///
/// @param rules ui.resource-panel
/// @return the style
hud::ResourcePanelStyle panel_style(const oa::data::mod_profile::UiResourcePanel& rules) noexcept {
    return rules.enabled && rules.style == oa::data::mod_profile::UiResourcePanelStyle::enhanced
               ? hud::ResourcePanelStyle::enhanced
               : hud::ResourcePanelStyle::classic;
}

/// How the resource panel's background is drawn.
///
/// @param chosen the options dialog's "Resource bar background"
/// @return the background
hud::ResourcePanelBackground panel_background(view_rules::PanelBackground chosen) noexcept {
    switch (chosen) {
    case view_rules::PanelBackground::none:
        return hud::ResourcePanelBackground::none;
    case view_rules::PanelBackground::solid:
        return hud::ResourcePanelBackground::solid;
    case view_rules::PanelBackground::text:
        break;
    }
    return hud::ResourcePanelBackground::text;
}

/// Writes ui.resource-panel's game time, wind and tidal strength lines.
///
/// @param match the running match
/// @param watching whether the local player watches, who sees only the
///        wind's range
/// @return the lines
ClockLines format_clock_lines(const oa::sim::match_runtime::Match& match, bool watching) {
    const auto& world = match.state();
    const auto& wind = match.environment_wind();
    const auto readout = hud::wind_readout(
        wind.strength,
        wind.minimum_strength,
        wind.maximum_strength,
        wind.strength_divisor,
        wind_generator_output(world)
    );
    ClockLines lines{};
    hud::format_game_time(lines.time, sizeof lines.time, world.game.tick);
    hud::format_wind(lines.wind, sizeof lines.wind, readout, watching);
    hud::format_tidal(lines.tidal, sizeof lines.tidal, world.game.tidal_strength);
    lines.widest_wind = hud::WindReadout{readout.maximum, readout.minimum, readout.maximum};
    return lines;
}

} // namespace

void Runtime::draw_shared_camera_rectangles() {
    if (!match_ || !ui_rules().camera_sharing.enabled)
        return;
    const auto& world = match_->state();
    const auto& game = world.game;
    if (game.radar_width <= 0 || game.radar_height <= 0 || game.map_pixel_width <= 0 ||
        game.map_pixel_height <= 0)
        return;
    hud::MinimapFrame frame{};
    frame.left = game.radar_offset_x;
    frame.top = game.radar_offset_y;
    frame.width = game.radar_width;
    frame.height = game.radar_height;
    frame.map_width = game.map_pixel_width;
    frame.map_height = game.map_pixel_height;
    frame.view_width = visible_map_width() * game.radar_width / game.map_pixel_width;
    frame.view_height = visible_map_height() * game.radar_height / game.map_pixel_height;
    std::array<hud::CameraRectangle, OA_PLAYER_COUNT> rectangles{};
    const auto count =
        hud::camera_rectangles(world, shared_views_, local_player_watches(), frame, rectangles);
    for (uint32_t index = 0; index < count; ++index) {
        const auto& r = rectangles[index];
        const int width = r.right - r.left + 1;
        const int height = r.bottom - r.top + 1;
        fill_source_rect(r.left, r.top, width, 1, r.color);
        fill_source_rect(r.left, r.bottom, width, 1, r.color);
        fill_source_rect(r.left, r.top, 1, height, r.color);
        fill_source_rect(r.right, r.top, 1, height, r.color);
    }
}

std::optional<std::array<int32_t, 2>> Runtime::camera_centre() const {
    if (!match_)
        return std::nullopt;
    // Held on the map, so that a view past its edges is shared at the edge.
    const auto camera = on_map_camera();
    return std::array<int32_t, 2>{
        camera[0] + visible_map_width() / 2, camera[1] + visible_map_height() / 2
    };
}

void Runtime::take_reported_cameras(
    const std::array<oa::ui::hud::ReportedCamera, OA_PLAYER_COUNT>& reported
) {
    if (match_)
        hud::take_reported_cameras(match_->state(), reported, shared_views_);
}

void Runtime::follow_shared_cameras() {
    if (!match_)
        return;
    const auto slot = resource_panel_.locked_slot;
    if (slot == 0 || slot >= OA_PLAYER_COUNT || !ui_rules().resource_panel.enabled)
        return;
    if (shared_views_.camera_x[slot] == hud::kUnknownCamera)
        return;
    set_camera_position(
        shared_views_.camera_x[slot] - visible_map_width() / 2,
        shared_views_.camera_y[slot] - visible_map_height() / 2,
        0
    );
}

hud::ResourcePanelRows Runtime::resource_panel_rows_shown() const {
    const auto& world = match_->state();
    // A replay lists the recording's playing players as its view control
    // does: the first slot included, the watcher's seat left out, each in
    // the colour the control draws it in.
    if ((current_extension_state() & extension_state::replay) != 0) {
        const auto seats = replay_panel_seats();
        return hud::resource_panel_seat_rows(world, seats);
    }
    const auto& rules = ui_rules().resource_panel;
    return hud::resource_panel_rows(
        world, local_player_watches(), shared_views_, rules.enabled && rules.allied_computers
    );
}

Runtime::ReplayPanelPlace Runtime::replay_panel_place(const hud::ResourcePanelRows& rows) const {
    ReplayPanelPlace place{};
    if (rows.count == 0)
        return place;
    // The top right of the overlays' area, where the playback bar's Watching
    // list was: clear of the touch controls' rail and MENU on a phone, and
    // above the playback bar, whose photo button is in its row. The panel
    // keeps the game font's whole steps, the HUD's at most, and takes a
    // smaller step, then fewer rows, where it would reach the bar.
    const auto area = overlay_area();
    const int32_t floor = std::min(area.y + area.height, replay_bar_top());
    for (int scale = hud_text_scale(); scale >= 1; --scale) {
        const int32_t margin = kReplayPanelMargin * scale;
        const int32_t width =
            hud::resource_panel_width(panel_style(ui_rules().resource_panel)) * scale;
        const int32_t room = floor - area.y - margin * 2;
        const int32_t fits = room / (hud::kResourcePanelRowHeight * scale);
        if (width + margin * 2 > area.width && scale > 1)
            continue;
        if (fits < rows.count && scale > 1)
            continue;
        place.scale = scale;
        place.rows = static_cast<uint8_t>(std::clamp<int32_t>(fits, 0, rows.count));
        place.corner = {area.x + area.width - margin - width, area.y + margin};
        break;
    }
    return place;
}

void Runtime::draw_replay_stats_panel() {
    if (!match_ || replay_stats_hidden_ || photo_mode())
        return;
    const auto listed = resource_panel_rows_shown();
    const auto style = panel_style(ui_rules().resource_panel);
    const ReplayPanelPlace place = replay_panel_place(listed);
    const bool totals = replay_totals_on() && replay_stats_view_ != ReplayStatsView::incomes;
    const bool incomes = !totals || replay_stats_view_ != ReplayStatsView::totals;
    if (listed.count == 0)
        return;

    struct Painter {
        Runtime* runtime{};
        ReplayPanelPlace place{};
    };

    // Its rows are laid out for the game's font.
    const PanelText panel(*this);
    const auto sink_of = [](Painter& painter) {
        hud::ResourcePanelSink sink{};
        sink.user = &painter;
        sink.fill =
            [](void* user, int32_t x, int32_t y, int32_t width, int32_t height, uint8_t color) {
                auto& paint = *static_cast<Painter*>(user);
                const int scale = paint.place.scale;
                const auto at = paint.runtime->canvas_paint(
                    paint.place.corner.x + x * scale, paint.place.corner.y + y * scale
                );
                paint.runtime->fill_hud_rect(at.x, at.y, width * scale, height * scale, color);
            };
        sink.text = [](void* user, int32_t x, int32_t y, const char* text, uint8_t color) {
            auto& paint = *static_cast<Painter*>(user);
            const int scale = paint.place.scale;
            const auto at = paint.runtime->canvas_paint(
                paint.place.corner.x + x * scale, paint.place.corner.y + y * scale
            );
            paint.runtime->draw_match_label(at.x, at.y, text, color, scale);
        };
        return sink;
    };
    // The ground under each panel is darkened as under the kills board, so
    // its lines read over any ground and the battlefield still shows through.
    if (incomes && place.rows != 0) {
        auto rows = listed;
        rows.count = place.rows;
        shade_canvas_rect(
            place.corner.x,
            place.corner.y,
            hud::resource_panel_width(style) * place.scale,
            hud::kResourcePanelRowHeight * place.scale * rows.count,
            hud::kBoardShadeLevel
        );
        Painter painter{this, place};
        // The view control marks whose view is on show; the panel's rows are
        // not lit, and the panel stays where it is put.
        hud::ResourcePanel drawn = resource_panel_;
        drawn.x = 0;
        drawn.y = 0;
        drawn.viewed_slot = 0;
        drawn.locked_slot = 0;
        drawn.style = style;
        hud::draw_resource_panel(match_->state(), drawn, rows, sink_of(painter));
        resource_panel_.flash = drawn.flash;
    }
    if (!totals)
        return;
    // The totals stand left of the incomes, or in their place, at the
    // largest scale at which they fit; where none does they stay away.
    const auto area = overlay_area();
    const int32_t floor = std::min(area.y + area.height, replay_bar_top());
    for (int scale = place.scale; scale >= 1; --scale) {
        const int32_t margin = kReplayPanelMargin * scale;
        const int32_t width = hud::kResourceTotalsWidth * scale;
        const int32_t height = hud::resource_totals_height(listed.count) * scale;
        const int32_t right = incomes ? place.corner.x : area.x + area.width;
        const oa::ui::display_layout::Point corner{right - margin - width, area.y + margin};
        if (corner.x < area.x || corner.y + height + margin > floor)
            continue;
        shade_canvas_rect(corner.x, corner.y, width, height, hud::kBoardShadeLevel);
        Painter painter{this, {corner, scale, listed.count}};
        hud::draw_resource_totals(match_->state(), 0, 0, listed, sink_of(painter));
        return;
    }
}

bool Runtime::replay_totals_on() const {
    const auto& rules = ui_rules().resource_panel;
    return rules.enabled && rules.replay_totals;
}

void Runtime::replay_toggle_stats_panel() {
    if (!replay_totals_on()) {
        replay_stats_hidden_ = !replay_stats_hidden_;
        return;
    }
    // Both, the incomes, the totals, nothing, and round again.
    if (replay_stats_hidden_) {
        replay_stats_hidden_ = false;
        replay_stats_view_ = ReplayStatsView::both;
    } else if (replay_stats_view_ == ReplayStatsView::both) {
        replay_stats_view_ = ReplayStatsView::incomes;
    } else if (replay_stats_view_ == ReplayStatsView::incomes) {
        replay_stats_view_ = ReplayStatsView::totals;
    } else {
        replay_stats_hidden_ = true;
    }
}

void Runtime::draw_resource_panel_overlay() {
    // Every replay shows its players' stats, with the hack or without.
    if (match_ && (current_extension_state() & extension_state::replay) != 0) {
        draw_replay_stats_panel();
        return;
    }
    if (!match_ || !ui_rules().resource_panel.enabled || resource_panel_.hidden)
        return;
    // Its rows are laid out for the game's font.
    const PanelText panel(*this);
    const auto& world = match_->state();
    const auto rows = resource_panel_rows_shown();
    resource_panel_.style = panel_style(ui_rules().resource_panel);
    resource_panel_.background = panel_background(view_settings_.panel_background);
    if (resource_panel_.x < 0)
        resource_panel_.x =
            oa::ui::display_layout::kSourceWidth - hud::resource_panel_width(resource_panel_.style);
    hud::ResourcePanelSink sink{};
    sink.user = this;
    sink.fill = [](void* user, int32_t x, int32_t y, int32_t width, int32_t height, uint8_t color) {
        static_cast<Runtime*>(user)->fill_source_rect(x, y, width, height, color);
    };
    sink.text = [](void* user, int32_t x, int32_t y, const char* text, uint8_t color) {
        static_cast<Runtime*>(user)->draw_hud_label(x, y, text, color);
    };
    hud::draw_resource_panel(world, resource_panel_, rows, sink);
}

int Runtime::clock_line_sign_pull(
    const oa::formats::fnt::Font& font, std::string_view amount
) const {
    if (amount.size() < 2 || amount.front() != '+')
        return 0;
    return std::max(
        0, match_text_margins(font, amount[0]).right - match_text_margins(font, amount[1]).right
    );
}

hud::ClockLineWidths
Runtime::clock_line_widths(const oa::formats::fnt::Font& font, bool watching) const {
    const auto width = [&](std::string_view text) { return match_text_width(font, text, 1); };
    // Every figure of the time and of the wind's amount at the font's widest
    // digit, so that no time or wind the match reaches is wider.
    char widest_digit = '0';
    for (char digit = '0'; digit <= '9'; ++digit)
        if (width({&digit, 1}) > width({&widest_digit, 1}))
            widest_digit = digit;
    const auto lines = format_clock_lines(*match_, watching);
    char time[64];
    char wind[64];
    hud::format_game_time(time, sizeof time, 0);
    hud::format_wind(wind, sizeof wind, lines.widest_wind, watching);
    const auto widest = [widest_digit](char* line, std::string_view figures) {
        const auto at = static_cast<std::size_t>(figures.data() - line);
        for (std::size_t index = at; index < at + figures.size(); ++index)
            if (line[index] >= '0' && line[index] <= '9')
                line[index] = widest_digit;
    };
    const auto time_parts = hud::split_clock_line(time);
    widest(time, time_parts.rest);
    widest(wind, hud::split_clock_line(wind).amount);
    const auto wind_parts = hud::split_clock_line(wind);
    const auto tidal_parts = hud::split_clock_line(lines.tidal);
    const auto figures = [&](const hud::ClockLineParts& parts) {
        return width(parts.amount) - clock_line_sign_pull(font, parts.amount) + width(parts.rest);
    };
    // "Game Time" alone, without the " : " that ends its label.
    constexpr std::string_view kLabelEnd = " : ";
    auto time_label = time_parts.label;
    if (time_label.ends_with(kLabelEnd))
        time_label.remove_suffix(kLabelEnd.size());
    return hud::ClockLineWidths{
        std::max(width(wind_parts.label), width(tidal_parts.label)),
        std::max(figures(wind_parts), figures(tidal_parts)),
        width(time),
        width(time_label),
        width(time_parts.rest)
    };
}

bool Runtime::clock_line_shows_time() const {
    return !match_ ||
           (console::console_flags(match_->state().game) & console::console_flag::clock) == 0;
}

oa::ui::display_layout::MatchLayout
Runtime::make_room_for_clock_line(const oa::ui::display_layout::MatchLayout& laid_out) {
    namespace layout = oa::ui::display_layout;
    // The touch controls' layouts and a frame without the interface keep
    // theirs.
    if (!match_ || !ui_rules().resource_panel.enabled || laid_out.phone ||
        layout::placed_mode(laid_out) || laid_out.hud_width <= 0 || touch_controls_active())
        return laid_out;
    const auto fitted = [&](double most_scale) {
        auto fit = layout::fit_side_column(
            layout::make_match_layout(laid_out.width, laid_out.height, most_scale),
            side_column_page_rows()
        );
        fit.px_per_point = laid_out.px_per_point;
        fit.safe = laid_out.safe;
        return fit;
    };
    const auto own = fitted(match_chrome_most_scale());
    const auto* font = match_label_font();
    if (font == nullptr)
        return own;
    // Room for the wind's line as a player sees it, which a watcher's is
    // no wider than, so that the chrome keeps its size when the player
    // becomes one.
    const double scale = hud::clock_line_chrome_scale(
        top_bar_pieces_,
        clock_line_widths(*font, false),
        clock_line_shows_time(),
        own.width,
        layout::kSourceLeft + own.bar_columns(),
        own.scale
    );
    return scale < own.scale ? fitted(scale) : own;
}

void Runtime::keep_room_for_clock_line() {
    if (!ui_rules().resource_panel.enabled)
        return;
    const auto laid_out = make_room_for_clock_line(match_layout_);
    if (laid_out.scale != match_layout_.scale || laid_out.left != match_layout_.left)
        match_layout_ = drop_replay_top_bar(laid_out);
}

bool Runtime::replay_top_bar_hidden() const {
    // Only the playback bar's replay: a headless run draws its replay as it
    // always has.
    if (!match_ || replay_viewer_ == nullptr ||
        (current_extension_state() & extension_state::replay) == 0)
        return false;
    return watched_player_ >= OA_PLAYER_COUNT || watched_sight_ != WatchedSight::player;
}

oa::ui::display_layout::MatchLayout
Runtime::drop_replay_top_bar(const oa::ui::display_layout::MatchLayout& laid_out) const {
    if (laid_out.phone || oa::ui::display_layout::placed_mode(laid_out) || !replay_top_bar_hidden())
        return laid_out;
    auto without = laid_out;
    without.top = 0;
    return without;
}

void Runtime::keep_replay_top_bar() {
    namespace layout = oa::ui::display_layout;
    if (!match_ || screen_ != Screen::match || photo_mode() || match_layout_.phone ||
        layout::placed_mode(match_layout_))
        return;
    const bool hidden = replay_top_bar_hidden();
    if (hidden == (match_layout_.top == 0))
        return;
    const int top_before = match_layout_.top;
    apply_output_mode();
    // The map stays under the same rows of the window: the view's top edge
    // moves down the map as far as the battlefield's top edge moves down
    // the window, and back up. A view on the map's top rows stays flush with
    // them rather than show the rows past the map the bar covered.
    const int moved = match_layout_.top - top_before;
    const double zoom = match_zoom() > 0.0F ? static_cast<double>(match_zoom()) : 1.0;
    const auto rows = static_cast<int32_t>(std::lround(static_cast<double>(moved) / zoom));
    int32_t z = match_camera_z_ + rows;
    if (rows < 0 && match_camera_z_ >= 0)
        z = std::max(z, int32_t{0});
    if (z != match_camera_z_)
        set_camera_position(match_camera_x_, z, 0);
}

hud::ClockLinePlace Runtime::clock_line_place() const {
    namespace layout = oa::ui::display_layout;
    const auto* font = match_label_font();
    // Where the line goes is decided at its widest figures, so that it
    // stays put while they change. The touch controls' layout shows no top
    // bar past the interface's columns.
    if (!match_ || font == nullptr || layout::placed_mode(match_layout_))
        return {};
    return hud::place_clock_line(
        top_bar_pieces_,
        layout::kSourceLeft + match_layout_.bar_columns(),
        clock_line_widths(*font, local_player_watches()),
        match_layout_.width,
        clock_line_shows_time()
    );
}

void Runtime::draw_clock_line(PaintLayer layer) {
    namespace layout = oa::ui::display_layout;
    if (!match_ || !ui_rules().resource_panel.enabled)
        return;
    const auto* font = match_label_font();
    const auto& game = match_->state().game;
    // While the console's Clock shows the game time, the line leaves it out.
    const bool shows_time = clock_line_shows_time();
    const auto lines = format_clock_lines(*match_, local_player_watches());
    const auto width = [&](std::string_view text) {
        return font != nullptr ? match_text_width(*font, text, 1) : 0;
    };
    const auto wind_parts = hud::split_clock_line(lines.wind);
    const auto tidal_parts = hud::split_clock_line(lines.tidal);
    const auto time_parts = hud::split_clock_line(lines.time);
    // "Game Time" alone, without the " : " that ends its label.
    constexpr std::string_view kLabelEnd = " : ";
    auto time_label = time_parts.label;
    if (time_label.ends_with(kLabelEnd))
        time_label.remove_suffix(kLabelEnd.size());
    const auto place = clock_line_place();
    if (place.spot != hud::ClockLineSpot::battlefield) {
        if (layer != PaintLayer::hud)
            return;
        const auto green = hud::readout_color(game, hud::kReadoutProducedColor);
        // The label ends at the figures, which follow in their colours: a
        // signed amount's figures as near its sign as they sit to each
        // other.
        const auto line = [&](int y, const hud::ClockLineParts& parts) {
            const int x = place.figures_x;
            draw_hud_label(x - width(parts.label), y, parts.label, kClockLineGrey);
            const int pull = clock_line_sign_pull(*font, parts.amount);
            if (pull > 0) {
                // The figures start where the whole amount puts them, less
                // the pull.
                const auto digits = parts.amount.substr(1);
                draw_hud_label(x, y, parts.amount.substr(0, 1), green);
                draw_hud_label(x + width(parts.amount) - width(digits) - pull, y, digits, green);
            } else {
                draw_hud_label(x, y, parts.amount, green);
            }
            draw_hud_label(x + width(parts.amount) - pull, y, parts.rest, kClockLineGrey);
        };
        line(hud::kClockLineWindY, wind_parts);
        line(hud::kClockLineTidalY, tidal_parts);
        if (place.spot == hud::ClockLineSpot::sections) {
            draw_hud_label(place.time_x, hud::kClockLineTimeY, lines.time, kClockLineGrey);
        } else if (place.spot == hud::ClockLineSpot::beside) {
            draw_hud_label(place.time_x, hud::kClockLineWindY, time_label, kClockLineGrey);
            draw_hud_label(place.time_x, hud::kClockLineTidalY, time_parts.rest, kClockLineGrey);
        }
        return;
    }
    if (layer != PaintLayer::battlefield)
        return;
    // Its lines step by the game font's height.
    const PanelText panel(*this);
    const auto text_color = hud::readout_color(game, hud::kReadoutTextColor);
    // At the top left of the overlays' area (the battlefield, or with the
    // touch controls on, the part of it they leave clear), as far from its
    // corner as from the battlefield's; painted on the battlefield's layer.
    const auto area = overlay_area();
    const auto label = [&](int y, const char* text) {
        const auto point =
            layout::placed_mode(match_layout_)
                ? layout::source_battlefield_to_canvas(match_layout_, hud::kClockLineLeft, y)
                : layout::source_to_canvas(match_layout_, hud::kClockLineLeft, y);
        const auto at = canvas_paint(
            point.x + area.x - match_layout_.battlefield_x(),
            point.y + area.y - match_layout_.battlefield_y()
        );
        draw_match_label(at.x, at.y, text, text_color);
    };
    const auto rows = hud::clock_line_battlefield_rows(shows_time);
    if (rows.time)
        label(*rows.time, lines.time);
    label(rows.wind, lines.wind);
    label(rows.tidal, lines.tidal);
}

bool Runtime::replay_stats_panel_pointer(const SDL_Event& event, float x, float y) {
    if (!match_ || screen_ != Screen::match || replay_stats_hidden_ || photo_mode() ||
        (replay_totals_on() && replay_stats_view_ == ReplayStatsView::totals))
        return false;
    if (event.type != SDL_EVENT_MOUSE_BUTTON_DOWN)
        return false;
    auto rows = resource_panel_rows_shown();
    const ReplayPanelPlace place = replay_panel_place(rows);
    if (place.rows == 0)
        return false;
    rows.count = place.rows;
    const float scale = static_cast<float>(place.scale);
    const auto column =
        static_cast<int32_t>(std::floor((x - static_cast<float>(place.corner.x)) / scale));
    const auto row =
        static_cast<int32_t>(std::floor((y - static_cast<float>(place.corner.y)) / scale));
    hud::ResourcePanel at_origin{};
    at_origin.x = 0;
    at_origin.y = 0;
    at_origin.style = panel_style(ui_rules().resource_panel);
    const auto hit = hud::resource_panel_hit(at_origin, rows, column, row);
    if (!hit.inside)
        return false;
    // A double-click on a row is the watch actions: it shows the view of the
    // player the row lists, as the view control does. Any press on the panel
    // is the panel's, not the battlefield's under it.
    for (const oa::ui::key_bindings::ActionEvent& fed : match_action_events()) {
        if (fed.phase != oa::ui::key_bindings::Phase::double_press)
            continue;
        if ((fed.action == "watch.player-view" || fed.action == "watch.lock-view") &&
            hit.row >= 0) {
            replay_choose_panel_row(hit.row);
            break;
        }
    }
    return true;
}

bool Runtime::resource_panel_pointer(const SDL_Event& event, float x, float y) {
    if (match_ && (current_extension_state() & extension_state::replay) != 0)
        return replay_stats_panel_pointer(event, x, y);
    if (!match_ || screen_ != Screen::match || !ui_rules().resource_panel.enabled ||
        resource_panel_.hidden || resource_panel_.x < 0)
        return false;
    const auto point = hud_source_point(x, y);
    auto& panel = resource_panel_;
    if (event.type == SDL_EVENT_MOUSE_MOTION) {
        if (!panel.dragging)
            return false;
        panel.x += point.x - panel.drag_x;
        panel.y += point.y - panel.drag_y;
        panel.drag_x = point.x;
        panel.drag_y = point.y;
        return true;
    }
    if (event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
        if (event.button.button != match_select_button() || !panel.dragging)
            return false;
        panel.dragging = false;
        return true;
    }
    if (event.type != SDL_EVENT_MOUSE_BUTTON_DOWN)
        return false;
    const bool watching = local_player_watches();
    const auto rows = resource_panel_rows_shown();
    const auto hit = hud::resource_panel_hit(panel, rows, point.x, point.y);
    if (!hit.inside)
        return false;
    // A double-click on a row is the watch actions. The button is whichever
    // chord those actions name. A switch the panel declines falls through to
    // a drag on the select button.
    bool watch_row = false;
    for (const oa::ui::key_bindings::ActionEvent& fed : match_action_events()) {
        if (fed.phase != oa::ui::key_bindings::Phase::double_press)
            continue;
        if (fed.action == "watch.player-view" || fed.action == "watch.lock-view")
            watch_row = true;
    }
    if (watch_row) {
        const auto change = hud::resource_panel_view_switch(panel, rows, hit, watching);
        if (change != hud::ViewSwitch::none) {
            switch_watched_view(change);
            return true;
        }
    }
    if (event.button.button != match_select_button())
        return false;
    panel.dragging = true;
    panel.drag_x = point.x;
    panel.drag_y = point.y;
    return true;
}

bool Runtime::resource_panel_f4_key() {
    if (!match_ || !ui_rules().resource_panel.enabled)
        return false;
    const auto& world = match_->state();
    const auto rows = resource_panel_rows_shown();
    return hud::resource_panel_f4(
        resource_panel_,
        (world.game.graphics_flags & hud::kGraphicsBoardPinned) != 0,
        hud::resource_panel_height(rows) != 0
    );
}

uint8_t Runtime::match_view_player() const noexcept {
    if (watched_player_ < OA_PLAYER_COUNT)
        return watched_player_;
    // "+View" moves the view to another player, as 3.1c's view follows
    // Game.viewpoint_player: its sight, units, economy and speech.
    if (match_) {
        const auto viewed = match_->state().game.viewpoint_player;
        if (viewed < OA_PLAYER_COUNT)
            return viewed;
    }
    return match_local_player_;
}

void Runtime::switch_watched_view(oa::ui::hud::ViewSwitch change) {
    if (!match_)
        return;
    // A replay keeps the recorded viewpoint for the simulation, and Brain Lab
    // keeps its watcher's, so what the person looks at never changes the
    // match. The view on show is presentation: watched_player_ and
    // watched_sight_. A player who has left is still seated, and the view is
    // the sight the match still holds.
    const bool replay = (current_extension_state() & extension_state::replay) != 0;
    const bool shown_only = replay || brain_lab_running();
    auto& world = match_->state();
    switch (change) {
    case hud::ViewSwitch::none:
    case hud::ViewSwitch::lock_camera:
    case hud::ViewSwitch::unlock_camera:
        return;
    case hud::ViewSwitch::own_view:
        // The watcher's own view shows the whole map.
        watched_player_ = OA_PLAYER_COUNT;
        watched_sight_ = WatchedSight::whole_map;
        if (!shown_only)
            world.game.viewpoint_player = match_local_player_;
        break;
    case hud::ViewSwitch::view_player: {
        // A slot not in the game leaves the view as it was, but the sight
        // shows the whole map.
        const auto slot = resource_panel_.viewed_slot;
        const auto& player = world.game.players[slot < OA_PLAYER_COUNT ? slot : 0];
        const bool seated =
            slot < OA_PLAYER_COUNT && player.in_use != 0 && player.index != OA_PLAYER_COUNT;
        const bool active = seated && player.status >= 1 && player.status <= 4;
        watched_sight_ = WatchedSight::whole_map;
        if (replay ? seated : active) {
            watched_player_ = slot;
            watched_sight_ = WatchedSight::player;
            if (!shown_only)
                world.game.viewpoint_player = slot;
        }
        break;
    }
    }
    // A replay viewer without a slot watches with full radar in its own view
    // only. Switching the view during a replay or in Brain Lab does not
    // change that, and a replay's switch does not clear a selection the
    // simulation hashed.
    if (!shown_only)
        match_->set_slotless_view_switched(watched_player_ < OA_PLAYER_COUNT);
    if (!replay) {
        clear_local_selection();
        apply_match_hud_for_selection();
    }
    reset_sight_presentation();
}

} // namespace oa::app
