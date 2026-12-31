// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match chrome, side HUD, resource readout, fog and minimap.
#include "oa/app/runtime.hpp"
#include "ta_render_profile.hpp"

#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/present/gaf_sprites.hpp"
#include "oa/present/surface.h"
#include "oa/present/world_renderer/world_camera.hpp"
#include "oa/present/world_renderer/world_radar.hpp"
#include "oa/ui/hud/shape_cues.hpp"
#include "oa/ui/hud/shared_views.hpp"
#include "gui_actions.hpp"
#include "oa_layer.hpp"
#include "oa/data/input_actions/actions.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/key_editor/text.hpp"
#include "oa/data/languages/unit_texts.hpp"
#include "oa/app/view_rules.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/app/hook_call.hpp"
#include "oa/ui/decoded.hpp"
#include "oa/ui/hud/game_clock.hpp"
#include "oa/ui/hud/kill_board.hpp"
#include "oa/ui/hud/status_panel.hpp"
#include "oa/present/world_renderer/world_fog.hpp"
#include "oa/present/surface.hpp"
#include "oa/present/game_text.hpp"
#include "oa/ui/frontend_renderer/game_text.hpp"
#include "oa/ui/hud/build_page_fit.hpp"
#include "oa/ui/hud/health_bar.hpp"
#include "oa/ui/hud/reload_bar.hpp"
#include "oa/ui/hud/unit_counters.hpp"
#include "oa/ui/hud/order_panel.hpp"
#include "oa/ui/hud/resource_bar.hpp"
#include "oa/ui/hud/unit_panel.hpp"
#include "oa/ui/console/game_fields.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/keys.hpp"
#include "oa/ui/kit/components_more.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/kit/theme.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

namespace kit = oa::ui::kit;

/// MatchOverlay::draw_progress's whole, in thousandths.
constexpr int32_t kOverlayProgressWhole = 1000;
/// MatchOverlay::draw_progress's busy bar.
constexpr int32_t kOverlayProgressBusy = -1;
/// A busy bar's stripes: one every this many points, this many points wide,
/// the accent laid over the well at this share, in 256ths (two fifths), as
/// the Game files screen's busy bar.
constexpr int32_t kBusyStripeSpacing = 12;
constexpr int32_t kBusyStripeWidth = 5;
constexpr uint32_t kBusyStripeOpacity = 102;
/// How many turns of a unit's page a turn may take to reach a page that can
/// be shown: one for each value of the 3-bit page field and one for the
/// order page, so a turn comes round to where it started.
constexpr int kBuildPageTurns = 9;

/// Names a unit type for a log line: its unit name, and its name in the
/// game's words after it.
///
/// @param definition the type
/// @return "ARMCK (Construction Kbot)", or the unit name alone without a name
std::string unit_type_label(const oa::UnitDef& definition) {
    std::string label(
        definition.unit_name, strnlen(definition.unit_name, sizeof definition.unit_name)
    );
    const std::string name(definition.name, strnlen(definition.name, sizeof definition.name));
    if (!name.empty())
        label += " (" + name + ")";
    return label;
}

/// Divides, rounding towards negative infinity.
///
/// @param value the dividend
/// @param divisor the divisor, positive
/// @return the quotient, rounded down
int divide_down(int value, int divisor) noexcept {
    const int quotient = value / divisor;
    return value % divisor != 0 && value < 0 ? quotient - 1 : quotient;
}

/// Divides, rounding towards positive infinity.
///
/// @param value the dividend
/// @param divisor the divisor, positive
/// @return the quotient, rounded up
int divide_up(int value, int divisor) noexcept {
    return -divide_down(-value, divisor);
}

/// Returns the OA UI kit's crisp canvas over a match overlay's painter: its
/// point (0, 0) at a pixel of the painter, `scale` pixels to a point, in the
/// game's fonts, clipped to the battlefield. The battlefield is taken in
/// whole points, rounded in, so nothing lands outside it; where no whole
/// point of it is left, the canvas draws nothing.
///
/// @param target the painter's surface
/// @param fonts the kit's fonts; null draws no text
/// @param at the painter pixel of the canvas's point (0, 0)
/// @param scale painter pixels to a point, at least 1
/// @param field the battlefield, in the painter's pixels
/// @return the canvas
kit::Canvas overlay_kit_canvas(
    renderer::Surface& target,
    const kit::Fonts* fonts,
    oa::ui::display_layout::Point at,
    int scale,
    const oa::ui::display_layout::Rect& field
) {
    kit::Canvas canvas;
    const int left = divide_up(field.x - at.x, scale);
    const int top = divide_up(field.y - at.y, scale);
    const int right = divide_down(field.x + field.width - at.x, scale);
    const int bottom = divide_down(field.y + field.height - at.y, scale);
    if (right <= left || bottom <= top)
        return canvas;
    canvas.surface = &target;
    canvas.placement.x = at.x;
    canvas.placement.y = at.y;
    canvas.placement.scale = scale;
    canvas.placement.clip = {left, top, right - left, bottom - top};
    canvas.fonts = fonts;
    canvas.tones = &kit::olive_tones;
    return canvas;
}

/// Draws a busy progress bar: the kit's bar with nothing done, striped
/// across its well in the accent.
///
/// @param canvas where it is drawn
/// @param bar the bar, in points
void draw_busy_progress(const kit::Canvas& canvas, const kit::Rect& bar) {
    kit::draw_progress(canvas, bar, 0, 0);
    const kit::Rect well{bar.x + 1, bar.y + 1, bar.width - 2, bar.height - 2};
    if (well.width <= 0 || well.height <= 0)
        return;
    const kit::Canvas inside = kit::clipped(canvas, well);
    for (int32_t stripe = 0; stripe < well.width; stripe += kBusyStripeSpacing)
        kit::blend_rect(
            inside,
            {well.x + stripe, well.y, kBusyStripeWidth, well.height},
            kit::colour::accent,
            kBusyStripeOpacity
        );
}

/// Gives the rows a line's letters rise above its baseline.
///
/// @param layers the line
/// @return the rows from the first a letter covers down to the baseline; 0
///         for a line with no letter above its baseline
int letter_rows_above_baseline(const oa::present::TextLayers& layers) {
    const auto width = static_cast<std::size_t>(std::max(layers.width, 0));
    for (int32_t row = 0; row < layers.baseline && row < layers.height; ++row)
        for (std::size_t column = 0; column < width; ++column)
            if (const auto at = static_cast<std::size_t>(row) * width + column;
                at < layers.fill.size() && layers.fill[at] != 0)
                return layers.baseline - row;
    return 0;
}

/// Gives how far a line must be lowered so that none of its letters rises
/// above a row.
///
/// @param top_row the paint row no letter may rise above
/// @param baseline the paint row of the line's baseline
/// @param layers the line
/// @return paint rows; 0 or less for a line that keeps its place
int rows_below(int top_row, int baseline, const oa::present::TextLayers& layers) {
    return top_row - (baseline - letter_rows_above_baseline(layers));
}

} // namespace

int Runtime::builder_gui_page_count() const {
    if (!match_ || selected_match_unit_ == 0)
        return 0;
    const auto& world = match_->state();
    const auto* unit = oa::world_unit_at(&world, selected_match_unit_);
    if (unit == nullptr || unit->type_index == 0 || unit->type_index >= world.unit_def_count)
        return 0;
    // UnitDef.gui_page_count holds the first missing page index (from the
    // unit definitions), raised to the highest download MENU; pages are
    // 1..count-1.
    const auto counted = world.unit_defs[unit->type_index].gui_page_count;
    return counted > 1 ? static_cast<int>(counted) - 1 : (counted == 1 ? 1 : 0);
}

bool Runtime::is_build_page_nav(std::string_view name) const {
    const auto action = match_hud_action(name);
    return action == "PREV" || action == "NEXT" || action == "PREVIOUS";
}

bool Runtime::build_page_nav_shown() const {
    return builder_gui_page_count() > 1;
}

void Runtime::show_match_build_page(int page) {
    namespace hud = oa::ui::hud;
    // The page another unit showed is none to step from.
    const int shown = match_build_page_unit_ == selected_match_unit_ ? match_build_page_ : 0;
    // The build pages cycle as the game's page flags do; a type with one
    // page behaves as if it had a second, missing one.
    const auto page_count = static_cast<uint8_t>(std::max(2, builder_gui_page_count() + 1));
    const auto current = static_cast<uint32_t>(std::clamp(shown, 0, 7));
    auto flags = hud::kUnitFlagBuildMenu | (current << hud::kUnitBuildPageShift);
    if (page == shown + 1)
        flags = hud::build_menu_forward(flags, page_count, false);
    else if (page == shown - 1)
        flags = hud::build_menu_back(flags, page_count, false);
    else
        flags = hud::build_menu_select(flags, page_count, static_cast<uint32_t>(std::max(page, 0)));
    open_match_build_page(static_cast<int>(hud::build_page(flags)));
}

bool Runtime::open_match_build_page(int page) {
    namespace hud = oa::ui::hud;
    auto* unit = match_ && selected_match_unit_ != 0
                     ? oa::world_unit_at(&match_->state(), selected_match_unit_)
                     : nullptr;
    const auto table = unit != nullptr ? order_panel_table() : hud::UnitTable{};
    const auto* def = unit != nullptr ? hud::unit_def(table, *unit) : nullptr;
    if (def == nullptr) {
        status_ = "Select a builder to open the build menu";
        return true;
    }
    // Under orders.factory-prequeue a factory still being built takes builds.
    if (unit->build_remaining != 0.0F && !match_->rules().orders.factory_prequeue.enabled) {
        show_match_orders_page();
        return true;
    }
    page = std::max(1, page);
    char name[64];
    hud::format_build_page_name(name, sizeof name, *def, static_cast<uint32_t>(page));
    auto& game = match_->state().game;
    auto state = hud::order_panel_load(game);
    summarize_order_panel(state);
    state.unit_id = 0;
    // A page that does not load leaves the panel as it was.
    const auto previous_page = std::exchange(match_build_page_, page);
    const auto previous_page_unit = std::exchange(match_build_page_unit_, unit->id);
    const auto prefix = match_side_name_prefix();
    hud::load_build_page(
        state, *unit, *def, name, page, prefix.c_str(), order_panel_controls(), order_panel_loader()
    );
    if (state.unit_id == unit->id) {
        hud::order_panel_store(game, state);
        status_ = "Build page " + std::to_string(page);
        present_factory_controls();
        // The HUD layer takes the page at once; the frame draws the match,
        // the page with it, once.
        compose_match_hud();
        return true;
    }
    match_build_page_ = previous_page;
    match_build_page_unit_ = previous_page_unit;
    // The page's own file, or the side's download page standing in for it
    // when it has none (load_build_page), could not be read: the mod's data
    // fault, logged once, never an alert; the match plays on.
    const auto page_file = oa::data::defs::gui_path(name);
    std::string line = "match HUD: " + unit_type_label(*def) + " build page " +
                       std::to_string(page) + " is not shown: ";
    if (assets_.file_size(page_file) != 0)
        line += page_file + " could not be read";
    else
        line += page_file + " is missing or empty, and " +
                oa::data::defs::gui_path(prefix + "DL.GUI") +
                ", the side's download page that stands in for it, could not be read";
    report_data_fault(line);
    status_ = "Build page " + std::to_string(page) + " is not shown";
    return false;
}

void Runtime::turn_match_build_page(oa::Unit& unit, bool forward, bool cycle) {
    namespace hud = oa::ui::hud;
    const auto& world = match_->state();
    const auto page_count = world.unit_defs[unit.type_index].gui_page_count;
    // A page that cannot be shown is passed over for the next in the turn's
    // direction, so the pages beyond it stay in reach.
    for (int turn = 0; turn < kBuildPageTurns; ++turn) {
        unit.flags = forward ? hud::build_menu_forward(unit.flags, page_count, cycle)
                             : hud::build_menu_back(unit.flags, page_count, cycle);
        const auto page = match_panel_page();
        if (page == 0) {
            show_match_orders_page();
            return;
        }
        if (open_match_build_page(page))
            return;
    }
    // None of the unit's pages can be shown: its order page is.
    unit.flags &= ~hud::kUnitFlagBuildMenu;
    show_match_orders_page();
}

void Runtime::show_match_page_by_key(int page) {
    auto* unit = match_panel_unit();
    if (unit == nullptr || page < 0)
        return;
    const auto& world = match_->state();
    if (unit->type_index == 0 || unit->type_index >= world.unit_def_count)
        return;
    const auto page_count = world.unit_defs[unit->type_index].gui_page_count;
    if (page >= static_cast<int>(page_count))
        return;
    // The unit keeps the page picked, or the order page for 0.
    unit->flags =
        oa::ui::hud::build_menu_select(unit->flags, page_count, static_cast<uint32_t>(page));
    apply_match_hud_for_selection();
    play_match_interface_sound("nextbuildmenu");
}

oa::Unit* Runtime::match_panel_unit() {
    if (!match_ || selected_match_unit_ == 0)
        return nullptr;
    int selected = 0;
    for (const auto& slot : match_->world().slots)
        if (slot.unit_index != 0 && slot.unit != nullptr &&
            slot.owner_index == match_local_player_ &&
            (slot.unit->flags & OA_UNIT_FLAG_SELECTED) != 0)
            ++selected;
    return selected > 1 ? nullptr : oa::world_unit_at(&match_->state(), selected_match_unit_);
}

int Runtime::match_panel_page() {
    const auto* unit = match_panel_unit();
    if (unit == nullptr || (unit->flags & oa::ui::hud::kUnitFlagBuildMenu) == 0)
        return 0;
    const auto& world = match_->state();
    if (unit->type_index == 0 || unit->type_index >= world.unit_def_count ||
        world.unit_defs[unit->type_index].gui_page_count == 0)
        return 0;
    return static_cast<int>(oa::ui::hud::build_page(unit->flags));
}

void Runtime::press_match_panel_page(oa::ui::hud::BuildPanelClick press, bool cycle) {
    namespace hud = oa::ui::hud;
    auto* unit = match_panel_unit();
    if (unit == nullptr)
        return;
    const auto& world = match_->state();
    if (unit->type_index == 0 || unit->type_index >= world.unit_def_count)
        return;
    switch (press) {
    case hud::BuildPanelClick::orders:
        unit->flags &= ~hud::kUnitFlagBuildMenu;
        apply_match_hud_for_selection();
        return;
    case hud::BuildPanelClick::build:
        unit->flags |= hud::kUnitFlagBuildMenu;
        apply_match_hud_for_selection();
        return;
    case hud::BuildPanelClick::page_back:
    case hud::BuildPanelClick::page_forward:
        break;
    default:
        return;
    }
    // The unit's page turns among its type's pages, and with `cycle` the
    // order page takes its turn between the last page and the first.
    turn_match_build_page(*unit, press == hud::BuildPanelClick::page_forward, cycle);
}

void Runtime::drop_fallen_selection() {
    if (!match_ || selected_match_unit_ == 0 || match_unit_present(selected_match_unit_))
        return;
    // The next chosen unit that lives is followed from now on: a new unit may
    // take the fallen one's slot at once.
    const auto living = selected_local_ids();
    selected_match_unit_ = living.empty() ? uint16_t{0} : living.front();
    if (living.empty())
        apply_match_hud_for_selection();
}

void Runtime::load_match_chrome() {
    match_chrome_ = {};
    match_hud_.reset();
    // The side column's art is read again for each match, from its own files.
    match_hud_art_.reset();
    try {
        const auto path = match_side_tile();
        match_chrome_ = oa::ui::decoded::require(oa::decode_pcx(assets_.read(path).bytes), path);
    } catch (const std::exception& error) {
        std::cerr << "match chrome tile unavailable: " << error.what() << '\n';
    }
    show_match_orders_page();
}

void Runtime::scale_blit(
    renderer::Surface& destination,
    const renderer::Surface& source,
    int dx,
    int dy,
    int dw,
    int dh,
    int sx,
    int sy,
    int sw,
    int sh
) {
    if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0)
        return;
    if (dw == sw && dh == sh) {
        blit_rect(destination, source, dx, dy, sx, sy, dw, dh);
        return;
    }
    const int dest_w = static_cast<int>(destination.width);
    const int dest_h = static_cast<int>(destination.height);
    const int src_w = static_cast<int>(source.width);
    const int src_h = static_cast<int>(source.height);
    const int y0 = std::max(0, dy);
    const int y1 = std::min(dest_h, dy + dh);
    const int x0 = std::max(0, dx);
    const int x1 = std::min(dest_w, dx + dw);
    if (y0 >= y1 || x0 >= x1)
        return;
    const int x_count = x1 - x0;
    scale_src_x_.resize(static_cast<std::size_t>(x_count));
    for (int i = 0; i < x_count; ++i) {
        const int src_x = sx + (x0 - dx + i) * sw / dw;
        scale_src_x_[static_cast<std::size_t>(i)] = (src_x < 0 || src_x >= src_w) ? -1 : src_x;
    }
    for (int dest_y = y0; dest_y < y1; ++dest_y) {
        const int src_y = sy + (dest_y - dy) * sh / dh;
        if (src_y < 0 || src_y >= src_h)
            continue;
        auto* dest_row =
            destination.rgb.data() +
            (static_cast<std::size_t>(dest_y) * destination.width + static_cast<std::size_t>(x0)) *
                3U;
        const auto* src_row =
            source.rgb.data() + (static_cast<std::size_t>(src_y) * source.width) * 3U;
        for (int i = 0; i < x_count; ++i) {
            const int src_x = scale_src_x_[static_cast<std::size_t>(i)];
            if (src_x >= 0) {
                const auto si = static_cast<std::size_t>(src_x) * 3U;
                dest_row[0] = src_row[si];
                dest_row[1] = src_row[si + 1];
                dest_row[2] = src_row[si + 2];
            }
            dest_row += 3;
        }
    }
}

void Runtime::scale_chrome_blit(
    renderer::Surface& destination,
    const renderer::Surface& source,
    const HudStrip& strip,
    double chrome_scale
) {
    if (strip.w <= 0 || strip.h <= 0 || strip.source_w <= 0 || strip.source_h <= 0)
        return;
    const bool within =
        strip.source_x >= 0 && strip.source_y >= 0 &&
        int64_t{strip.source_x} + strip.source_w <= int64_t{source.width} &&
        int64_t{strip.source_y} + strip.source_h <= int64_t{source.height} &&
        source.rgb.size() >= std::size_t{source.width} * source.height * 3U &&
        destination.rgb.size() >= std::size_t{destination.width} * destination.height * 3U;
    if (!within || render_policy::processor_chrome_filter(chrome_scale) ==
                       render_policy::ScaleFilter::nearest) {
        scale_blit(
            destination,
            source,
            strip.x,
            strip.y,
            strip.w,
            strip.h,
            strip.source_x,
            strip.source_y,
            strip.source_w,
            strip.source_h
        );
        return;
    }
    const oa::present::world_renderer::RgbSource from{
        source.rgb.data() + (static_cast<std::size_t>(strip.source_y) * source.width +
                             static_cast<std::size_t>(strip.source_x)) *
                                3U,
        static_cast<uint32_t>(strip.source_w),
        static_cast<uint32_t>(strip.source_h),
        source.width
    };
    const oa::present::world_renderer::RgbTarget into{
        destination.rgb.data(), destination.width, destination.height, destination.width
    };
    software_linear_rgb24(
        from,
        render_policy::processor_prescale_factor(chrome_scale),
        SDL_Rect{strip.x, strip.y, strip.w, strip.h},
        into
    );
}

void Runtime::blit_rect(
    renderer::Surface& destination,
    const renderer::Surface& source,
    int destination_x,
    int destination_y,
    int source_x,
    int source_y,
    int width,
    int height
) {
    const int dest_w = static_cast<int>(destination.width);
    const int dest_h = static_cast<int>(destination.height);
    const int src_w = static_cast<int>(source.width);
    const int src_h = static_cast<int>(source.height);
    int x_off = 0, y_off = 0;
    if (destination_x < 0) {
        x_off = -destination_x;
        destination_x = 0;
    }
    if (destination_y < 0) {
        y_off = -destination_y;
        destination_y = 0;
    }
    source_x += x_off;
    source_y += y_off;
    width -= x_off;
    height -= y_off;
    if (source_x < 0) {
        destination_x -= source_x;
        width += source_x;
        source_x = 0;
    }
    if (source_y < 0) {
        destination_y -= source_y;
        height += source_y;
        source_y = 0;
    }
    width = std::min(width, dest_w - destination_x);
    width = std::min(width, src_w - source_x);
    height = std::min(height, dest_h - destination_y);
    height = std::min(height, src_h - source_y);
    if (width <= 0 || height <= 0)
        return;
    const auto bytes = static_cast<std::size_t>(width) * 3U;
    for (int y = 0; y < height; ++y) {
        auto* dest_row = destination.rgb.data() +
                         (static_cast<std::size_t>(destination_y + y) * destination.width +
                          static_cast<std::size_t>(destination_x)) *
                             3U;
        const auto* src_row =
            source.rgb.data() + (static_cast<std::size_t>(source_y + y) * source.width +
                                 static_cast<std::size_t>(source_x)) *
                                    3U;
        std::memcpy(dest_row, src_row, bytes);
    }
}

void Runtime::draw_match_label(
    int x, int y, std::string_view text, uint8_t palette_index, int scale
) {
    draw_match_text(match_label_font(), x, y, text, palette_index, scale);
}

void Runtime::draw_match_text(
    const oa::formats::fnt::Font* font,
    int x,
    int y,
    std::string_view text,
    uint8_t palette_index,
    int scale
) {
    if (font == nullptr)
        return;
    const auto& palette = match_hud_ && match_hud_->background.palette
                              ? *match_hud_->background.palette
                              : match_palette_;
    const auto pal = static_cast<std::size_t>(palette_index) * 4U;
    if (pal + 2 >= palette.size())
        return;
    paint_text(*font, x, y, text, {palette[pal], palette[pal + 1], palette[pal + 2]}, scale);
}

void Runtime::paint_text(
    const oa::formats::fnt::Font& font,
    int x,
    int y,
    std::string_view text,
    std::array<uint8_t, 3> color,
    int scale,
    bool allow_background
) {
    if (text.empty() || scale < 1)
        return;
    if (!renderer::needs_text_runs(text, true)) {
        paint_font_text(font, x, y, text, color, scale);
        return;
    }
    // The modern fonts sit on the font's baseline, drawn at the scale's size
    // and the size the text takes here.
    const int32_t font_baseline = renderer::fnt_font_baseline(font);
    const auto face = renderer::fnt_font_face(font);
    const auto runs = renderer::split_game_text(text, renderer::fnt_font_characters(font), true);
    std::vector<std::optional<oa::present::TextLayers>> laid(runs.size());
    for (std::size_t index = 0; index < runs.size(); ++index)
        if (runs[index].modern)
            laid[index] = oa::present::modern_text(
                runs[index].text, face, scale, painted_text_size(runs[index]), allow_background
            );
    // Lowered as panel_text_drop gives, from the layers already built: the
    // rows a line's letters rise above its baseline are the same with or
    // without its background box.
    int drop = 0;
    if (text_place_ == TextPlace::panel && panel_top_row_)
        for (std::size_t index = 0; index < runs.size(); ++index)
            if (const auto& layers = laid[index])
                drop = std::max(
                    drop,
                    rows_below(
                        *panel_top_row_,
                        y + painted_baseline(font_baseline, painted_text_size(runs[index])) * scale,
                        *layers
                    )
                );
    int pen = x;
    for (std::size_t index = 0; index < runs.size(); ++index) {
        const auto& run = runs[index];
        if (const auto& layers = laid[index]) {
            const int baseline =
                y + drop + painted_baseline(font_baseline, painted_text_size(run)) * scale;
            pen += paint_modern_text(*layers, pen, baseline, color);
            continue;
        }
        // A run the modern fonts cannot draw shows in the font, as the code
        // page holds it.
        const std::string bytes =
            run.modern ? oa::present::encode_game_text(run.text, false) : run.text;
        paint_font_text(font, pen, y + drop, bytes, color, scale);
        pen += static_cast<int>(oa::formats::fnt::measure_text(font, bytes)) * scale;
    }
}

int Runtime::panel_text_drop(
    const oa::formats::fnt::Font& font, int y, std::string_view text, int scale
) {
    if (text_place_ != TextPlace::panel || !panel_top_row_ ||
        !renderer::needs_text_runs(text, true))
        return 0;
    // A line whose letters would rise above the row, as ideographs beside
    // the game's fonts may, is lowered until they do not.
    const int32_t font_baseline = renderer::fnt_font_baseline(font);
    const auto face = renderer::fnt_font_face(font);
    int drop = 0;
    for (const auto& run :
         renderer::split_game_text(text, renderer::fnt_font_characters(font), true)) {
        if (!run.modern)
            continue;
        const int32_t size = painted_text_size(run);
        if (const auto layers = oa::present::modern_text(run.text, face, scale, size, false))
            drop = std::max(
                drop,
                rows_below(
                    *panel_top_row_, y + painted_baseline(font_baseline, size) * scale, *layers
                )
            );
    }
    return drop;
}

int Runtime::match_text_width(
    const oa::formats::fnt::Font& font, std::string_view text, int scale
) const {
    scale = std::max(scale, 1);
    if (!renderer::needs_text_runs(text, true))
        return static_cast<int>(oa::formats::fnt::measure_text(font, text)) * scale;
    int width = 0;
    for (const auto& run :
         renderer::split_game_text(text, renderer::fnt_font_characters(font), true)) {
        if (run.modern)
            if (const auto advance = oa::present::modern_text_advance(
                    run.text, renderer::fnt_font_face(font), scale, painted_text_size(run)
                )) {
                width += *advance;
                continue;
            }
        const std::string bytes =
            run.modern ? oa::present::encode_game_text(run.text, false) : run.text;
        width += static_cast<int>(oa::formats::fnt::measure_text(font, bytes)) * scale;
    }
    return width;
}

Runtime::TextMargins
Runtime::match_text_margins(const oa::formats::fnt::Font& font, char character) const {
    const std::string_view text(&character, 1);
    // Columns from the pen to the first painted one and to the last, in a
    // coverage of the given width and height.
    const auto margins = [](std::span<const uint8_t> painted,
                            int width,
                            int height,
                            int pen,
                            int advance) -> TextMargins {
        int first = width;
        int last = -1;
        for (int row = 0; row < height; ++row)
            for (int column = 0; column < width; ++column)
                if (painted
                        [static_cast<std::size_t>(row) * static_cast<std::size_t>(width) +
                         static_cast<std::size_t>(column)] != 0) {
                    first = std::min(first, column);
                    last = std::max(last, column);
                }
        if (last < 0)
            return {};
        return {first - pen, pen + advance - (last + 1)};
    };
    if (renderer::needs_text_runs(text, true)) {
        const auto runs =
            renderer::split_game_text(text, renderer::fnt_font_characters(font), true);
        if (runs.size() == 1 && runs.front().modern) {
            const auto layers = oa::present::modern_text(
                runs.front().text, renderer::fnt_font_face(font), 1, painted_text_size(runs.front())
            );
            if (!layers || layers->width <= 0 || layers->height <= 0)
                return {};
            // Every layer paints: the letters, their outline and their shadow.
            std::vector<uint8_t> painted(layers->fill);
            for (const auto* layer : {&layers->outline, &layers->shadow})
                for (std::size_t index = 0; index < std::min(painted.size(), layer->size());
                     ++index)
                    painted[index] = static_cast<uint8_t>(painted[index] | (*layer)[index]);
            return margins(painted, layers->width, layers->height, layers->pen, layers->advance);
        }
    }
    const auto& glyph = font.glyphs[static_cast<unsigned char>(character)];
    if (!glyph || glyph->width == 0 ||
        glyph->coverage.size() != static_cast<std::size_t>(glyph->width) * glyph->height)
        return {};
    return margins(glyph->coverage, glyph->width, glyph->height, glyph->origin_x, glyph->width);
}

void Runtime::paint_font_text(
    const oa::formats::fnt::Font& font,
    int x,
    int y,
    std::string_view text,
    std::array<uint8_t, 3> color,
    int scale
) {
    if (text.empty() || scale < 1)
        return;
    if (text_hold_.holding()) {
        // Painted once every box of its group is laid (BackedText).
        hold_painted_text([this, face = &font, x, y, line = std::string(text), color, scale] {
            paint_font_text(*face, x, y, line, color, scale);
        });
        return;
    }
    auto& dest = paint_target();
    // The glyphs are drawn into a buffer with room above the pen row for
    // the font's lift, and two rows of margin around them.
    const int lift = oa::formats::fnt::row_lift(font);
    const int pen_row = 2 + std::max(0, lift);
    const auto text_w = static_cast<int>(oa::formats::fnt::measure_text(font, text)) + 4;
    const auto text_h = static_cast<int>(oa::formats::fnt::line_height(font)) + 4 + std::abs(lift);
    if (text_w <= 0 || text_h <= 0)
        return;
    thread_local std::vector<uint8_t> indices;
    thread_local std::vector<uint8_t> coverage;
    const auto pixel_count = static_cast<std::size_t>(text_w) * static_cast<std::size_t>(text_h);
    indices.assign(pixel_count, 0);
    coverage.assign(pixel_count, 0);
    const oa::formats::fnt::IndexedSurface target{
        static_cast<uint32_t>(text_w),
        static_cast<uint32_t>(text_h),
        static_cast<std::size_t>(text_w),
        indices,
        coverage
    };
    // The text is measured before it is drawn; where the pen stops is not
    // needed.
    std::ignore = oa::formats::fnt::raster_text(target, font, text, 0, pen_row);
    // The enlarged columns that land on the target; each covered glyph
    // column paints its `scale` of them, as far as they reach.
    const int first_column = std::max(0, -x);
    const int end_column = std::min(text_w * scale, static_cast<int>(dest.width) - x);
    if (first_column >= end_column)
        return;
    const int first_texel = first_column / scale;
    for (int row = 0; row < text_h * scale; ++row) {
        const int py = y + row - pen_row * scale;
        if (py < 0 || py >= static_cast<int>(dest.height))
            continue;
        auto* out = dest.rgb.data() + (static_cast<std::size_t>(py) * dest.width) * 3U;
        const auto* cover = coverage.data() + static_cast<std::size_t>(row / scale) * text_w;
        int texel = first_texel;
        for (int column = first_column; column < end_column; ++texel) {
            const int texel_end = std::min(end_column, (texel + 1) * scale);
            if (cover[texel] == 0) {
                column = texel_end;
                continue;
            }
            auto* pixel = out + static_cast<std::size_t>(x + column) * 3U;
            for (; column < texel_end; ++column, pixel += 3) {
                pixel[0] = color[0];
                pixel[1] = color[1];
                pixel[2] = color[2];
            }
        }
    }
}

void Runtime::load_side_hud() {
    side_hud_ = {};
    try {
        // The SIDEDATA the side table was read from.
        const auto data = assets_.read(side_data_path()).bytes;
        const std::string_view text(reinterpret_cast<const char*>(data.data()), data.size());
        oa::ui::hud::SideLayout layout;
        // The viewed player's own SIDEn section.
        if (!oa::ui::hud::parse_side_layout(text, static_cast<int32_t>(match_view_side()), layout))
            return;
        const auto rect = [](const oa::ui::hud::Rect& r) {
            return HudRect{r.x, r.y, r.width, r.height};
        };
        side_hud_.metal_color = layout.metal_color;
        side_hud_.energy_color = layout.energy_color;
        side_hud_.metal_bar = rect(layout.metal_bar);
        side_hud_.energy_bar = rect(layout.energy_bar);
        side_hud_.metal_num_x = layout.metal_num_x;
        side_hud_.metal_num_y = layout.metal_num_y;
        side_hud_.metal_max_x = layout.metal_max_x;
        side_hud_.metal_max_y = layout.metal_max_y;
        side_hud_.metal_zero_x = layout.metal_zero_x;
        side_hud_.metal_zero_y = layout.metal_zero_y;
        side_hud_.metal_produced_x = layout.metal_produced_x;
        side_hud_.metal_produced_y = layout.metal_produced_y;
        side_hud_.metal_consumed_x = layout.metal_consumed_x;
        side_hud_.metal_consumed_y = layout.metal_consumed_y;
        side_hud_.energy_num_x = layout.energy_num_x;
        side_hud_.energy_num_y = layout.energy_num_y;
        side_hud_.energy_max_x = layout.energy_max_x;
        side_hud_.energy_max_y = layout.energy_max_y;
        side_hud_.energy_zero_x = layout.energy_zero_x;
        side_hud_.energy_zero_y = layout.energy_zero_y;
        side_hud_.energy_produced_x = layout.energy_produced_x;
        side_hud_.energy_produced_y = layout.energy_produced_y;
        side_hud_.energy_consumed_x = layout.energy_consumed_x;
        side_hud_.energy_consumed_y = layout.energy_consumed_y;
        side_hud_.unit_name = rect(layout.unit_name);
        side_hud_.damage_bar = rect(layout.damage_bar);
        side_hud_.unit_metal_make = rect(layout.unit_metal_make);
        side_hud_.unit_metal_use = rect(layout.unit_metal_use);
        side_hud_.unit_energy_make = rect(layout.unit_energy_make);
        side_hud_.unit_energy_use = rect(layout.unit_energy_use);
        side_hud_.logo = rect(layout.logo);
        side_hud_.logo2 = rect(layout.logo2);
        side_hud_.mission_text = rect(layout.mission_text);
        side_hud_.unit_name2 = rect(layout.unit_name2);
        side_hud_.damage_bar2 = rect(layout.damage_bar2);
        side_hud_.name = rect(layout.name);
        side_hud_.description = rect(layout.description);
    } catch (const std::exception& error) {
        std::cerr << "sidedata HUD unavailable: " << error.what() << '\n';
    }
}

void Runtime::paint_on(PaintLayer layer) {
    if (layer == PaintLayer::hud) {
        overlay_target_ = &match_hud_cpu_;
        hud_source_space_ = true;
        paint_origin_ = {};
        return;
    }
    overlay_target_ = &match_world_cpu_;
    hud_source_space_ = false;
    paint_origin_ = {match_layout_.left, match_layout_.top};
}

renderer::Surface& Runtime::paint_target() {
    return overlay_target_ ? *overlay_target_ : surface_;
}

oa::ui::display_layout::Point Runtime::canvas_paint(int x, int y) const {
    return {x - paint_origin_.x, y - paint_origin_.y};
}

int Runtime::hud_text_scale() const {
    return std::max(1, static_cast<int>(std::lround(match_layout_.scale)));
}

const oa::formats::fnt::Font* Runtime::match_label_font() const {
    return match_small_font_ ? &*match_small_font_ : (match_hud_ ? &match_hud_->font : nullptr);
}

void Runtime::fill_hud_rect(int x, int y, int width, int height, uint8_t palette_index) {
    const auto pal = static_cast<std::size_t>(palette_index) * 4U;
    if (pal + 2 >= match_palette_.size() || width <= 0 || height <= 0)
        return;
    const std::array<uint8_t, 3> color{
        match_palette_[pal], match_palette_[pal + 1], match_palette_[pal + 2]
    };
    auto& dest = paint_target();
    // The rectangle cut to the target, then each of its rows filled.
    const int left = std::max(x, 0);
    const int top = std::max(y, 0);
    const int right = static_cast<int>(
        std::min<int64_t>(static_cast<int64_t>(x) + width, static_cast<int64_t>(dest.width))
    );
    const int bottom = static_cast<int>(
        std::min<int64_t>(static_cast<int64_t>(y) + height, static_cast<int64_t>(dest.height))
    );
    if (left >= right || top >= bottom)
        return;
    for (int py = top; py < bottom; ++py) {
        uint8_t* out =
            dest.rgb.data() +
            (static_cast<std::size_t>(py) * dest.width + static_cast<std::size_t>(left)) * 3U;
        for (int px = left; px < right; ++px, out += 3) {
            out[0] = color[0];
            out[1] = color[1];
            out[2] = color[2];
        }
    }
}

const oa::formats::fnt::Font* Runtime::overlay_font(OverlayFont font) {
    return font == OverlayFont::message_log ? &message_font() : match_label_font();
}

void Runtime::draw_extension_overlay() {
    if (extension_.draw_match_overlay == nullptr || !match_)
        return;
    // Its lines step by the game fonts' heights.
    const PanelText panel(*this);
    MatchOverlay overlay{};
    overlay.painter = this;
    overlay.game = &match_->state().game;
    // Over the battlefield, clear of the touch controls while they are on.
    const auto area = overlay_area();
    const auto corner = canvas_paint(area.x, area.y);
    overlay.left = corner.x;
    overlay.top = corner.y;
    overlay.bottom = canvas_paint(area.x, area.y + area.height).y;
    overlay.scale = hud_text_scale();
    // A font's height is the low byte of its header's first word, which the
    // game steps from one line to the next by; the conversion keeps that byte.
    overlay.font_height = [](void* painter, OverlayFont font) -> uint8_t {
        const auto* face = static_cast<Runtime*>(painter)->overlay_font(font);
        return face != nullptr ? static_cast<uint8_t>(face->nominal_height) : 0;
    };
    overlay.draw_text =
        [](void* painter, OverlayFont font, int x, int y, const char* text, uint8_t palette_index) {
            auto& runtime = *static_cast<Runtime*>(painter);
            runtime.draw_match_text(
                runtime.overlay_font(font),
                x,
                y,
                text != nullptr ? text : "",
                palette_index,
                runtime.hud_text_scale()
            );
        };
    overlay.fill_rect =
        [](void* painter, int x, int y, int width, int height, uint8_t palette_index) {
            static_cast<Runtime*>(painter)->fill_hud_rect(x, y, width, height, palette_index);
        };
    // The OA UI kit's components, crisp at the HUD's scale in the game fonts,
    // on the same painter, each clipped to the battlefield.
    static constexpr auto kit_canvas_at = [](Runtime& runtime, int x, int y) {
        const auto area = runtime.overlay_area();
        const auto corner = runtime.canvas_paint(area.x, area.y);
        return overlay_kit_canvas(
            runtime.paint_target(),
            runtime.engine_settings_fonts(),
            {x, y},
            runtime.hud_text_scale(),
            {corner.x, corner.y, area.width, area.height}
        );
    };
    overlay.kit_text_width = [](void* painter, kit::FontRole font, const char* text) -> int {
        auto& runtime = *static_cast<Runtime*>(painter);
        const kit::Fonts* fonts = runtime.engine_settings_fonts();
        if (fonts == nullptr || text == nullptr)
            return 0;
        return kit::text_width(*fonts, font, text) * runtime.hud_text_scale();
    };
    overlay.draw_kit_text = [](void* painter, kit::FontRole font, int x, int y, const char* text) {
        if (text == nullptr)
            return;
        const kit::Canvas canvas = kit_canvas_at(*static_cast<Runtime*>(painter), x, y);
        if (canvas.fonts == nullptr)
            return;
        const int32_t line = font == kit::FontRole::regular ? kit::compact_metrics.regular_line
                                                            : kit::compact_metrics.small_line;
        kit::box_text(
            canvas,
            font,
            text,
            {0, 0, kit::text_width(*canvas.fonts, font, text), line},
            kit::Align::left,
            kit::colour::text
        );
    };
    overlay.draw_chip = [](void* painter, int x, int y, const kit::ChipLook* chip) {
        if (chip == nullptr)
            return;
        const kit::Canvas canvas = kit_canvas_at(*static_cast<Runtime*>(painter), x, y);
        const int32_t width = canvas.fonts != nullptr ? kit::chip_width(*canvas.fonts, *chip)
                                                      : 2 * kit::compact_metrics.chip_padding;
        kit::draw_chip(canvas, {0, 0, width, kit::compact_metrics.chip_height}, *chip);
    };
    overlay.draw_progress =
        [](void* painter, int x, int y, int width, int height, int32_t thousandths) {
            auto& runtime = *static_cast<Runtime*>(painter);
            const int scale = runtime.hud_text_scale();
            const kit::Rect bar{0, 0, width / scale, height / scale};
            if (bar.width <= 0 || bar.height <= 0)
                return;
            const kit::Canvas canvas = kit_canvas_at(runtime, x, y);
            if (thousandths == kOverlayProgressBusy) {
                draw_busy_progress(canvas, bar);
                return;
            }
            kit::draw_progress(
                canvas,
                bar,
                std::clamp(thousandths, int32_t{0}, kOverlayProgressWhole),
                kOverlayProgressWhole
            );
        };
    overlay.draw_hover_card = [](void* painter, int x, int y, const kit::HoverCardLook* card) {
        if (card == nullptr)
            return;
        const kit::Canvas canvas = kit_canvas_at(*static_cast<Runtime*>(painter), x, y);
        if (canvas.fonts == nullptr)
            return;
        const kit::Point size = kit::hover_card_size(*canvas.fonts, *card);
        kit::draw_hover_card(canvas, {0, 0, size.x, size.y}, *card);
    };
    call_hook_or_report<&Extension::draw_match_overlay>(
        extension_, hook_error_report(), *this, overlay
    );
}

oa::ui::display_layout::Point Runtime::hud_canvas(int x, int y) const {
    if (hud_source_space_)
        return {x, y};
    const auto canvas = oa::ui::display_layout::source_to_canvas(match_layout_, x, y);
    return canvas_paint(canvas.x, canvas.y);
}

void Runtime::draw_hud_label(int x, int y, std::string_view text, uint8_t palette_index) {
    const auto point = hud_canvas(x, y);
    draw_match_label(point.x, point.y, text, palette_index);
}

void Runtime::draw_match_label_right(int x, int y, std::string_view text, uint8_t palette_index) {
    const oa::formats::fnt::Font* font = match_label_font();
    if (font == nullptr)
        return;
    // Measured in the side's font; a side that names none gives no width.
    const auto width = match_side_names_font_ ? match_text_width(*font, text, 1) : 0;
    const auto point = hud_canvas(x, y);
    draw_match_label(point.x - width, point.y, text, palette_index);
}

void Runtime::draw_hud_label_centered(int x, int y, std::string_view text, uint8_t palette_index) {
    const oa::formats::fnt::Font* font = match_label_font();
    if (font == nullptr)
        return;
    // Measured in the side's font; a side that names none gives no width.
    const auto width = match_side_names_font_ ? match_text_width(*font, text, 1) : 0;
    draw_hud_label(x - width / 2, y, text, palette_index);
}

void Runtime::fill_source_rect(int x, int y, int width, int height, uint8_t palette_index) {
    if (hud_source_space_) {
        fill_hud_rect(x, y, std::max(1, width), std::max(1, height), palette_index);
        return;
    }
    const auto rect = oa::ui::display_layout::source_rect_to_canvas(
        match_layout_, x, y, std::max(0, width), std::max(0, height)
    );
    const auto origin = canvas_paint(rect.x, rect.y);
    fill_hud_rect(
        origin.x, origin.y, std::max(1, rect.width), std::max(1, rect.height), palette_index
    );
}

void Runtime::stamp_shape_marker(
    int x, int y, int player, uint8_t palette_index, int scale, bool plate
) {
    if (!oa::present::colour_vision::shape_cues_active() || player < 0 || player >= OA_PLAYER_COUNT)
        return;
    auto& dest = paint_target();
    if (dest.rgb.empty() || dest.width == 0 || dest.height == 0)
        return;
    const auto ink = palette_rgb(palette_index);
    oa::ui::hud::stamp_player_marker(
        dest.rgb.data(),
        static_cast<int32_t>(dest.width),
        static_cast<int32_t>(dest.height),
        x,
        y,
        player,
        ink[0],
        ink[1],
        ink[2],
        scale,
        plate
    );
}

int Runtime::draw_unit_counters(const oa::Unit& unit, int x, int y) {
    const auto& rule = ui_rules().unit_counters;
    if (!rule.enabled || !oa::ui::hud::draws_health_bar(match_->state(), unit))
        return 0;
    const oa::formats::fnt::Font* font = match_label_font();
    if (font == nullptr)
        return 0;
    const auto lines = oa::ui::hud::unit_counter_lines(
        match_->state(),
        unit,
        match_->queued_build_count(unit.id, 0),
        {rule.stockpile, rule.transport}
    );
    constexpr int bar_gap = 1;     // rows from the first line's foot to the bar's centre
    constexpr uint8_t outline = 0; // the palette's black
    const int height = static_cast<int>(oa::formats::fnt::line_height(*font));
    const int lowest = y - height - bar_gap;
    int top = lowest;
    const auto draw = [&](const std::string& line, int32_t colour) {
        if (line.empty())
            return;
        const int left = x - match_text_width(*font, line, 1) / 2;
        for (int row = -1; row <= 1; ++row)
            for (int column = -1; column <= 1; ++column)
                if (row != 0 || column != 0)
                    draw_match_label(left + column, top + row, line, outline);
        draw_match_label(left, top, line, static_cast<uint8_t>(colour));
        top -= height + 1;
    };
    draw(lines.stockpile, rule.stockpile_colour);
    draw(lines.transport, rule.transport_colour);
    return lowest - top;
}

int Runtime::draw_reload_bar(
    const oa::Unit& unit, int x, int y, const oa::ui::hud::HealthBarSize& size
) {
    const auto& world = match_->state();
    oa::ui::hud::HealthBar bar{};
    if (!ui_rules().reload_bars.enabled || !oa::ui::hud::draws_health_bar(world, unit) ||
        !oa::ui::hud::unit_reload_bar(world, unit, match_->rules_view(), x, y, bar, size))
        return 0;
    const auto fill = [this](const oa::Rect32& rect, uint8_t color) {
        if (rect.x2 >= rect.x1)
            fill_hud_rect(rect.x1, rect.y1, rect.x2 - rect.x1 + 1, rect.y2 - rect.y1 + 1, color);
    };
    fill(bar.trough, bar.trough_color);
    fill(bar.fill, bar.fill_color);
    return bar.trough.y2 - bar.trough.y1 + 1;
}

uint16_t Runtime::self_destruct_count(uint16_t id) const {
    return ui_rules().self_destruct_countdown.enabled ? match_->self_destruct_remaining(id)
                                                      : uint16_t{0};
}

void Runtime::draw_self_destruct_count(uint16_t count, int x, int y, int raised) {
    constexpr int label_left = 4;     // columns from the first digit's left to the bar's centre
    constexpr int countdown_gap = 10; // rows from the digits' top to the bar's
    if (count == 0)
        return;
    const auto bar = oa::ui::hud::health_bar_size(match_zoom());
    draw_match_label(
        x - label_left, y - bar.half_height - countdown_gap - raised, std::to_string(count), 1
    );
}

uint8_t Runtime::squad_digit_colour() const {
    constexpr uint8_t game_colour = 255;
    const auto& rule = ui_rules().unit_counters;
    return rule.enabled ? static_cast<uint8_t>(rule.group_colour) : game_colour;
}

void Runtime::notch_health_bar(const oa::ui::hud::HealthBar& bar) {
    if (!oa::present::colour_vision::shape_cues_active())
        return;
    const oa::ui::hud::BarNotches marks = oa::ui::hud::health_bar_notches(bar);
    const auto paint = [this, color = bar.trough_color](const oa::ui::hud::BarNotch& mark) {
        if (mark.width > 0 && mark.height > 0)
            fill_hud_rect(mark.x, mark.y, mark.width, mark.height, color);
    };
    paint(marks.one_third);
    paint(marks.two_thirds);
}

void Runtime::draw_player_mark(const oa::Player& player, const HudRect& at) {
    if (at.width <= 0 || at.height <= 0)
        return;
    if (oa::present::colour_vision::shape_cues_active() && player.index < OA_PLAYER_COUNT &&
        match_) {
        const uint8_t colour = oa::ui::hud::player_dot_color(match_->state(), player.index);
        stamp_shape_marker(
            at.x + at.width / 2, at.y + at.height / 2, static_cast<int>(player.index), colour
        );
        return;
    }
    const auto logo = player_logo_frame(player);
    if (!logo || logo->width == 0 || logo->height == 0)
        return;
    // The emblem is stretched up to its place's last column and row, which
    // stay bare.
    const auto width = std::max(1, at.width - 1);
    const auto height = std::max(1, at.height - 1);
    // A 16.16 step cut short of the ratio: where the two meet on a whole
    // pixel, the one before it shows.
    constexpr uint32_t kStepShift = 16;
    const auto column_step =
        (static_cast<uint32_t>(logo->width) << kStepShift) / static_cast<uint32_t>(width);
    const auto row_step =
        (static_cast<uint32_t>(logo->height) << kStepShift) / static_cast<uint32_t>(height);
    for (int row = 0; row < height; ++row) {
        for (int column = 0; column < width; ++column) {
            const std::size_t source =
                std::size_t{(static_cast<uint32_t>(row) * row_step) >> kStepShift} * logo->width +
                ((static_cast<uint32_t>(column) * column_step) >> kStepShift);
            if (source < logo->coverage.size() && logo->coverage[source] != 0)
                fill_source_rect(at.x + column, at.y + row, 1, 1, logo->pixels[source]);
        }
    }
}

void Runtime::draw_sidedata_bar(
    const HudRect& bar, float shown, float capacity, float threshold, float store, uint8_t color
) {
    if (bar.width <= 0 || bar.height <= 0)
        return;
    const auto columns = oa::ui::hud::trough_columns(
        shown, capacity, threshold, store, bar.x, bar.x + bar.width - 1
    );
    if (columns.fill)
        fill_source_rect(bar.x, bar.y, columns.fill_right - bar.x + 1, bar.height, color);
    if (columns.marker)
        fill_source_rect(
            columns.marker_left,
            bar.y,
            3,
            bar.height,
            oa::ui::hud::readout_color(match_->state().game, oa::ui::hud::kReadoutConsumedColor)
        );
}

bool Runtime::resource_bar_waits(uint8_t viewer) {
    if (!loaded_economy_ || viewer >= loaded_economy_->next_ticks.size())
        return false;
    const auto& game = match_->state().game;
    // A player who is out of the game has no more passes to wait for.
    if (game.tick <= loaded_economy_->last_tick &&
        game.players[viewer].next_economy_tick == loaded_economy_->next_ticks[viewer])
        return true;
    loaded_economy_.reset();
    return false;
}

void Runtime::draw_resource_readout() {
    const auto viewer = match_view_player();
    if (viewer >= OA_PLAYER_COUNT)
        return;
    auto& game = match_->state().game;
    // The readout stores its refresh tick on the player. A replay's player
    // record is the simulation's, so that tick is kept on a copy.
    const bool replay = (current_extension_state() & extension_state::replay) != 0;
    Player shown = game.players[viewer];
    Player& player = replay ? shown : game.players[viewer];
    // A recorded player settles no economy here: the replay's rates come from
    // the recording's economy records, as its stats panel shows them.
    if (replay && replay_shown_[viewer].income) {
        const ReplayShownSlot& rates = replay_shown_[viewer];
        shown.metal_produced = rates.metal;
        shown.energy_produced = rates.energy;
        shown.metal_requested = rates.metal_used;
        shown.energy_requested = rates.energy_used;
    }
    auto& readout = game.resource_readout;
    // The readout eases as often a second at any frame rate (take_readout_eases).
    for (uint32_t ease = take_readout_eases(); ease != 0; --ease)
        oa::ui::hud::update_resource_readout(readout, player, game.tick);
    if (resource_bar_waits(viewer))
        return;
    // PANELTOP already contains the METAL/ENERGY chrome; SIDEDATA.TDF names the
    // colour block, the fill troughs, the stored and capacity numbers, and
    // the produced and consumed readouts.
    draw_player_mark(player, side_hud_.logo);
    const auto text_color = oa::ui::hud::readout_color(game, oa::ui::hud::kReadoutTextColor);
    const auto whole = [](float value) { return std::to_string(static_cast<int>(value)); };
    const auto label = [this](int x, int y, const oa::ui::hud::RateText& rate) {
        draw_hud_label(x, y, rate.text, rate.color);
    };
    draw_sidedata_bar(
        side_hud_.energy_bar,
        readout.energy,
        player.energy_storage,
        player.energy_share_threshold,
        player.energy,
        side_hud_.energy_color
    );
    draw_hud_label(
        side_hud_.energy_num_x, side_hud_.energy_num_y, whole(readout.energy), text_color
    );
    draw_hud_label(side_hud_.energy_zero_x, side_hud_.energy_zero_y, "0", text_color);
    draw_match_label_right(
        side_hud_.energy_max_x, side_hud_.energy_max_y, whole(player.energy_storage), text_color
    );
    label(
        side_hud_.energy_produced_x,
        side_hud_.energy_produced_y,
        oa::ui::hud::format_energy_rate(game, readout.energy_produced, true)
    );
    label(
        side_hud_.energy_consumed_x,
        side_hud_.energy_consumed_y,
        oa::ui::hud::format_energy_rate(game, readout.energy_requested, false)
    );
    draw_sidedata_bar(
        side_hud_.metal_bar,
        readout.metal,
        player.metal_storage,
        player.metal_share_threshold,
        player.metal,
        side_hud_.metal_color
    );
    draw_hud_label(side_hud_.metal_num_x, side_hud_.metal_num_y, whole(readout.metal), text_color);
    draw_hud_label(side_hud_.metal_zero_x, side_hud_.metal_zero_y, "0", text_color);
    draw_match_label_right(
        side_hud_.metal_max_x, side_hud_.metal_max_y, whole(player.metal_storage), text_color
    );
    label(
        side_hud_.metal_produced_x,
        side_hud_.metal_produced_y,
        oa::ui::hud::format_metal_rate(game, readout.metal_produced, true)
    );
    label(
        side_hud_.metal_consumed_x,
        side_hud_.metal_consumed_y,
        oa::ui::hud::format_metal_rate(game, readout.metal_requested, false)
    );
}

void Runtime::draw_unit_rates(const oa::Unit& unit, int lowered) {
    const auto rate = [this, lowered](const HudRect& at, float amount, bool metal, bool produced) {
        const auto text =
            oa::ui::hud::format_unit_rate(match_->state().game, amount, metal, produced);
        const auto point = hud_canvas(at.x, at.y);
        draw_match_label(point.x, point.y + lowered, text.text, text.color);
    };
    rate(side_hud_.unit_energy_make, unit.economy.energy.last_produced, false, true);
    rate(side_hud_.unit_energy_use, unit.economy.energy.last_requested, false, false);
    rate(side_hud_.unit_metal_make, unit.economy.metal.last_produced, true, true);
    rate(side_hud_.unit_metal_use, unit.economy.metal.last_requested, true, false);
}

namespace {

namespace hud = oa::ui::hud;

// The unit panel's view of a unit's order queues: the primary queue's
// records, and the secondary queue's with the stockpile build's progress
// (its third word, which saved orders carry).
struct PanelQueues {
    oa::sim::match_runtime::Match* match{};
    std::vector<hud::OrderOverlay> primary{};
    std::vector<hud::OrderOverlay> secondary{};
};

// Bit of an order's flags that puts it on the secondary queue.
constexpr uint8_t kSecondaryQueueOrder = 0x04;
// Records of a primary queue read before the head: only the head is shown.
constexpr std::size_t kPanelQueueHead = 1;

/// Returns a unit's head order (primary) or its secondary queue as the panel
/// reads them, rebuilt into the PanelQueues `user` holds.
hud::OrderOverlay* panel_orders(void* user, const oa::Unit& unit, bool secondary) {
    auto& queues = *static_cast<PanelQueues*>(user);
    auto& world = queues.match->state();
    auto& nodes = secondary ? queues.secondary : queues.primary;
    nodes.clear();
    if (!secondary) {
        std::array<oa::sim::match_runtime::Match::OrderRecordView, kPanelQueueHead> records{};
        const auto count =
            queues.match->queue_records(unit.id, false, records.data(), records.size());
        for (std::size_t index = 0; index < count; ++index) {
            auto& node = nodes.emplace_back();
            node.mission = records[index].kind;
            node.unit = oa::world_unit_at(&world, unit.id);
            node.target = records[index].target != 0
                              ? oa::world_unit_at(&world, records[index].target)
                              : nullptr;
            node.parameter = static_cast<uint32_t>(records[index].parameter_1);
            node.state = records[index].flags;
        }
    } else {
        struct Walk {
            std::vector<hud::OrderOverlay>* nodes{};
            oa::World* world{};
            uint16_t unit{};
        } walk{&nodes, &world, unit.id};

        queues.match->visit_saved_orders(
            unit.id,
            [](void* context,
               const oa::data::persist::SavedOrder* order,
               const oa::data::persist::SavedGoal*) {
                auto& walk = *static_cast<Walk*>(context);
                if (order == nullptr || (order->flags & kSecondaryQueueOrder) == 0)
                    return;
                auto& node = walk.nodes->emplace_back();
                node.mission = order->kind;
                node.unit = oa::world_unit_at(walk.world, walk.unit);
                node.target = order->target_id != 0
                                  ? oa::world_unit_at(walk.world, order->target_id)
                                  : nullptr;
                node.parameter = static_cast<uint32_t>(order->parameter_1);
                node.progress = order->parameter_3;
                node.state = order->flags;
            },
            &walk
        );
    }
    for (std::size_t index = 0; index < nodes.size(); ++index)
        nodes[index].next = index + 1 < nodes.size() ? &nodes[index + 1] : nullptr;
    return nodes.empty() ? nullptr : nodes.data();
}

} // namespace

const char* Runtime::hovered_gadget_name() const {
    if (screen_ != Screen::match || !hovered_ || !match_hud_ ||
        *hovered_ >= match_hud_->layout.gadgets.size())
        return nullptr;
    return match_hud_->layout.gadgets[*hovered_].common.name.c_str();
}

bool Runtime::draw_dead_unit_panel() {
    const auto& world = match_->state();
    const auto& shown = shown_unit_panel_;
    if (shown.panel.unit == 0 || shown.health > 0 || shown.panel.mission_text[0] != '\0' ||
        world.game.tick != shown.tick + 1U)
        return false;
    const auto* unit = oa::world_unit_at(&world, shown.panel.unit);
    if (unit == nullptr || unit->type_index != 0)
        return false;
    // The panel's light grey, as draw_unit_panel's.
    constexpr uint8_t text_color = 83;
    const PanelText in_bar(*this, hud_canvas(0, oa::ui::display_layout::kSourceBottomBarY).y);
    draw_hud_label_centered(
        side_hud_.unit_name.x, side_hud_.unit_name.y, shown.panel.name, text_color
    );
    const auto& bar = side_hud_.damage_bar;
    if (shown.panel.show_damage && bar.width > 0 && bar.height > 0)
        oa::present::world_renderer::overlay_meter_bar(
            source_overlay_raster(),
            nullptr,
            shown.health,
            shown.max_damage,
            {bar.x, bar.y, bar.x + bar.width - 1, bar.y + bar.height - 1},
            world.game.ui_colors,
            0
        );
    if (shown.panel.logo_player < OA_PLAYER_COUNT)
        draw_player_mark(world.game.players[shown.panel.logo_player], side_hud_.logo2);
    return true;
}

void Runtime::draw_unit_panel() {
    unit_panel_hover_name_.clear();
    unit_panel_hover_description_.clear();
    // The team menu takes the bottom bar in place of the panel's lines, and
    // debug key 'i''s information the whole bar. The open unit info panel has
    // the pointer: over one of its controls the bar shows that control's unit,
    // and none of them is a unit's button.
    if (!match_ || team_menu_on_bar() || draw_debug_information() || pointer_on_unit_info_control())
        return;
    auto& world = match_->state();
    const bool debug_keys =
        (world.game.outcome_flags & oa::ui::console::outcome_flag::debug_keys) != 0;
    // The panel's light grey: names, the status word and a feature's worth.
    constexpr uint8_t text_color = 83;
    const auto text_at = [this](const HudRect& at, std::string_view text) {
        draw_hud_label(at.x, at.y, text, text_color);
    };
    const auto meter = [this, &world](const HudRect& at, int32_t value, int32_t maximum) {
        if (at.width <= 0 || at.height <= 0)
            return;
        oa::present::world_renderer::overlay_meter_bar(
            source_overlay_raster(),
            nullptr,
            value,
            maximum,
            {at.x, at.y, at.x + at.width - 1, at.y + at.height - 1},
            world.game.ui_colors,
            0
        );
    };
    // A gadget under the pointer. An order button shows its action's name,
    // and its description ending with the chord that fires it now. A build
    // button shows its unit's cost line, ending with its cell's chord when
    // that cell's key fires now, and the unit's description. Any other
    // gadget shows nothing.
    if (const char* button = hovered_gadget_name()) {
        // The lines are kept as the player reads them and drawn as game
        // text, which the panel's font reads in the game's code page.
        const bool utf8 = game_text_utf8();
        const std::string pattern{
            oa::data::languages::interface_text(oa::ui::key_editor::words::help_chord)
        };
        const std::string_view action = order_gadget_action(*hovered_);
        if (const oa::data::input_actions::Action* entry =
                action.empty() ? nullptr : oa::data::input_actions::find(action)) {
            const std::string chord = active_key_chord(action);
            // An action's words are Open Annihilation's, as the key editor
            // shows them, not the game data's.
            unit_panel_hover_name_ = oa::data::languages::interface_text(entry->words.name);
            unit_panel_hover_description_ =
                oa::data::languages::interface_text(entry->words.description);
            if (!chord.empty())
                unit_panel_hover_description_ = oa::ui::key_editor::fill(
                    pattern, {{"description", unit_panel_hover_description_}, {"chord", chord}}
                );
            text_at(side_hud_.name, oa::present::encode_game_text(unit_panel_hover_name_, utf8));
            text_at(
                side_hud_.description,
                oa::present::encode_game_text(unit_panel_hover_description_, utf8)
            );
            return;
        }
        char line[hud::kPanelLineBytes];
        std::string_view description;
        if (hud::build_button_readout(world, button, line, sizeof line, &description)) {
            int32_t cell = 0;
            const std::vector<std::size_t> cells = build_cell_gadgets();
            for (std::size_t at = 0; at < cells.size() && at < 12; ++at) {
                if (cells[at] == *hovered_)
                    cell = static_cast<int32_t>(at) + 1;
            }
            const std::string chord = cell != 0 ? build_cell_chord(cell) : std::string{};
            // The cost line is game text already; the words round it are not.
            std::string drawn = line;
            unit_panel_hover_name_ = oa::present::decode_game_text(line, utf8);
            if (!chord.empty()) {
                drawn = oa::ui::key_editor::fill(
                    oa::present::encode_game_text(pattern, utf8),
                    {{"description", line}, {"chord", oa::present::encode_game_text(chord, utf8)}}
                );
                unit_panel_hover_name_ = oa::ui::key_editor::fill(
                    pattern, {{"description", unit_panel_hover_name_}, {"chord", chord}}
                );
            }
            unit_panel_hover_description_ = oa::present::decode_game_text(description, utf8);
            text_at(side_hud_.name, drawn);
            if (!description.empty())
                text_at(side_hud_.description, description);
        }
        return;
    }
    // The last unit stays in view over the bars, even with the menu open.
    // The menu's face and OA screens hide it. A feature needs the pointer
    // on the ground or the radar.
    const bool on_ground =
        battlefield_contains(pointer_x_, pointer_y_) || radar_contains(pointer_x_, pointer_y_);
    if (oa_layer().covers_pointer(pointer_x_, pointer_y_) ||
        (pause_menu_shown() && !on_ground && match_panel_contains(pointer_x_, pointer_y_)))
        return;
    // The panel's words in the player's language; each is copied or drawn
    // before the next is looked up.
    const hud::Localize localize = [](void* context, const char* text) -> const char* {
        auto& self = *static_cast<Runtime*>(context);
        self.unit_panel_word_ = self.translate_ui(text);
        return self.unit_panel_word_.c_str();
    };
    const auto cursor = world.game.cursor_unit_id;
    if (cursor == 0) {
        if (draw_dead_unit_panel())
            return;
        char line[hud::kPanelLineBytes];
        if (on_ground && hud::feature_readout(world, debug_keys, localize, this, line, sizeof line))
            text_at(side_hud_.name, line);
        return;
    }
    PanelQueues queues{match_.get()};
    hud::OverlayContext overlay{};
    overlay.world = &world;
    overlay.missions = hud::kMissionOverlays;
    overlay.sink.user = &queues;
    overlay.sink.orders = &panel_orders;
    hud::UnitPanelHooks hooks{};
    hooks.context = this;
    hooks.can_see = [](void* context, const oa::Player& viewer, const oa::Unit& unit) {
        auto& self = *static_cast<Runtime*>(context);
        try {
            return self.match_->unit_shown(viewer.index, unit.id);
        } catch (const std::exception&) {
            return false;
        }
    };
    hooks.localize = localize;
    const auto& ui = ui_rules();
    hooks.allied_units_shown = ui.allied_unit_display.enabled;
    hooks.viewer_allies_every_player =
        match_->slotless_viewer() == oa::sim::match_runtime::SlotlessViewer::ally_of_every_player;
    // The profile's status words, where they differ from 3.1c's.
    const auto texts = view_rules::profile_texts(mod_profile());
    hooks.nanolathing_status = texts.nanolathing_status;
    hooks.paralyzed_status = texts.paralyzed_status;
    if (ui.veterancy_label.enabled)
        hooks.veterancy_level = [](void* context, const oa::Unit& unit) -> uint32_t {
            const auto& self = *static_cast<Runtime*>(context);
            const auto& own =
                self.match_->rules_view().unit_type(unit.type_index).veterancy_thresholds;
            if (own.has_value())
                return hud::veterancy_label_level(
                    {own->items.data(), own->count}, unit.veteran_level
                );
            // A type without its own thresholds takes the profile's default list.
            const auto& defaults = self.match_->rules().veterancy.model.default_thresholds;
            std::array<uint16_t, 32> thresholds{};
            const auto count = std::min<std::size_t>(defaults.count, thresholds.size());
            for (std::size_t index = 0; index < count; ++index)
                thresholds[index] = static_cast<uint16_t>(defaults.items[index]);
            return hud::veterancy_label_level({thresholds.data(), count}, unit.veteran_level);
        };
    const auto panel =
        hud::unit_panel_snapshot(world, cursor, debug_keys, match_session_kind(), overlay, hooks);
    if (panel.unit == 0)
        return;
    // The status line stands one row under the bottom bar's top: its text
    // keeps within the bar.
    const PanelText in_bar(*this, hud_canvas(0, oa::ui::display_layout::kSourceBottomBarY).y);
    draw_hud_label_centered(side_hud_.unit_name.x, side_hud_.unit_name.y, panel.name, text_color);
    if (panel.unidentified)
        return;
    const auto* unit = oa::world_unit_at(&world, panel.unit);
    const auto* def = unit != nullptr ? oa::world_unit_def_of(&world, unit) : nullptr;
    if (unit == nullptr || def == nullptr)
        return;
    // Another machine's unit shows the health that machine told last.
    int16_t health = unit->health;
    if (const auto& shared = match_->multiplayer; shared.shown_health != nullptr)
        health = shared.shown_health(shared.context, unit->id).value_or(health);
    shown_unit_panel_ = {panel, health, static_cast<int32_t>(def->max_damage), world.game.tick};
    if (panel.show_damage)
        meter(side_hud_.damage_bar, health, static_cast<int32_t>(def->max_damage));
    if (panel.logo_player < OA_PLAYER_COUNT)
        draw_player_mark(world.game.players[panel.logo_player], side_hud_.logo2);
    // The status line, lowered to keep within the bar, takes the rate
    // figures under it down as far and one outline further, so that its
    // outline and shadow fall clear of their letters.
    int lowered = 0;
    if (const auto* font = match_label_font(); font != nullptr && panel.mission_text[0] != '\0')
        if (const int drop = panel_text_drop(
                *font,
                hud_canvas(side_hud_.mission_text.x, side_hud_.mission_text.y).y,
                panel.mission_text,
                1
            );
            drop > 0)
            lowered = drop + oa::present::text_border(1, oa::present::game_font_text_size);
    if (panel.show_rates)
        draw_unit_rates(*unit, lowered);
    if (panel.show_kills)
        draw_hud_label(
            side_hud_.damage_bar.x,
            side_hud_.damage_bar.y + side_hud_.damage_bar.height - 1 + 2,
            panel.kills,
            hud::readout_color(world.game, hud::kReadoutTextColor)
        );
    if (panel.mission_text[0] != '\0')
        draw_hud_label_centered(
            side_hud_.mission_text.x, side_hud_.mission_text.y, panel.mission_text, text_color
        );
    if (panel.second == hud::PanelSecondUnit::stockpile) {
        draw_hud_label_centered(
            side_hud_.unit_name2.x,
            side_hud_.unit_name2.y,
            hud::panel_stockpile_label(localize, this),
            text_color
        );
        meter(side_hud_.damage_bar2, panel.stockpile_percent, hud::kStockpileBarFull);
    } else if (panel.second == hud::PanelSecondUnit::target) {
        const auto* target = oa::world_unit_at(&world, panel.second_unit);
        const auto* target_def =
            target != nullptr ? oa::world_unit_def_of(&world, target) : nullptr;
        if (target_def != nullptr) {
            draw_hud_label_centered(
                side_hud_.unit_name2.x,
                side_hud_.unit_name2.y,
                oa::data::languages::unit_display_name(*target_def),
                text_color
            );
            if (panel.second_damage)
                meter(
                    side_hud_.damage_bar2,
                    target->health,
                    static_cast<int32_t>(target_def->max_damage)
                );
        }
    }
}

oa::present::world_renderer::OverlayRaster Runtime::source_overlay_raster() {
    oa::present::world_renderer::OverlayRaster raster;
    raster.user = this;
    raster.rect_outline = [](void* user, oa::Surface*, const oa::Rect32& r, uint8_t color) {
        auto& self = *static_cast<Runtime*>(user);
        if (r.x2 < r.x1 || r.y2 < r.y1)
            return;
        const int width = r.x2 - r.x1 + 1;
        const int height = r.y2 - r.y1 + 1;
        self.fill_source_rect(r.x1, r.y1, width, 1, color);
        self.fill_source_rect(r.x1, r.y2, width, 1, color);
        self.fill_source_rect(r.x1, r.y1, 1, height, color);
        self.fill_source_rect(r.x2, r.y1, 1, height, color);
    };
    raster.fill_rect = [](void* user, oa::Surface*, const oa::Rect32& r, uint8_t color) {
        if (r.x2 < r.x1 || r.y2 < r.y1)
            return;
        static_cast<Runtime*>(user)->fill_source_rect(
            r.x1, r.y1, r.x2 - r.x1 + 1, r.y2 - r.y1 + 1, color
        );
    };
    raster.text = [](void* user, oa::Surface*, const char* text, int32_t x, int32_t y) {
        auto& self = *static_cast<Runtime*>(user);
        self.draw_hud_label(x, y, text, self.ui_colors_[kUiColorText]);
    };
    return raster;
}

void Runtime::blit_match_minimap() {
    auto& radar = radar_state_;
    if (!match_ || radar.built_for != &match_->state() || radar.well == nullptr)
        return;
    auto& game = match_->state().game;
    const int pic_w = game.radar_width;
    const int pic_h = game.radar_height;
    if (pic_w <= 0 || pic_h <= 0)
        return;
    run_radar_ticks();
    if (const auto turned = turned_radar_outline(); turned != radar.turned_view) {
        radar.turned_view = turned;
        game.radar_blink_flags = static_cast<uint16_t>(
            game.radar_blink_flags | oa::present::world_renderer::radar_flag_redraw
        );
    }
    oa::present::world_renderer::radar_draw(
        game,
        radar.surfaces,
        *radar.well,
        *render_profile().minimap,
        radar.turned_view ? &*radar.turned_view : nullptr
    );
    const int off_x = game.radar_offset_x;
    const int off_y = game.radar_offset_y;
    renderer::Surface mini;
    mini.width = static_cast<uint32_t>(pic_w);
    mini.height = static_cast<uint32_t>(pic_h);
    mini.rgb.assign(static_cast<std::size_t>(pic_w) * static_cast<std::size_t>(pic_h) * 3U, 0);
    const auto* well = radar.well;
    for (int y = 0; y < pic_h; ++y) {
        const uint8_t* row = well->pixels + (off_y + y) * well->pitch + off_x;
        for (int x = 0; x < pic_w; ++x) {
            const auto pal = static_cast<std::size_t>(row[x]) * 4U;
            const auto di = (static_cast<std::size_t>(y) * static_cast<std::size_t>(pic_w) +
                             static_cast<std::size_t>(x)) *
                            3U;
            mini.rgb[di] = match_palette_[pal];
            mini.rgb[di + 1] = match_palette_[pal + 1];
            mini.rgb[di + 2] = match_palette_[pal + 2];
        }
    }
    if (oa::present::colour_vision::shape_cues_active()) {
        namespace wr = oa::present::world_renderer;
        // The saved picture keeps every logo. This copy drops each listed
        // unit's logo, stamps a compact marker, then puts back the radar's
        // own marks: the selection rings, the cursor logo and the mark colour.
        const std::vector<uint8_t> base = mini.rgb;
        const bool blink = (game.radar_blink_flags & wr::radar_flag_blink) != 0;
        const auto& world = match_->state();
        const oa::Surface* mapped = radar.surfaces.mapped;
        const uint8_t mark_index = game.ui_colors[wr::ui_color_radar_marks];
        const uint8_t sensor_index = game.ui_colors[wr::ui_color_sensor_range];
        const uint8_t jammer_index = game.ui_colors[wr::ui_color_jammer_range];
        const uint8_t interceptor_index = game.ui_colors[wr::ui_color_interceptor_range];
        const auto paint_from = [this, &mini](int x, int y, uint8_t index) {
            if (x < 0 || y < 0 || x >= static_cast<int>(mini.width) ||
                y >= static_cast<int>(mini.height))
                return;
            const auto pal = static_cast<std::size_t>(index) * 4U;
            const auto di =
                (static_cast<std::size_t>(y) * mini.width + static_cast<std::size_t>(x)) * 3U;
            mini.rgb[di] = match_palette_[pal];
            mini.rgb[di + 1] = match_palette_[pal + 1];
            mini.rgb[di + 2] = match_palette_[pal + 2];
        };
        const auto well_index = [&](int x, int y) -> uint8_t {
            return well->pixels[(off_y + y) * well->pitch + off_x + x];
        };
        const auto decode = [&](const oa::Sprite* sprite, std::vector<uint8_t>& indices) {
            indices.clear();
            if (sprite == nullptr || sprite->width == 0 || sprite->height == 0 ||
                sprite->data == nullptr)
                return false;
            const auto count = static_cast<std::size_t>(sprite->width) * sprite->height;
            if (sprite->encoding == OA_SPRITE_RAW) {
                const auto* bytes = static_cast<const uint8_t*>(sprite->data);
                indices.assign(bytes, bytes + count);
                return true;
            }
            if (sprite->encoding != OA_SPRITE_ROW_RLE)
                return false;
            const auto* start = static_cast<const uint8_t*>(sprite->data);
            const auto* file = radar.fx.bytes.data();
            const auto* end = file + radar.fx.bytes.size();
            if (start < file || start >= end)
                return false;
            return oa::present::colour_vision::decode_row_rle(
                std::span<const uint8_t>(start, static_cast<std::size_t>(end - start)),
                sprite->width,
                sprite->height,
                sprite->key,
                indices
            );
        };

        // A pixel erased with a logo stays erased. Restoring a mark copies
        // back every pixel of that palette index, and a logo can share one
        // (colour 2's body is the interceptor's index), so a mark returns
        // only where this mask is clear.
        std::vector<uint8_t> erased(
            static_cast<std::size_t>(pic_w) * static_cast<std::size_t>(pic_h), 0
        );
        const uint32_t listed =
            std::min(radar.hot_unit_count, static_cast<uint32_t>(radar.hot_units.size()));
        for (uint32_t index = 0; index < listed; ++index) {
            const oa::RadarHotUnit& hot = radar.hot_units[index];
            const oa::Unit* unit = oa::world_unit_at(&world, hot.unit_id);
            if (unit == nullptr || unit->type_index == 0 || unit->owner_index >= OA_PLAYER_COUNT)
                continue;
            // A unit hit in the last few seconds flashes as radar_compose_final
            // draws it: its bright blip is the one erased, and its marker
            // takes a lighter ink.
            const bool flashing = unit->damage_countdown != 0 && !blink;
            const int anchor_x = hot.x - off_x;
            const int anchor_y = hot.y - off_y;
            const uint8_t colour = oa::ui::hud::player_dot_color(world, unit->owner_index);
            auto ink = palette_rgb(colour);
            if (flashing)
                for (auto& channel : ink)
                    channel = static_cast<uint8_t>((channel + 255) / 2);
            const Player* owner = oa::world_player(&world, unit->owner_index);
            const PlayerSetupInfo* info =
                owner != nullptr ? oa::world_player_info(&world, owner) : nullptr;
            const int frame = info != nullptr ? static_cast<int>(info->color) : -1;
            std::vector<uint8_t> indices;
            const oa::Sprite* logo = oa::present::gaf_frame(radar.sprites.unit_logos, frame);
            if (flashing)
                if (const oa::Sprite* bright = oa::present::gaf_frame(radar.sprites.cursor_logo, 0))
                    logo = bright;
            if (decode(logo, indices) && mapped != nullptr) {
                const int left = anchor_x - logo->origin_x;
                const int top = anchor_y - logo->origin_y;
                for (int row = 0; row < static_cast<int>(logo->height); ++row) {
                    for (int column = 0; column < static_cast<int>(logo->width); ++column) {
                        const uint8_t pixel =
                            indices[static_cast<std::size_t>(row * logo->width + column)];
                        if (pixel == logo->key)
                            continue;
                        const int x = left + column;
                        const int y = top + row;
                        if (x < 0 || y < 0 || x >= pic_w || y >= pic_h)
                            continue;
                        if (well_index(x, y) != pixel)
                            continue;
                        const auto cell =
                            static_cast<std::size_t>(y) * static_cast<std::size_t>(pic_w) +
                            static_cast<std::size_t>(x);
                        erased[cell] = 1;
                        const int mapped_y = y < mapped->height ? y : 0;
                        const int mapped_x = x < mapped->width ? x : 0;
                        if (y < mapped->height && x < mapped->width)
                            paint_from(x, y, mapped->pixels[mapped_y * mapped->pitch + mapped_x]);
                    }
                }
            }
            oa::ui::hud::stamp_compact_marker(
                mini.rgb.data(),
                pic_w,
                pic_h,
                anchor_x,
                anchor_y,
                static_cast<int>(unit->owner_index),
                ink[0],
                ink[1],
                ink[2]
            );
        }
        const auto restore = [&](uint8_t index) {
            for (int y = 0; y < pic_h; ++y) {
                for (int x = 0; x < pic_w; ++x) {
                    if (well_index(x, y) != index)
                        continue;
                    const auto cell =
                        static_cast<std::size_t>(y) * static_cast<std::size_t>(pic_w) +
                        static_cast<std::size_t>(x);
                    if (erased[cell] != 0)
                        continue;
                    const auto di = cell * 3U;
                    mini.rgb[di] = base[di];
                    mini.rgb[di + 1] = base[di + 1];
                    mini.rgb[di + 2] = base[di + 2];
                }
            }
        };
        restore(sensor_index);
        restore(jammer_index);
        restore(interceptor_index);
        if (const oa::Unit* cursor = oa::world_unit_at(&world, game.cursor_unit_id);
            cursor != nullptr) {
            for (uint32_t index = 0; index < listed; ++index) {
                const oa::RadarHotUnit& hot = radar.hot_units[index];
                if (hot.unit_id != cursor->id)
                    continue;
                std::vector<uint8_t> indices;
                const oa::Sprite* sprite = oa::present::gaf_frame(radar.sprites.cursor_logo, 0);
                if (!decode(sprite, indices))
                    break;
                const int left = hot.x - off_x - sprite->origin_x;
                const int top = hot.y - off_y - sprite->origin_y;
                for (int row = 0; row < static_cast<int>(sprite->height); ++row) {
                    for (int column = 0; column < static_cast<int>(sprite->width); ++column) {
                        if (indices[static_cast<std::size_t>(row * sprite->width + column)] ==
                            sprite->key)
                            continue;
                        const int x = left + column;
                        const int y = top + row;
                        if (x < 0 || y < 0 || x >= pic_w || y >= pic_h)
                            continue;
                        const auto cell =
                            static_cast<std::size_t>(y) * static_cast<std::size_t>(pic_w) +
                            static_cast<std::size_t>(x);
                        if (erased[cell] != 0)
                            continue;
                        const auto di = cell * 3U;
                        mini.rgb[di] = base[di];
                        mini.rgb[di + 1] = base[di + 1];
                        mini.rgb[di + 2] = base[di + 2];
                    }
                }
                break;
            }
        }
        restore(mark_index);
    }
    const auto origin = hud_canvas(off_x, off_y);
    const auto extent = hud_canvas(off_x + pic_w, off_y + pic_h);
    const int dest_w = std::max(1, extent.x - origin.x);
    const int dest_h = std::max(1, extent.y - origin.y);
    scale_blit(paint_target(), mini, origin.x, origin.y, dest_w, dest_h, 0, 0, pic_w, pic_h);
    // Radar clicks arrive in canvas pixels, wherever the picture is painted;
    // on the phone layout only while a placed region shows the minimap (the
    // build drawer covers it while open).
    auto hit =
        oa::ui::display_layout::source_rect_to_canvas(match_layout_, off_x, off_y, pic_w, pic_h);
    if (oa::ui::display_layout::placed_mode(match_layout_)) {
        const auto* region = oa::ui::display_layout::source_region_at(match_layout_, off_x, off_y);
        if (region == nullptr || region->role != oa::ui::display_layout::RegionRole::minimap)
            hit = {};
    }
    radar_picture_ = {hit.x, hit.y, hit.width, hit.height};
    radar_map_w_ = game.map_pixel_width;
    radar_map_h_ = game.map_pixel_height;
}

void Runtime::draw_status_panel() {
    namespace hud = oa::ui::hud;
    if (!match_)
        return;
    const bool held = (action_key_held("game.status-strip") ||
                       action_latched("game.status-strip") || space_held_by_check_) &&
                      !chat_composing_;
    auto& game = match_->state().game;
    // The strip sounds "Panel" as it leaves an end and "Options" as it
    // reaches one, as the kills board does.
    const auto at_end = [](int32_t offset) {
        return offset == 0 || offset == -hud::kStatusPanelRise;
    };
    const int32_t before = game.status_panel_offset;
    const auto now_ms = static_cast<uint32_t>(SDL_GetTicks());
    if (hud::status_panel_step(game, status_panel_next_step_ms_, now_ms, held)) {
        if (at_end(before))
            play_match_interface_sound("Panel");
        if (at_end(game.status_panel_offset))
            play_match_interface_sound("Options");
    }
    // The console's clock gives way to the strip, which shows the game time
    // in its place: hidden from the frame Space is held, it fades back in
    // once the strip is down and the kills board, drawn before it, has
    // stopped sliding.
    const bool board_still = kill_board_.slide == 0 || kill_board_.slide == hud::kBoardWidth;
    console_clock_opacity_ = hud::step_clock_fade(
        console_clock_fade_, held, game.status_panel_offset == 0 && board_still, now_ms
    );
    if (game.status_panel_offset == 0)
        return;
    if (!status_lightbar_loaded_) {
        status_lightbar_loaded_ = true;
        try {
            oa::formats::gaf::Archive archive;
            append_gaf_file(archive, "anims/commongui.gaf");
            const auto* sequence = gaf_sequence(archive, "LIGHTBAR");
            const auto index = static_cast<std::size_t>(hud::kStatusPanelLightbarFrame);
            if (sequence != nullptr && sequence->frames.size() > index) {
                auto rendered = oa::formats::gaf::render_normal(sequence->frames[index]);
                if (rendered.ok()) {
                    // The status panel reset zeros the frame origin.
                    rendered.frame->origin_x = 0;
                    rendered.frame->origin_y = 0;
                    status_lightbar_ = std::move(*rendered.frame);
                }
            }
        } catch (const std::exception& error) {
            std::cerr << "status strip LIGHTBAR unavailable: " << error.what() << '\n';
        }
    }
    // The strip rises over the bottom of the overlays' area (the
    // battlefield, or the part of it the touch controls leave clear) from
    // its left edge, at the text's scale, less while it would be wider than
    // the area. Its top row lies the offset above the area's last row, and
    // only the rows down to that last row show, as the game's view cuts the
    // strip off: the bottom bar keeps its pixels.
    const auto area = overlay_area();
    int scale = hud_text_scale();
    if (status_lightbar_)
        while (scale > 1 && static_cast<int>(status_lightbar_->width) * scale > area.width)
            --scale;
    const int area_bottom = area.y + area.height;
    const int area_right = area.x + area.width;
    const int rows_shown = 1 - game.status_panel_offset;
    const auto row_top = [&](int row) { return area_bottom - (rows_shown - row) * scale; };
    if (status_lightbar_) {
        const auto& frame = *status_lightbar_;
        const int rows = std::min(rows_shown, static_cast<int>(frame.height));
        for (int row = 0; row < rows; ++row)
            for (std::size_t column = 0; column < frame.width; ++column) {
                const int x = area.x + static_cast<int>(column) * scale;
                if (x >= area_right)
                    break;
                const auto at = static_cast<std::size_t>(row) * frame.width + column;
                if (at >= frame.coverage.size() || frame.coverage[at] == 0)
                    continue;
                const auto corner = canvas_paint(x, row_top(row));
                fill_hud_rect(
                    corner.x, corner.y, std::min(scale, area_right - x), scale, frame.pixels[at]
                );
            }
    }
    const int rows_below_pen = rows_shown - hud::kStatusPanelTextDrop;
    if (rows_below_pen <= 0)
        return;
    const auto translate = [](void* context, const char* text) -> const char* {
        auto& runtime = *static_cast<Runtime*>(context);
        runtime.status_label_ = runtime.translate_ui(text);
        return runtime.status_label_.c_str();
    };
    hud::StatusPanelText text{};
    hud::format_status_panel(game, translate, this, text);
    const auto pen = [&](int x) {
        return canvas_paint(area.x + x * scale, row_top(hud::kStatusPanelTextDrop));
    };
    // The readouts are gadget text in the GUI's second font, cut off at the
    // area's last row as the strip is.
    ensure_gui_font();
    const std::pair<int, const char*> readouts[] = {
        {hud::kStatusPanelTimeX, text.time},
        {hud::kStatusPanelUnitsX, text.units},
        {hud::kStatusPanelSpeedX, text.speed}
    };
    if (!gui_label_font_.sequences.empty()) {
        for (const auto& [x, line] : readouts)
            overlay_gui_text(gui_label_font_, pen(x), line, rows_below_pen, true, scale);
        return;
    }
    const oa::formats::fnt::Font* font = match_label_font();
    if (font == nullptr || static_cast<int>(oa::formats::fnt::line_height(*font)) > rows_below_pen)
        return;
    for (const auto& [x, line] : readouts) {
        const auto at = pen(x);
        draw_match_label(at.x, at.y, line, hud::kPaletteWhite, scale);
    }
}

std::vector<std::size_t> Runtime::build_cell_gadgets() const {
    std::vector<std::size_t> cells;
    if (!match_hud_)
        return cells;
    constexpr auto build_buttons =
        oa::ui::hud::kCommonUnitButton | oa::ui::hud::kCommonWeaponButton;

    struct ShownButton {
        std::size_t index;
        int16_t x;
        int16_t y;
    };

    std::vector<ShownButton> shown;
    const auto& gadgets = match_hud_->layout.gadgets;
    for (std::size_t index = 0; index < gadgets.size(); ++index) {
        const auto& gadget = gadgets[index];
        if (gadget.common.type != oa::ui::gui_layout::GadgetType::button)
            continue;
        if (gadget.common.active == 0 || gadget.common.width <= 0 || gadget.common.height <= 0)
            continue;
        const auto attributes = static_cast<uint8_t>(gadget.common.common_attributes);
        if ((attributes & build_buttons) == 0)
            continue;
        shown.push_back(ShownButton{index, gadget.common.x, gadget.common.y});
    }
    std::stable_sort(
        shown.begin(), shown.end(), [](const ShownButton& left, const ShownButton& right) {
            if (left.y != right.y)
                return left.y < right.y;
            return left.x < right.x;
        }
    );
    cells.reserve(shown.size());
    for (const ShownButton& button : shown)
        cells.push_back(button.index);
    return cells;
}

std::string_view Runtime::order_gadget_action(std::size_t index) const {
    if (!match_hud_ || index >= match_hud_->layout.gadgets.size() || pause_menu_shown())
        return {};
    const auto& common = match_hud_->layout.gadgets[index].common;
    constexpr auto build_buttons =
        oa::ui::hud::kCommonUnitButton | oa::ui::hud::kCommonWeaponButton;
    if ((static_cast<uint8_t>(common.common_attributes) & build_buttons) != 0)
        return {};
    return order_action_id(common.name);
}

void Runtime::draw_key_badges() {
    key_badges_drawn_.clear();
    if (!engine_settings().show_keys_on_buttons || !match_hud_ || pause_menu_shown() ||
        unit_info_panel_.has_value() || team_panel_open())
        return;
    const kit::Fonts* fonts = engine_settings_fonts();
    if (fonts == nullptr)
        return;
    // The badge is the kit's small keycap: 9 points high in the HUD's source
    // pixels, so it grows with the side column as the buttons do.
    constexpr int32_t badge_height = 9;
    const auto& gadgets = match_hud_->layout.gadgets;
    std::vector<int32_t> cell_of(gadgets.size(), 0);
    const std::vector<std::size_t> cells = build_cell_gadgets();
    for (std::size_t at = 0; at < cells.size() && at < 12; ++at)
        cell_of[cells[at]] = static_cast<int32_t>(at) + 1;
    for (std::size_t index = 0; index < gadgets.size(); ++index) {
        const auto& common = gadgets[index].common;
        if (common.type != oa::ui::gui_layout::GadgetType::button || common.active == 0 ||
            common.width < badge_height + 2 || common.height < badge_height + 2)
            continue;
        std::string action;
        std::string chord;
        bool top_right = true;
        if (cell_of[index] != 0) {
            // A cell's key presses it whether or not it is greyed.
            action = "build.cell-" + std::to_string(cell_of[index]);
            chord = build_cell_chord(cell_of[index]);
            top_right = false;
        } else if (
            const std::string_view order = order_gadget_action(index);
            order.starts_with("order.") &&
            match_button_condition(index) != renderer::ButtonCondition::disabled
        ) {
            // A greyed order is one the selection cannot give: it wears no key.
            action = std::string(order);
            chord = active_key_chord(order);
        }
        if (chord.empty())
            continue;
        const auto corner = hud_canvas(common.x, common.y);
        const auto far = hud_canvas(common.x + common.width, common.y + common.height);
        const oa::ui::display_layout::Rect button{
            corner.x, corner.y, far.x - corner.x, far.y - corner.y
        };
        kit::KeycapLook look;
        look.small = true;
        look.label = chord;
        const int32_t badge_w = std::min(kit::keycap_width(*fonts, look), button.width - 2);
        // An order's badge sits on its plate's top right corner, half over
        // the plate's top edge, so it stays clear of the caption below it. A
        // build cell's sits inside its picture's bottom left corner.
        const int32_t lift = top_right ? badge_height / 2 : 0;
        const int32_t x = top_right ? button.x + button.width - badge_w : button.x + 1;
        const int32_t y = top_right ? button.y - lift : button.y + button.height - 1 - badge_height;
        const oa::ui::display_layout::Rect room{
            button.x, button.y - lift, button.width, button.height + lift
        };
        const kit::Canvas canvas = overlay_kit_canvas(paint_target(), fonts, {0, 0}, 1, room);
        if (canvas.surface == nullptr)
            continue;
        kit::draw_keycap(canvas, {x, y, badge_w, badge_height}, look);
        key_badges_drawn_.push_back(KeyBadgeDrawn{common.name, std::move(action), chord});
    }
}

void Runtime::draw_key_latch_chips() {
    key_latch_chips_drawn_.clear();
    key_latch_chip_places_.clear();
    // While the keys overlay is open the chips sit in its On line.
    if (oa_layer().find(oa::ui::key_editor::name_keys_overlay) != nullptr)
        return;
    if (screen_ != Screen::match || match_ == nullptr)
        return;
    std::vector<KeyLatchChip> chips;
    gather_key_latch_chips(chips);
    if (chips.empty())
        return;

    const auto area = overlay_area();
    const auto corner = canvas_paint(area.x, area.y);
    const int scale = std::max(1, hud_text_scale());
    const kit::Canvas canvas = overlay_kit_canvas(
        paint_target(),
        engine_settings_fonts(),
        corner,
        scale,
        {corner.x, corner.y, area.width, area.height}
    );
    const int32_t gap = 4;
    const int32_t chip_height = kit::compact_metrics.chip_height;
    const int32_t top = canvas.placement.clip.y + 6;
    const int32_t span = canvas.placement.clip.width;

    struct Placed {
        std::string text;
        bool filled;
        int32_t width;
    };

    const auto width_of = [&](const std::string& text, bool filled) {
        kit::ChipLook look;
        look.text = text;
        look.state = filled ? kit::ChipState::playing : kit::ChipState::installed;
        if (canvas.fonts == nullptr)
            return 2 * kit::compact_metrics.chip_padding;
        return kit::chip_width(*canvas.fonts, look);
    };
    if (span <= 0 || canvas.surface == nullptr) {
        for (const KeyLatchChip& chip : chips)
            key_latch_chips_drawn_.push_back(chip.text);
        return;
    }

    std::vector<Placed> row;
    int32_t used_width = 0;
    int dropped = 0;
    for (const KeyLatchChip& chip : chips) {
        const int32_t width = width_of(chip.text, chip.filled);
        const int32_t next = used_width + (row.empty() ? 0 : gap) + width;
        if (!row.empty() && next > span) {
            ++dropped;
            continue;
        }
        used_width = next;
        row.push_back(Placed{chip.text, chip.filled, width});
    }
    if (dropped > 0) {
        const auto more_width = [&](int count) {
            return width_of("+" + std::to_string(count), true);
        };
        int extra = dropped;
        while (!row.empty()) {
            const int32_t width = more_width(extra);
            const int32_t with_more = used_width + gap + width;
            if (with_more <= span)
                break;
            used_width -= row.back().width;
            if (row.size() > 1)
                used_width -= gap;
            row.pop_back();
            ++extra;
        }
        row.push_back(Placed{"+" + std::to_string(extra), true, more_width(extra)});
    }

    int32_t total = 0;
    for (std::size_t index = 0; index < row.size(); ++index)
        total += row[index].width + (index == 0 ? int32_t{0} : gap);
    int32_t origin = canvas.placement.clip.x;
    if (total < span)
        origin += (span - total) / 2;
    // Centred under the area's top, or where the player put the chips
    // (Arrange overlays), in the area's canvas pixels.
    int32_t row_top = top;
    {
        const oa::ui::display_layout::Rect unplaced{
            area.x + origin * scale, area.y + top * scale, total * scale, chip_height * scale
        };
        const oa::ui::display_layout::Rect shown =
            oa_layer().overlay_shown(overlay_placement::latch_chips, unplaced);
        origin += (shown.x - unplaced.x) / scale;
        row_top += (shown.y - unplaced.y) / scale;
    }
    for (const Placed& item : row) {
        key_latch_chips_drawn_.push_back(item.text);
        key_latch_chip_places_.push_back(
            {area.x + origin * scale,
             area.y + row_top * scale,
             item.width * scale,
             chip_height * scale}
        );
        kit::ChipLook look;
        look.text = item.text;
        look.state = item.filled ? kit::ChipState::playing : kit::ChipState::installed;
        kit::draw_chip(canvas, {origin, row_top, item.width, chip_height}, look);
        origin += item.width + gap;
    }
}

bool Runtime::pointer_over_key_latch_chip() const {
    return key_latch_chip_at(pointer_x_, pointer_y_);
}

bool Runtime::key_latch_chip_at(float x, float y) const {
    return std::any_of(
        key_latch_chip_places_.begin(),
        key_latch_chip_places_.end(),
        [x, y](const oa::ui::display_layout::Rect& chip) {
            return x >= static_cast<float>(chip.x) && y >= static_cast<float>(chip.y) &&
                   x < static_cast<float>(chip.x + chip.width) &&
                   y < static_cast<float>(chip.y + chip.height);
        }
    );
}

bool Runtime::key_latch_chip_pointer(const SDL_Event& event, float x, float y) {
    const bool pressed = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    if (!pressed && event.type != SDL_EVENT_MOUSE_BUTTON_UP)
        return false;
    const uint8_t button = event.button.button;
    const auto bit = static_cast<uint16_t>(button < 16U ? 1U << button : 0U);
    if (screen_ != Screen::match || match_ == nullptr) {
        key_latch_chip_buttons_ = 0;
        return false;
    }
    if (!pressed) {
        // The release of a press a chip took is the chip's wherever it comes
        // up: a drag from a chip draws no box, and a left order, given on the
        // release, is not given.
        if (bit == 0 || (key_latch_chip_buttons_ & bit) == 0)
            return false;
        key_latch_chip_buttons_ = static_cast<uint16_t>(key_latch_chip_buttons_ & ~bit);
        return true;
    }
    key_latch_chip_buttons_ = static_cast<uint16_t>(key_latch_chip_buttons_ & ~bit);
    // A HUD button or a placed region over the chip takes the press, and a
    // running middle-click pan ends on it, as anywhere.
    if (bit == 0 || hovered_ || placed_hud_covers(x, y) ||
        middle_pan_.phase != middle_pan::Phase::idle || !key_latch_chip_at(x, y))
        return false;
    // The chip only shows a latch, as the keys overlay's On line does, so
    // its click does nothing more: the latch's own key lets it go, and a
    // click that only missed the ground beside the chip keeps the latch.
    key_latch_chip_buttons_ = static_cast<uint16_t>(key_latch_chip_buttons_ | bit);
    return true;
}

namespace {

/// The long-press time as the card says it, in seconds, from integer tenths.
///
/// 500 ms is "0.5". A whole second drops the fraction.
///
/// @param long_press_ms the long-press time, in milliseconds
/// @return the seconds
std::string hold_seconds_text(uint32_t long_press_ms) {
    const uint32_t tenths = (long_press_ms + 50U) / 100U;
    const uint32_t whole = tenths / 10U;
    const uint32_t fraction = tenths % 10U;
    if (fraction == 0)
        return std::to_string(whole);
    return std::to_string(whole) + "." + std::to_string(fraction);
}

/// The card's line, with the chord and the seconds filled in.
///
/// @param chord the chord, or the button
/// @param long_press_ms the long-press time, in milliseconds
/// @return the line
std::string hold_card_line(std::string_view chord, uint32_t long_press_ms) {
    const std::string pattern{oa::data::languages::interface_text(
        "Keep holding {chord}: the ring fills in {seconds} s. Let go to cancel."
    )};
    std::string line = pattern;
    const std::string seconds = hold_seconds_text(long_press_ms);
    const auto chord_at = line.find("{chord}");
    if (chord_at != std::string::npos)
        line.replace(chord_at, std::string_view("{chord}").size(), chord);
    const auto seconds_at = line.find("{seconds}");
    if (seconds_at != std::string::npos)
        line.replace(seconds_at, std::string_view("{seconds}").size(), seconds);
    return line;
}

} // namespace

void Runtime::draw_hold_ring() {
    hold_ring_drawn_ = false;
    hold_ring_side_ = 0;
    const HoldConfirmDraw shown = hold_confirm_draw();
    if (!shown.show || screen_ != Screen::match || match_ == nullptr)
        return;

    constexpr int32_t ring_points = 24;
    const int point_scale = std::max(1, hud_text_scale());
    kit::HoldRingLook look;
    look.done = shown.progress;
    look.whole = 1000;
    look.reduced_motion = hold_confirm_reduced_motion_;
    hold_ring_done_ = look.done;
    hold_ring_whole_ = look.whole;
    hold_ring_reduced_ = look.reduced_motion;

    if (shown.button && match_hud_ && shown.gadget < match_hud_->layout.gadgets.size() &&
        !match_hud_cpu_.rgb.empty()) {
        const auto& common = match_hud_->layout.gadgets[shown.gadget].common;
        const int centre_x = static_cast<int>(common.x) + static_cast<int>(common.width) / 2;
        const int centre_y = static_cast<int>(common.y) + static_cast<int>(common.height) / 2;
        kit::Canvas hud_canvas;
        hud_canvas.surface = &match_hud_cpu_;
        hud_canvas.placement.scale = 1;
        hud_canvas.fonts = engine_settings_fonts();
        hud_canvas.tones = &kit::olive_tones;
        hud_canvas.placement.clip = {
            0,
            0,
            static_cast<int32_t>(match_hud_cpu_.width),
            static_cast<int32_t>(match_hud_cpu_.height)
        };
        (void)kit::draw_centred_hold_ring(hud_canvas, centre_x, centre_y, ring_points, look);
    }

    const auto area = overlay_area();
    const auto corner = canvas_paint(area.x, area.y);
    const kit::Canvas canvas = overlay_kit_canvas(
        paint_target(),
        engine_settings_fonts(),
        corner,
        point_scale,
        {corner.x, corner.y, area.width, area.height}
    );
    if (canvas.surface == nullptr)
        return;

    const int32_t anchor_x = shown.button ? shown.x + shown.width / 2 : shown.x;
    const int32_t anchor_y = shown.button ? shown.y + shown.height / 2 : shown.y;
    int32_t point_x = static_cast<int32_t>((static_cast<int64_t>(anchor_x) - area.x) / point_scale);
    int32_t point_y = static_cast<int32_t>((static_cast<int64_t>(anchor_y) - area.y) / point_scale);
    if (!shown.button) {
        // A pointer over the side column or the bottom bar would put the
        // ring outside the battlefield, where it is not drawn: it stays at
        // the battlefield's edge nearest the pointer, the card beside it.
        const int32_t area_w = static_cast<int32_t>(area.width) / point_scale;
        const int32_t area_h = static_cast<int32_t>(area.height) / point_scale;
        if (area_w > ring_points && area_h > ring_points) {
            point_x = std::clamp(point_x, ring_points / 2, area_w - ring_points / 2);
            point_y = std::clamp(point_y, ring_points / 2, area_h - ring_points / 2);
        }
    }
    if (!shown.button) {
        const kit::Rect ring =
            kit::draw_centred_hold_ring(canvas, point_x, point_y, ring_points, look);
        hold_ring_drawn_ = true;
        hold_ring_x_ = canvas.placement.x + ring.x * point_scale;
        hold_ring_y_ = canvas.placement.y + ring.y * point_scale;
        hold_ring_side_ = ring_points * point_scale;
    }
    if (canvas.fonts == nullptr)
        return;

    const std::string title_text{oa::data::languages::interface_text(shown.title)};
    const std::string button_text{oa::data::languages::interface_text("the button")};
    const std::string chord_text = shown.click || shown.chord.empty() ? button_text : shown.chord;
    kit::HoverCardLook card;
    card.title = title_text;
    card.block.push_back(hold_card_line(chord_text, shown.long_press_ms));
    const kit::Point size = kit::hover_card_size(*canvas.fonts, card);
    if (size.x <= 0 || size.y <= 0)
        return;
    const kit::Rect clip = canvas.placement.clip;
    int32_t card_x = point_x + ring_points / 2 + 8;
    int32_t card_y = point_y - size.y / 2;
    if (card_x < clip.x)
        card_x = clip.x;
    if (card_x + size.x > clip.x + clip.width)
        card_x = std::max(clip.x, point_x - 8 - size.x);
    if (card_y < clip.y)
        card_y = clip.y;
    if (card_y + size.y > clip.y + clip.height)
        card_y = std::max(clip.y, clip.y + clip.height - size.y);
    kit::draw_hover_card(canvas, {card_x, card_y, size.x, size.y}, card);
}

} // namespace oa::app
