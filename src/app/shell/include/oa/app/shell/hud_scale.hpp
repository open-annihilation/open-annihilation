// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How large a battle's own panels are drawn. Interface size scales the
// screens around a battle. HUD scaling lays the battle's panels out for a
// smaller window, draws that, and enlarges it in whole pixels, up to twice.
// Off, and a window no larger than the panels' own size, stay at one pixel
// per source pixel. The battlefield then ends where the enlarged panels begin.
#pragma once

#include "oa/ui/display_layout.hpp"

#include <cmath>
#include <cstdint>

namespace oa::app {

/// Returns the whole-pixel scale of a battle's panels.
///
/// Off is 1. On, the scale is the match chrome's scale for this window,
/// capped at 2, dropped to the whole number at or below it, and at least 1.
/// A 640 by 480 window is 1 either way. A 1920 by 1080 window is 2 when
/// scaling is on.
///
/// @param width the window's width, in pixels
/// @param height the window's height, in pixels
/// @param scaling HUD scaling is on
/// @return 1 or 2
[[nodiscard]] inline int hud_panel_scale(int width, int height, bool scaling) noexcept {
    if (!scaling || width <= 0 || height <= 0)
        return 1;
    const auto laid = oa::ui::display_layout::make_match_layout(
        width, height, oa::ui::display_layout::kMaxChromeScale
    );
    const int scale = static_cast<int>(std::floor(laid.scale + 1e-9));
    if (scale < 1)
        return 1;
    if (scale > 2)
        return 2;
    return scale;
}

/// The window a battle's panels are laid out for, and where they land enlarged.
///
/// Kingdoms' side panel is 128 pixels wide and its bottom bar is 48 tall.
/// Those are laid out in `layout_width` by `layout_height` and enlarged by
/// `scale` from `origin_x`, `origin_y`, so the extra pixels stay on the left
/// and the top and the panels sit on the right and the bottom. The battlefield
/// is `play_width` by `play_height`.
struct HudWindow {
    int scale{1};
    int layout_width{};
    int layout_height{};
    int origin_x{};
    int origin_y{};
    int play_width{};
    int play_height{};
};

/// Returns the window the panels are laid out for.
///
/// The scale is what `hud_panel_scale` returns, so the laid-out window is
/// never under 640 by 480: the scale is 2 only when both sides are at least
/// twice that. At scale 1 the layout is the window itself.
///
/// @param width the real window's width, in pixels
/// @param height the real window's height, in pixels
/// @param scaling HUD scaling is on
/// @return the layout, the enlarge anchor, and the battlefield
[[nodiscard]] inline HudWindow hud_window(int width, int height, bool scaling) noexcept {
    constexpr int side = 128;
    constexpr int bar = 48;
    HudWindow laid;
    laid.scale = hud_panel_scale(width, height, scaling);
    if (width <= 0 || height <= 0 || laid.scale < 1)
        return laid;
    laid.layout_width = width / laid.scale;
    laid.layout_height = height / laid.scale;
    laid.origin_x = width - laid.layout_width * laid.scale;
    laid.origin_y = height - laid.layout_height * laid.scale;
    laid.play_width = width - side * laid.scale;
    laid.play_height = height - bar * laid.scale;
    if (laid.play_width < 1)
        laid.play_width = 1;
    if (laid.play_height < 1)
        laid.play_height = 1;
    return laid;
}

/// Maps a screen pointer onto the laid-out window when that pixel is a panel.
///
/// The battlefield stays in screen pixels. A panel was drawn into the laid-out
/// window and enlarged from its origin. A screen point whose laid-out pixel
/// `drawn` accepts is rewritten into that window, which is where the panel's
/// own buttons, build pictures and small map are. Scale 1 changes nothing.
///
/// @param[in,out] x the pointer's column
/// @param[in,out] y the pointer's row
/// @param laid the window the panels were laid out for
/// @param drawn true when the laid-out pixel belongs to a panel
/// @return true when the pointer was rewritten
template <typename Drawn>
[[nodiscard]] inline bool
map_laid_hud_pointer(int32_t& x, int32_t& y, const HudWindow& laid, Drawn drawn) noexcept {
    if (laid.scale <= 1 || laid.layout_width <= 0 || laid.layout_height <= 0)
        return false;
    if (x < laid.origin_x || y < laid.origin_y)
        return false;
    const int32_t column = (x - laid.origin_x) / laid.scale;
    const int32_t row = (y - laid.origin_y) / laid.scale;
    if (column < 0 || row < 0 || column >= laid.layout_width || row >= laid.layout_height)
        return false;
    if (!drawn(column, row))
        return false;
    x = column;
    y = row;
    return true;
}

} // namespace oa::app
