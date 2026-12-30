// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Panels drawn over the screen they are opened from, placed as their loaders
// place them with their bitmap as the panel's backdrop in the palette of the
// screen below: the load and save dialogs (LOADGAME.GUI), over that screen
// with its top panel darkened, and the in-game briefing over the paused match.
// Over a match the load and save dialogs are as large as its side panel: they
// are laid out, drawn and hit-tested on a frame counted in the panel's pixels
// (panel_frame_), which is enlarged onto the match's picture. On the phone
// layout they take the place of the in-game menu's sheet, whole inside the
// safe area, reduced where the screen is smaller than they are.
#include "oa/app/runtime.hpp"

#include "oa/ui/gui_input/gadget_panel.hpp"
#include "oa/ui/touch_hud.hpp"
#include "phone_hud.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace oa::app {

namespace {

namespace panel_flag = oa::ui::gui_input::panel_flag;

// Panel flags the load dialog opens with: centred, with a backdrop,
// darkening the panel below. Over a match the save dialog opens with them
// too, centred on the screen, a deliberate difference from 3.1c.
constexpr uint32_t kLoadDialogFlags =
    panel_flag::shade_below | panel_flag::centre | panel_flag::modal_backdrop;
// Over the end of a mission the save dialog opens at its authored position,
// as in 3.1c.
constexpr uint32_t kSaveDialogFlags = panel_flag::shade_below | panel_flag::modal_backdrop;

bool frame_valid(const renderer::Surface& frame) {
    return frame.width != 0 && frame.height != 0 &&
           frame.rgb.size() == static_cast<std::size_t>(frame.width) * frame.height * 3U;
}

/// Returns the panel pixel a canvas pixel shows.
///
/// @param canvas canvas column or row
/// @param scale canvas pixels per panel pixel, above 0
/// @return the panel frame's column or row
int32_t panel_pixel_at(int32_t canvas, double scale) {
    return static_cast<int32_t>(std::floor(static_cast<double>(canvas) / scale));
}

/// Returns the first canvas pixel that shows a panel pixel or one after it.
///
/// @param panel the panel frame's column or row
/// @param scale canvas pixels per panel pixel, above 0
/// @return canvas column or row
int32_t first_canvas_pixel(int32_t panel, double scale) {
    auto canvas = static_cast<int32_t>(std::lround(static_cast<double>(panel) * scale));
    while (panel_pixel_at(canvas - 1, scale) >= panel)
        --canvas;
    while (panel_pixel_at(canvas, scale) < panel)
        ++canvas;
    return canvas;
}

/// Reduces a frame to the panel's pixels: each takes the first canvas pixel
/// that shows it.
///
/// @param frame the frame, in canvas pixels
/// @param scale canvas pixels per panel pixel, above 0
/// @return the frame in panel pixels; every canvas pixel shows one of its pixels
renderer::Surface reduce_to_panel(const renderer::Surface& frame, double scale) {
    renderer::Surface reduced;
    reduced.width =
        static_cast<uint32_t>(panel_pixel_at(static_cast<int32_t>(frame.width) - 1, scale) + 1);
    reduced.height =
        static_cast<uint32_t>(panel_pixel_at(static_cast<int32_t>(frame.height) - 1, scale) + 1);
    reduced.rgb.resize(static_cast<std::size_t>(reduced.width) * reduced.height * 3U);
    std::vector<std::size_t> columns(reduced.width);
    for (uint32_t x = 0; x < reduced.width; ++x)
        columns[x] = std::min<std::size_t>(
            static_cast<std::size_t>(first_canvas_pixel(static_cast<int32_t>(x), scale)),
            frame.width - 1U
        );
    for (uint32_t y = 0; y < reduced.height; ++y) {
        const auto row = std::min<std::size_t>(
            static_cast<std::size_t>(first_canvas_pixel(static_cast<int32_t>(y), scale)),
            frame.height - 1U
        );
        for (uint32_t x = 0; x < reduced.width; ++x)
            std::memcpy(
                &reduced.rgb[(static_cast<std::size_t>(y) * reduced.width + x) * 3U],
                &frame.rgb[(row * frame.width + columns[x]) * 3U],
                3
            );
    }
    return reduced;
}

/// Returns the colour a canvas pixel shows of a frame drawn smaller than its
/// own pixels: the mean of the panel pixels it stands for, so that no line of
/// a letter is lost.
///
/// @param frame the panel frame
/// @param x canvas column
/// @param y canvas row
/// @param scale canvas pixels per panel pixel, above 0 and below 1
/// @return red, green and blue
std::array<uint8_t, 3>
mean_of_panel(const renderer::Surface& frame, int32_t x, int32_t y, double scale) {
    const double left = x / scale;
    const double top = y / scale;
    const double right = std::min((x + 1) / scale, static_cast<double>(frame.width));
    const double bottom = std::min((y + 1) / scale, static_cast<double>(frame.height));
    std::array<double, 3> sum{};
    double weight = 0.0;
    for (auto row = static_cast<int32_t>(top); row < bottom; ++row) {
        const double rows = std::min(bottom, row + 1.0) - std::max(top, static_cast<double>(row));
        for (auto column = static_cast<int32_t>(left); column < right; ++column) {
            const double part = rows * (std::min(right, column + 1.0) -
                                        std::max(left, static_cast<double>(column)));
            const auto* pixel = &frame.rgb
                                     [(static_cast<std::size_t>(row) * frame.width +
                                       static_cast<std::size_t>(column)) *
                                      3U];
            for (std::size_t channel = 0; channel < sum.size(); ++channel)
                sum[channel] += part * pixel[channel];
            weight += part;
        }
    }
    std::array<uint8_t, 3> mean{};
    if (weight > 0.0)
        for (std::size_t channel = 0; channel < mean.size(); ++channel)
            mean[channel] = static_cast<uint8_t>(std::lround(sum[channel] / weight));
    return mean;
}

} // namespace

void Runtime::capture_load_game_parent() {
    renderer::Surface frame;
    oa::ui::display_layout::Rect panel{};
    load_game_scale_ = 1.0;
    load_game_reduced_ = {};
    panel_frame_ = {};
    load_game_on_phone_ = false;
    if (screen_ == Screen::match) {
        // The phone layout has no side panel to take a scale from: the
        // dialog's own size gives it one as it opens (enter_load_game).
        load_game_on_phone_ = oa::ui::display_layout::placed_mode(match_layout_);
        if (match_layout_.scale > 0.0 && !load_game_on_phone_)
            load_game_scale_ = match_layout_.scale;
        compose_shown_match(frame);
        load_game_palette_ = match_palette_;
        if (match_hud_ && !match_hud_->layout.gadgets.empty()) {
            const auto& root = match_hud_->layout.gadgets.front().common;
            panel = oa::ui::display_layout::source_rect_to_canvas(
                match_layout_, root.x, root.y, root.width, root.height
            );
        }
    } else {
        frame = frame_without_cursor();
        load_game_palette_ = resources_.background.palette.value_or(resources_.gui_palette);
        if (!resources_.layout.gadgets.empty()) {
            const auto& root = resources_.layout.gadgets.front().common;
            panel = {root.x, root.y, root.width, root.height};
        }
    }
    if (!frame_valid(frame)) {
        load_game_parent_ = {};
        return;
    }
    if (panel.width <= 0 || panel.height <= 0)
        panel = {0, 0, static_cast<int>(frame.width), static_cast<int>(frame.height)};
    renderer::shade_panel_below(
        frame,
        panel.x,
        panel.y,
        panel.width,
        panel.height,
        load_game_palette_,
        display_.context.shade_table
    );
    load_game_parent_ = std::move(frame);
    if (load_game_scale_ != 1.0)
        load_game_reduced_ = reduce_to_panel(load_game_parent_, load_game_scale_);
}

void Runtime::enter_load_game() {
    const bool below = frame_valid(load_game_parent_);
    if (below)
        show_background_in(load_game_palette_);
    if (resources_.layout.gadgets.empty())
        return;
    auto& root = resources_.layout.gadgets.front().common;
    load_game_message_only_ = !save_dialog_open() && !any_saved_game();
    oa::ui::display_layout::Rect sheet{};
    if (below && load_game_on_phone_) {
        // The message alone is small enough for a phone at a point a pixel.
        sheet = phone_sheet(root.width, root.height);
        load_game_scale_ = match_layout_.px_per_point > 0.0 ? match_layout_.px_per_point : 1.0;
        if (!load_game_message_only_ && sheet.width > 0 && sheet.height > 0)
            load_game_scale_ = std::min(
                static_cast<double>(sheet.width) / root.width,
                static_cast<double>(sheet.height) / root.height
            );
        load_game_reduced_ = load_game_scale_ != 1.0
                                 ? reduce_to_panel(load_game_parent_, load_game_scale_)
                                 : renderer::Surface{};
    }
    const auto& frame = frame_valid(load_game_reduced_) ? load_game_reduced_ : load_game_parent_;
    const bool authored = save_dialog_open() && options_parent_ != Screen::match;
    const auto flags = (authored ? kSaveDialogFlags : kLoadDialogFlags) | panel_flag::first_draw;
    oa::ui::gui_input::place_root(
        root.x,
        root.y,
        root.width,
        root.height,
        flags,
        below ? static_cast<int32_t>(frame.width) : kCanvasWidth,
        below ? static_cast<int32_t>(frame.height) : kCanvasHeight,
        oa::ui::gui_input::hud_strip_width
    );
    if (sheet.width > 0 && sheet.height > 0) {
        // The safe area's middle, which a phone's insets take off the screen's.
        root.x = static_cast<int16_t>(panel_pixel_at(sheet.x, load_game_scale_));
        root.y = static_cast<int16_t>(panel_pixel_at(sheet.y, load_game_scale_));
    }
    if (load_game_message_only_) {
        // As in 3.1c, no dialog opens with no save to load: only the message
        // that says so does, over the darkened screen below. The panel keeps
        // its root alone, with no size, and no list to scroll.
        root.width = 0;
        root.height = 0;
        resources_.layout.gadgets.resize(1);
        frontend_scrolls_layout_ = nullptr;
    }
}

oa::ui::display_layout::Rect Runtime::phone_sheet(int32_t width, int32_t height) {
    oa::ui::touch_hud::HudState hud{};
    const auto frame = PhoneHudAccess::touch_frame(*this, hud);
    return PhoneHudAccess::sheet_area(*this, frame, width, height);
}

bool Runtime::load_game_message_only() const {
    return load_game_message_only_;
}

renderer::Surface Runtime::frame_without_cursor() {
    struct Restore {
        bool& flag;

        ~Restore() { flag = false; }
    } restore{frame_without_cursor_};

    frame_without_cursor_ = true;
    rebuild_surface();
    return surface_;
}

void Runtime::leave_load_game() {
    load_game_message_only_ = false;
    load_game_on_phone_ = false;
    load_game_parent_ = {};
    load_game_reduced_ = {};
    load_game_scale_ = 1.0;
    panel_frame_ = {};
}

void Runtime::show_background_in(const oa::PaletteBytes& palette) {
    auto& background = resources_.background;
    if (background.indices.size() !=
            static_cast<std::size_t>(background.width) * background.height ||
        background.rgb.size() < background.indices.size() * 3U)
        return;
    background.palette = palette;
    for (std::size_t pixel = 0; pixel < background.indices.size(); ++pixel)
        std::memcpy(
            &background.rgb[pixel * 3U],
            &palette[static_cast<std::size_t>(background.indices[pixel]) * oa::palette_entry_bytes],
            3
        );
}

bool Runtime::panel_over_screen() const {
    return screen_ == Screen::load_game || screen_ == Screen::map_selection ||
           (screen_ == Screen::briefing && briefing_from_pause_);
}

const renderer::Surface* Runtime::panel_parent() const {
    if (!panel_over_screen())
        return nullptr;
    const auto& parent = screen_ == Screen::load_game       ? load_game_parent_
                         : screen_ == Screen::map_selection ? modal_parent_surface_
                                                            : in_game_briefing_parent_;
    return frame_valid(parent) ? &parent : nullptr;
}

double Runtime::panel_scale() const {
    return screen_ == Screen::load_game && frame_valid(load_game_parent_) &&
                   frame_valid(load_game_reduced_)
               ? load_game_scale_
               : 1.0;
}

void Runtime::to_panel_frame(float& x, float& y) const {
    const double scale = panel_scale();
    if (scale == 1.0)
        return;
    x = static_cast<float>(panel_pixel_at(static_cast<int32_t>(std::floor(x)), scale));
    y = static_cast<float>(panel_pixel_at(static_cast<int32_t>(std::floor(y)), scale));
}

oa::ui::display_layout::Rect
Runtime::panel_frame_canvas(const oa::ui::display_layout::Rect& area) const {
    const double scale = panel_scale();
    if (scale == 1.0)
        return area;
    const auto left = first_canvas_pixel(area.x, scale);
    const auto top = first_canvas_pixel(area.y, scale);
    return {
        left,
        top,
        first_canvas_pixel(area.x + area.width, scale) - left,
        first_canvas_pixel(area.y + area.height, scale) - top
    };
}

void Runtime::enlarge_panel_frame() {
    const double scale = panel_scale();
    if (scale == 1.0 || !frame_valid(panel_frame_) || resources_.layout.gadgets.empty())
        return;
    const auto& below = load_game_reduced_;
    const auto& root = resources_.layout.gadgets.front().common;
    surface_ = load_game_parent_;
    std::vector<std::size_t> columns(surface_.width);
    for (uint32_t x = 0; x < surface_.width; ++x)
        columns[x] = static_cast<std::size_t>(panel_pixel_at(static_cast<int32_t>(x), scale));
    // The panel shows whole. Outside it only what a message box or another
    // window over it drew does, and the match's picture keeps its own pixels.
    std::vector<uint8_t> drawn(panel_frame_.width);
    int32_t drawn_row = -1;
    bool any = false;
    for (uint32_t y = 0; y < surface_.height; ++y) {
        const auto row = panel_pixel_at(static_cast<int32_t>(y), scale);
        const auto start = static_cast<std::size_t>(row) * panel_frame_.width * 3U;
        if (row != drawn_row) {
            drawn_row = row;
            any = false;
            const bool in_rows = row >= root.y && row < root.y + root.height;
            for (uint32_t x = 0; x < panel_frame_.width; ++x) {
                const auto column = static_cast<int32_t>(x);
                const bool shown =
                    (in_rows && column >= root.x && column < root.x + root.width) ||
                    std::memcmp(&panel_frame_.rgb[start + x * 3U], &below.rgb[start + x * 3U], 3) !=
                        0;
                drawn[x] = shown ? 1 : 0;
                any = any || shown;
            }
        }
        if (!any)
            continue;
        auto* out = &surface_.rgb[static_cast<std::size_t>(y) * surface_.width * 3U];
        for (uint32_t x = 0; x < surface_.width; ++x) {
            if (drawn[columns[x]] == 0)
                continue;
            if (scale < 1.0) {
                const auto mean = mean_of_panel(
                    panel_frame_, static_cast<int32_t>(x), static_cast<int32_t>(y), scale
                );
                std::memcpy(out + x * 3U, mean.data(), mean.size());
            } else {
                std::memcpy(out + x * 3U, &panel_frame_.rgb[start + columns[x] * 3U], 3);
            }
        }
    }
}

void Runtime::compose_panel_over_parent() {
    if (resources_.layout.gadgets.empty())
        return;
    const bool enlarged = panel_scale() != 1.0;
    const auto* parent = enlarged ? &load_game_reduced_ : panel_parent();
    renderer::Surface frame;
    if (parent != nullptr)
        frame = *parent;
    else
        frame = {
            static_cast<uint32_t>(kCanvasWidth),
            static_cast<uint32_t>(kCanvasHeight),
            std::vector<uint8_t>(static_cast<std::size_t>(kCanvasWidth) * kCanvasHeight * 3U, 0)
        };
    const auto& root = resources_.layout.gadgets.front().common;
    const auto face_width = std::min<int32_t>(root.width, static_cast<int32_t>(surface_.width));
    const auto face_height = std::min<int32_t>(root.height, static_cast<int32_t>(surface_.height));
    const auto left = std::max<int32_t>(0, -root.x);
    const auto right = std::min<int32_t>(face_width, static_cast<int32_t>(frame.width) - root.x);
    for (int32_t y = std::max<int32_t>(0, -root.y); y < face_height; ++y) {
        const auto frame_y = root.y + y;
        if (frame_y >= static_cast<int32_t>(frame.height) || left >= right)
            break;
        std::memcpy(
            &frame.rgb
                 [(static_cast<std::size_t>(frame_y) * frame.width +
                   static_cast<std::size_t>(root.x + left)) *
                  3U],
            &surface_.rgb
                 [(static_cast<std::size_t>(y) * surface_.width + static_cast<std::size_t>(left)) *
                  3U],
            static_cast<std::size_t>(right - left) * 3U
        );
    }
    if (enlarged)
        panel_frame_ = std::move(frame);
    else
        surface_ = std::move(frame);
}

const oa::PaletteBytes& Runtime::screen_palette() const {
    return resources_.background.palette ? *resources_.background.palette : resources_.gui_palette;
}

oa::ui::display_layout::Point Runtime::panel_origin() const {
    if (!panel_over_screen() || resources_.layout.gadgets.empty())
        return {};
    const auto& root = resources_.layout.gadgets.front().common;
    return {root.x, root.y};
}

} // namespace oa::app
