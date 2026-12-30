// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The OA layer (oa_layer.hpp): its stack of screens and the queue of those
// waiting for it, their input and ticks, its drawing over the front end's
// picture and over a match, the overlay that hands it the game's input and
// frames, the settings dialog and its screen (OaLayer::SettingsScreen), on
// the main menu and in a match, the screens of a notice and a question
// (NoticeScreen, QuestionScreen), and the UI kit gallery over the whole
// window (GalleryScreen). On the front end the screens are laid out from the
// window's size in points and drawn at its pixel density, in the window's own
// pixels: crisp at a whole scale, smooth at 150%. A 2× window shows the same
// arrangement as that window at one pixel per point, with sharper edges.

#include "oa/ui/oa_layer.hpp"

#include "check_notes.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"
#include "oa/ui/oa_layer/setup_pickers.hpp"

#include "oa/present/renderer/render_state.hpp"

#include "oa/app/shell/automation_control.hpp"
#include "oa/app/shell/canvas_placement.hpp"
#include "oa/app/shell/frame_coordinates.hpp"
#include "oa/app/shell/render_policy.hpp"
#include "oa/app/shell/window_icon.hpp"
#include "oa/app/shell/window_surface.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/system.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/present/game_text.hpp"
#include "oa/ui/display_layout.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/engine_settings/notice.hpp"
#include "oa/ui/engine_settings/prompt.hpp"
#include "oa/ui/kit/artless.hpp"
#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/components_more.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/gallery.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/oa_layer/family_ring.hpp"
#include "oa/ui/oa_layer/key_services.hpp"
#include "oa/ui/paint/painter.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <filesystem>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace oa::ui::oa_layer {

// The shell's and the screen registry's names the layer uses.
using oa::app::area_scaled;
using oa::app::AutomationControl;
using oa::app::AutomationControlKind;
using oa::app::AutomationControlRole;
using oa::app::AutomationLive;
using oa::app::decode_window_icon;
using oa::app::draw_one_to_one;
using oa::app::drawn_frame_rect;
using oa::app::EngineServices;
using oa::app::FolderOpening;
using oa::app::frame_to_window;
using oa::app::FrameShift;
using oa::app::FrontButtonPlaces;
using oa::app::FrontPictureSize;
using oa::app::GamePlace;
using oa::app::GameSurface;
using oa::app::KeptSettings;
using oa::app::kInputModifierAlt;
using oa::app::KitScreenAction;
using oa::app::KitScreenDesc;
using oa::app::LayerSound;
using oa::app::maker_mark_prepared_side;
using oa::app::MatchButtonFace;
using oa::app::MatchButtonLook;
using oa::app::ModOptionsFacts;
using oa::app::most_prompt_buttons;
using oa::app::NoticeRequest;
using oa::app::place_frame;
using oa::app::PlacedFrame;
using oa::app::PresenceBadge;
using oa::app::PresentGamma;
using oa::app::PromptRequest;
using oa::app::renderer_frame_shift;
using oa::app::RenderState;
using oa::app::ScreenContext;
using oa::app::ScreenId;
using oa::app::ScreenInput;
using oa::app::ScreenInputKind;
using oa::app::ScreenRegistry;
using oa::app::settings_icon_png;
using oa::app::SettingsFacts;
using oa::app::SettingsOpening;
using oa::app::SettingsPageDesc;
using oa::app::SettingsRegistry;
using oa::app::SettingsStep;
using oa::app::surface_safe_insets;
using oa::app::SurfaceInsets;
using oa::app::visible_part;
using oa::app::window_icon_png;
using oa::app::window_surface;
using oa::app::WindowIcon;
using oa::app::WindowSurface;
namespace automation = oa::app::automation;
namespace render_policy = oa::app::render_policy;

namespace settings = oa::ui::engine_settings;
namespace layout = oa::ui::display_layout;
namespace kit = oa::ui::kit;
namespace artless = oa::ui::kit::artless;
namespace paint = oa::ui::paint;
namespace text_font = oa::platform::text_font;

namespace {

/// The settings' screen's name.
constexpr std::string_view kSettingsName = "settings";
/// The in-game OA Settings button's words, beside its OA stamp.
constexpr std::string_view kMatchButtonWords = "OA Settings";

/// The match's layer's opacity where it darkens the screen, in 255ths.
constexpr uint32_t kBackdropAlpha = (kit::ingame_backdrop_opacity * 255U + 128U) / 256U;

/// Tells whether a point lies in a rectangle.
///
/// @param rect the rectangle
/// @param x the point's column
/// @param y the point's row
/// @return true inside
bool rect_contains(const layout::Rect& rect, float x, float y) noexcept {
    return x >= static_cast<float>(rect.x) && y >= static_cast<float>(rect.y) &&
           x < static_cast<float>(rect.x + rect.width) &&
           y < static_cast<float>(rect.y + rect.height);
}

/// Tells whether a rectangle holds no pixel.
///
/// @param rect the rectangle
/// @return true when it is not wide or not high
bool empty_rect(const layout::Rect& rect) noexcept {
    return rect.width <= 0 || rect.height <= 0;
}

/// Tells whether two rectangles are the same.
///
/// @param first a rectangle
/// @param second another
/// @return true when every edge is the same
bool same_rect(const layout::Rect& first, const layout::Rect& second) noexcept {
    return first.x == second.x && first.y == second.y && first.width == second.width &&
           first.height == second.height;
}

/// Tells whether two rectangles of the front end's picture are the same.
///
/// @param first a rectangle
/// @param second another
/// @return true when every field matches
bool same_rect(const kit::Rect& first, const kit::Rect& second) noexcept {
    return first.x == second.x && first.y == second.y && first.width == second.width &&
           first.height == second.height;
}

/// Tells whether two lists of OA badges draw the same.
///
/// @param first a list
/// @param second another
/// @return true when they hold the same badges in the same order
bool same_badges(
    const std::vector<PresenceBadge>& first, const std::vector<PresenceBadge>& second
) {
    return std::equal(
        first.begin(),
        first.end(),
        second.begin(),
        second.end(),
        [](const PresenceBadge& one, const PresenceBadge& other) {
            return same_rect(one.icon, other.icon) && same_rect(one.rules_dot, other.rules_dot);
        }
    );
}

/// Returns the smallest rectangle holding two.
///
/// @param first a rectangle; empty for none
/// @param second another; empty for none
/// @return the rectangle holding both
layout::Rect union_rect(const layout::Rect& first, const layout::Rect& second) noexcept {
    if (empty_rect(first))
        return second;
    if (empty_rect(second))
        return first;
    const int32_t left = std::min(first.x, second.x);
    const int32_t top = std::min(first.y, second.y);
    const int32_t right = std::max(first.x + first.width, second.x + second.width);
    const int32_t bottom = std::max(first.y + first.height, second.y + second.height);
    return {left, top, right - left, bottom - top};
}

/// Returns the rectangle two rectangles share.
///
/// @param first a rectangle
/// @param second another
/// @return the shared rectangle; empty when they do not meet
layout::Rect intersection(const layout::Rect& first, const layout::Rect& second) noexcept {
    const int32_t left = std::max(first.x, second.x);
    const int32_t top = std::max(first.y, second.y);
    const int32_t right = std::min(first.x + first.width, second.x + second.width);
    const int32_t bottom = std::min(first.y + first.height, second.y + second.height);
    if (right <= left || bottom <= top)
        return {};
    return {left, top, right - left, bottom - top};
}

/// Tells whether a screen darkens what lies under it while it shows: an
/// opaque modal screen with a backdrop. One that is not opaque never does.
///
/// @param screen the screen
/// @return true when it darkens what lies under it
bool darkens(const LayerScreen& screen) {
    return screen.modal() && screen.backdrop() && screen.opaque();
}

/// Lays one pixel of straight colour over a pixel of a picture with no
/// opacity of its own (src over): (colour × opacity + under × (255 −
/// opacity) + 127) / 255, rounded down, each channel.
///
/// @param[in,out] under the picture's pixel, red, green and blue
/// @param colour the pixel laid over it, red, green and blue
/// @param opacity the laid pixel's opacity, 0 clear to 255 opaque
void lay_over_picture(uint8_t* under, const uint8_t* colour, uint32_t opacity) noexcept {
    if (opacity == 0)
        return;
    for (std::size_t channel = 0; channel < 3U; ++channel)
        under[channel] = static_cast<uint8_t>(
            (colour[channel] * opacity + under[channel] * (255U - opacity) + 127U) / 255U
        );
}

/// Lays one pixel of straight colour over a pixel of a layer of straight
/// colours and opacity (src over): the opacity becomes opacity + under's
/// opacity × (255 − opacity) / 255, and each colour the two colours
/// weighted by their shares of it. A clear pixel changes nothing, and an
/// opaque one replaces the layer's.
///
/// @param[in,out] under the layer's pixel, red, green, blue and opacity
/// @param colour the pixel laid over it, red, green and blue
/// @param opacity the laid pixel's opacity, 0 clear to 255 opaque
void lay_over_layer(uint8_t* under, const uint8_t* colour, uint32_t opacity) noexcept {
    if (opacity == 0)
        return;
    // The share of the layer's own pixel that still shows, in 255ths of 255ths.
    const uint32_t through = under[3] * (255U - opacity);
    // The opacity of the two together, in 255ths of 255ths.
    const uint32_t together = opacity * 255U + through;
    for (std::size_t channel = 0; channel < 3U; ++channel)
        under[channel] = static_cast<uint8_t>(
            (colour[channel] * opacity * 255U + under[channel] * through + together / 2U) / together
        );
    under[3] = static_cast<uint8_t>((together + 127U) / 255U);
}

/// Returns the part of a drawing that holds what was drawn: the whole of an
/// opaque one, and the smallest rectangle holding every pixel of one that is
/// not opaque that is not clear.
///
/// @param drawing the drawing
/// @return the rectangle, in the drawing's pixels; empty when nothing shows
layout::Rect drawn_bounds(const LayerDrawing& drawing) {
    const auto width = static_cast<int32_t>(drawing.picture.width);
    const auto height = static_cast<int32_t>(drawing.picture.height);
    if (drawing.opacity.empty())
        return {0, 0, width, height};
    int32_t left = width;
    int32_t first_row = height;
    int32_t right = 0;
    int32_t bottom = 0;
    for (int32_t row = 0; row < height; ++row) {
        const uint8_t* line = drawing.opacity.data() +
                              static_cast<std::size_t>(row) * static_cast<std::size_t>(width);
        for (int32_t column = 0; column < width; ++column) {
            if (line[column] == 0)
                continue;
            left = std::min(left, column);
            right = std::max(right, column + 1);
            first_row = std::min(first_row, row);
            bottom = row + 1;
        }
    }
    if (right <= left || bottom <= first_row)
        return {};
    return {left, first_row, right - left, bottom - first_row};
}

/// Copies a screen drawn in window pixels onto the front end's picture: each
/// picture pixel the screen covers takes the screen's pixel at the picture
/// pixel's centre in the window, or, for a screen that is not opaque, has it
/// laid over it by its opacity. Where the picture fills the window, pixel
/// for pixel, that is the drawing copied, or laid, at its place.
///
/// @param[in,out] frame the picture
/// @param drawing the screen's drawing, as large as its place
/// @param shown where the screen shows, in window pixels
/// @param view where the picture lies in the window
void stamp_onto_picture(
    artless::Surface& frame,
    const LayerDrawing& drawing,
    const layout::Rect& shown,
    const LayerView& view
) {
    const artless::Surface& drawn = drawing.picture;
    if (drawn.width == 0 || drawn.height == 0 || empty_rect(shown))
        return;
    const bool laid = !drawing.opacity.empty();
    const auto width = static_cast<int32_t>(frame.width);
    const auto height = static_cast<int32_t>(frame.height);
    // The window pixel under a picture pixel's centre, along one axis.
    const auto window_pixel = [](int32_t pixel, int32_t start, int32_t length, int32_t size) {
        return start + static_cast<int32_t>(
                           (static_cast<int64_t>(2 * pixel + 1) * length) / (2 * int64_t{size})
                       );
    };
    for (int32_t row = 0; row < height; ++row) {
        const int32_t source_row =
            window_pixel(row, view.picture.y, view.picture.height, view.picture_size.y) - shown.y;
        if (source_row < 0 || source_row >= static_cast<int32_t>(drawn.height))
            continue;
        for (int32_t column = 0; column < width; ++column) {
            const int32_t source_column =
                window_pixel(column, view.picture.x, view.picture.width, view.picture_size.x) -
                shown.x;
            if (source_column < 0 || source_column >= static_cast<int32_t>(drawn.width))
                continue;
            const std::size_t source = static_cast<std::size_t>(source_row) * drawn.width +
                                       static_cast<std::size_t>(source_column);
            const auto* from = drawn.rgb.data() + source * 3U;
            auto* to = frame.rgb.data() + (static_cast<std::size_t>(row) * frame.width +
                                           static_cast<std::size_t>(column)) *
                                              3U;
            if (laid) {
                lay_over_picture(to, from, drawing.opacity[source]);
                continue;
            }
            to[0] = from[0];
            to[1] = from[1];
            to[2] = from[2];
        }
    }
}

/// Copies a screen drawn as large as its place into a part of a layer of
/// straight colours and opacity, pixel for pixel: each pixel of an opaque
/// drawing replaces the layer's, fully opaque, and each of one that is not
/// opaque is laid over the layer's by its opacity (src over, LayerDrawing).
/// Each pixel of the part takes what copying the whole drawing gives it.
///
/// @param[in,out] rgba the layer, 4 bytes a pixel: red, green, blue and opacity
/// @param width the layer's width
/// @param height the layer's height
/// @param drawing the screen's drawing
/// @param left the layer column its first column lands on
/// @param top the layer row its first row lands on
/// @param within the part of the layer it is copied into, in layer pixels
void copy_onto_layer(
    std::vector<uint8_t>& rgba,
    int32_t width,
    int32_t height,
    const LayerDrawing& drawing,
    int32_t left,
    int32_t top,
    const layout::Rect& within
) {
    const artless::Surface& drawn = drawing.picture;
    const auto drawn_width = static_cast<int32_t>(drawn.width);
    const auto drawn_height = static_cast<int32_t>(drawn.height);
    const bool laid = !drawing.opacity.empty();
    if (laid && drawing.opacity.size() < static_cast<std::size_t>(drawn.width) * drawn.height)
        return;
    const int32_t first_row = std::max({top, within.y, 0});
    const int32_t bottom = std::min({top + drawn_height, within.y + within.height, height});
    const int32_t first_column = std::max({left, within.x, 0});
    const int32_t right = std::min({left + drawn_width, within.x + within.width, width});
    for (int32_t row = first_row; row < bottom; ++row) {
        const std::size_t source = static_cast<std::size_t>(row - top) * drawn.width +
                                   static_cast<std::size_t>(first_column - left);
        const uint8_t* from = drawn.rgb.data() + source * 3U;
        uint8_t* to =
            rgba.data() + (static_cast<std::size_t>(row) * static_cast<std::size_t>(width) +
                           static_cast<std::size_t>(first_column)) *
                              4U;
        if (laid) {
            const uint8_t* opacity = drawing.opacity.data() + source;
            for (int32_t column = first_column; column < right; ++column) {
                lay_over_layer(to, from, *opacity);
                ++opacity;
                from += 3;
                to += 4;
            }
            continue;
        }
        for (int32_t column = first_column; column < right; ++column) {
            to[0] = from[0];
            to[1] = from[1];
            to[2] = from[2];
            to[3] = 255U;
            from += 3;
            to += 4;
        }
    }
}

/// Tells whether two pictures hold the same pixels.
///
/// @param first a picture
/// @param second another
/// @return true when their sizes and pixels are the same
bool same_picture(const artless::Surface& first, const artless::Surface& second) {
    return first.width == second.width && first.height == second.height && first.rgb == second.rgb;
}

/// Tells whether two drawings hold the same pixels and opacity.
///
/// @param first a drawing
/// @param second another
/// @return true when their pictures and opacity are the same
bool same_drawing(const LayerDrawing& first, const LayerDrawing& second) {
    return same_picture(first.picture, second.picture) && first.opacity == second.opacity;
}

/// Darkens a picture once for each modal screen with a backdrop over it:
/// each pass blends the whole picture with the backdrop's colour.
///
/// @param[in,out] picture the picture
/// @param backdrop the backdrop's colour
/// @param passes how many times it is darkened
/// @param opacity the backdrop's share of each pixel, in 256ths
void darken(artless::Surface& picture, paint::Rgba backdrop, uint32_t passes, uint32_t opacity) {
    for (uint32_t pass = 0; pass < passes; ++pass)
        artless::blend_source_rect(
            picture,
            {0, 0, 1},
            {0, 0, static_cast<int32_t>(picture.width), static_cast<int32_t>(picture.height)},
            kit::rgb(backdrop),
            opacity
        );
}

/// Fits a picture into a part of a layer of straight colours and opacity
/// by the nearest pixel: each layer pixel of the rectangle takes the
/// source's pixel at the same share of its width and height, opaque, or
/// laid over the layer's by that pixel's opacity. Each pixel of the part
/// takes what fitting the whole picture gives it (OaLayer::stamp).
///
/// @param[in,out] rgba the layer, 4 bytes a pixel: red, green, blue and opacity
/// @param width the layer's width
/// @param height the layer's height
/// @param source the picture
/// @param rect where the picture lands, in layer pixels
/// @param opacity each source pixel's opacity; empty for an opaque picture
/// @param within the part of the layer it is fitted into, in layer pixels
void stamp_within(
    std::vector<uint8_t>& rgba,
    int32_t width,
    int32_t height,
    const artless::Surface& source,
    const layout::Rect& rect,
    std::span<const uint8_t> opacity,
    const layout::Rect& within
) {
    if (source.width == 0 || source.height == 0 || rect.width <= 0 || rect.height <= 0)
        return;
    const std::size_t source_pixels = static_cast<std::size_t>(source.width) * source.height;
    const bool laid = !opacity.empty();
    if (laid && opacity.size() < source_pixels)
        return;
    const int32_t first_row = std::max({rect.y, within.y, 0});
    const int32_t bottom = std::min({rect.y + rect.height, within.y + within.height, height});
    const int32_t left = std::max({rect.x, within.x, 0});
    const int32_t right = std::min({rect.x + rect.width, within.x + within.width, width});
    for (int32_t row = first_row; row < bottom; ++row) {
        const auto source_row = static_cast<std::size_t>(
            static_cast<int64_t>(row - rect.y) * source.height / rect.height
        );
        for (int32_t column = left; column < right; ++column) {
            const auto source_column = static_cast<std::size_t>(
                static_cast<int64_t>(column - rect.x) * source.width / rect.width
            );
            const std::size_t at = source_row * source.width + source_column;
            const auto* from = source.rgb.data() + at * 3U;
            auto* to =
                rgba.data() + (static_cast<std::size_t>(row) * static_cast<std::size_t>(width) +
                               static_cast<std::size_t>(column)) *
                                  4U;
            if (laid) {
                lay_over_layer(to, from, opacity[at]);
                continue;
            }
            to[0] = from[0];
            to[1] = from[1];
            to[2] = from[2];
            to[3] = 255U;
        }
    }
}

/// Fills a part of a layer of straight colours and opacity with one pixel.
///
/// @param[in,out] rgba the layer, 4 bytes a pixel: red, green, blue and opacity
/// @param width the layer's width
/// @param part the part, in layer pixels, within the layer
/// @param pixel the pixel: red, green, blue and opacity
void fill_layer_part(
    std::vector<uint8_t>& rgba,
    int32_t width,
    const layout::Rect& part,
    const std::array<uint8_t, 4>& pixel
) {
    for (int32_t row = part.y; row < part.y + part.height; ++row) {
        uint8_t* to =
            rgba.data() + (static_cast<std::size_t>(row) * static_cast<std::size_t>(width) +
                           static_cast<std::size_t>(part.x)) *
                              4U;
        for (int32_t column = 0; column < part.width; ++column) {
            std::memcpy(to, pixel.data(), pixel.size());
            to += 4;
        }
    }
}

/// Returns the part of a drawing that differs from the one it replaces: the
/// smallest rectangle holding every pixel whose colour or opacity differs.
/// Two drawings of different sizes, or one with an opacity for each pixel
/// and one without, differ everywhere.
///
/// @param was the drawing replaced
/// @param now the drawing that replaces it
/// @return the rectangle, in the drawings' pixels; empty when they are the same
layout::Rect changed_part(const LayerDrawing& was, const LayerDrawing& now) {
    const auto width = static_cast<int32_t>(now.picture.width);
    const auto height = static_cast<int32_t>(now.picture.height);
    if (was.picture.width != now.picture.width || was.picture.height != now.picture.height ||
        was.picture.rgb.size() != now.picture.rgb.size() ||
        was.opacity.size() != now.opacity.size())
        return {0, 0, width, height};
    const bool opacities = !now.opacity.empty();
    const std::size_t row_bytes = static_cast<std::size_t>(width) * 3U;
    int32_t left = width;
    int32_t right = 0;
    int32_t first_row = height;
    int32_t bottom = 0;
    for (int32_t row = 0; row < height; ++row) {
        const std::size_t first_pixel = static_cast<std::size_t>(row) * width;
        const uint8_t* was_rgb = was.picture.rgb.data() + first_pixel * 3U;
        const uint8_t* now_rgb = now.picture.rgb.data() + first_pixel * 3U;
        const uint8_t* was_opacity = opacities ? was.opacity.data() + first_pixel : nullptr;
        const uint8_t* now_opacity = opacities ? now.opacity.data() + first_pixel : nullptr;
        if (std::memcmp(was_rgb, now_rgb, row_bytes) == 0 &&
            (!opacities ||
             std::memcmp(was_opacity, now_opacity, static_cast<std::size_t>(width)) == 0))
            continue;
        const auto differs = [&](int32_t column) {
            const auto at = static_cast<std::size_t>(column);
            return std::memcmp(was_rgb + at * 3U, now_rgb + at * 3U, 3U) != 0 ||
                   (opacities && was_opacity[at] != now_opacity[at]);
        };
        int32_t row_left = 0;
        while (!differs(row_left))
            ++row_left;
        int32_t row_right = width;
        while (!differs(row_right - 1))
            --row_right;
        left = std::min(left, row_left);
        right = std::max(right, row_right);
        first_row = std::min(first_row, row);
        bottom = row + 1;
    }
    if (right <= left || bottom <= first_row)
        return {};
    return {left, first_row, right - left, bottom - first_row};
}

/// How the window shows the canvas, for the rectangles automation lists the
/// layer's controls at.
struct WindowPlace {
    SDL_Renderer* renderer{}; ///< the renderer; null shows the canvas one to one
    float density{1.0F};      ///< the window's pixels to a window coordinate
    /// The front end's picture is drawn in the window, the screens over it
    /// in the window's own pixels (LayerPlacement::shown); otherwise the
    /// screens lie on the match's canvas, or the frame holds them.
    bool front_end{};
    SDL_FRect picture{};     ///< where the picture lies in the window, in its pixels
    double scale_x{};        ///< window pixels per picture pixel, across
    double scale_y{};        ///< window pixels per picture pixel, down
    int32_t output_width{};  ///< the window's width, in its pixels
    int32_t output_height{}; ///< the window's height, in its pixels
};

/// Returns how the window shows the canvas now, as present places the layer.
///
/// @param renderer the renderer; may be null
/// @param match a match shows
/// @param surface_width the front end's picture's width, without a logical presentation
/// @param surface_height its height
/// @param scaling how Menu scaling holds the picture, used when no logical
///     presentation is set
/// @return the placement
WindowPlace window_place(
    SDL_Renderer* renderer,
    bool match,
    int32_t surface_width,
    int32_t surface_height,
    render_policy::MenuScaling scaling
) {
    WindowPlace place{};
    place.renderer = renderer;
    if (renderer == nullptr)
        return place;
    SDL_Window* window = SDL_GetRenderWindow(renderer);
    if (window != nullptr) {
        const float density = SDL_GetWindowPixelDensity(window);
        if (density > 0.0F)
            place.density = density;
    }
    if (match)
        return place;
    int frame_w = surface_width;
    int frame_h = surface_height;
    int logical_w = 0;
    int logical_h = 0;
    SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
    if (SDL_GetRenderLogicalPresentation(renderer, &logical_w, &logical_h, &mode) &&
        mode != SDL_LOGICAL_PRESENTATION_DISABLED && logical_w > 0 && logical_h > 0) {
        frame_w = logical_w;
        frame_h = logical_h;
    }
    if (frame_w <= 0 || frame_h <= 0)
        return place;
    const WindowSurface surface = window_surface(window, renderer);
    const int pixel_w = surface.pixel_width > 0 ? surface.pixel_width : 0;
    const int pixel_h = surface.pixel_height > 0 ? surface.pixel_height : 0;
    if (pixel_w <= 0 || pixel_h <= 0)
        return place;
    // The mode SDL is presenting with, so a whole-steps picture is not read
    // back as a letterbox. With none set, Menu scaling decides.
    const bool whole_steps =
        mode == SDL_LOGICAL_PRESENTATION_INTEGER_SCALE ||
        (mode == SDL_LOGICAL_PRESENTATION_DISABLED &&
         render_policy::frame_fit(scaling, pixel_w, pixel_h, frame_w, frame_h) ==
             render_policy::FrameFit::whole_steps);
    const PlacedFrame placed = place_frame(window, renderer, frame_w, frame_h, whole_steps);
    if (!(placed.drawn.w > 0.0F) || !(placed.drawn.h > 0.0F))
        return place;
    place.front_end = true;
    place.picture = placed.drawn;
    place.scale_x = static_cast<double>(placed.drawn.w) / static_cast<double>(frame_w);
    place.scale_y = static_cast<double>(placed.drawn.h) / static_cast<double>(frame_h);
    place.output_width = pixel_w;
    place.output_height = pixel_h;
    return place;
}

/// A rectangle's edges on the canvas, not yet whole pixels.
struct Edges {
    double left{};   ///< its left edge
    double top{};    ///< its top edge
    double right{};  ///< the edge right of it
    double bottom{}; ///< the edge under it
};

/// Returns where a rectangle of a screen's points lies where the screen is
/// placed: the whole pixels the nearest pixel's rule stamps it on
/// (OaLayer::stamp). For a screen drawn at its scale as large as its place,
/// on the front end and the in-match Settings, those are the pixels it is
/// drawn on.
///
/// @param placed where the screen shows
/// @param points the rectangle, in the screen's points
/// @param scale_percent the scale the screen is drawn at
/// @return the edges; all 0 when the screen has no size
Edges screen_edges(const LayerPlacement& placed, const kit::Rect& points, int32_t scale_percent) {
    const kit::Rect drawn = kit::to_canvas(points, scale_percent);
    const kit::Rect whole =
        kit::to_canvas({0, 0, placed.points_width, placed.points_height}, scale_percent);
    if (whole.width <= 0 || whole.height <= 0)
        return {};
    const auto along = [](int32_t start, int32_t shown_length, int32_t length, int32_t pixel) {
        // The first pixel whose nearest drawn pixel is at or past this one.
        const int64_t scaled = static_cast<int64_t>(pixel) * shown_length;
        const int64_t first = scaled >= 0 ? (scaled + length - 1) / length : scaled / length;
        return static_cast<double>(start + first);
    };
    const auto& shown = placed.shown;
    return {
        along(shown.x, shown.width, whole.width, drawn.x),
        along(shown.y, shown.height, whole.height, drawn.y),
        along(shown.x, shown.width, whole.width, drawn.x + drawn.width),
        along(shown.y, shown.height, whole.height, drawn.y + drawn.height),
    };
}

/// Returns the window's pixels a canvas rectangle is drawn on: over the
/// front end's picture those whose centres it holds, clipped to the window,
/// as the picture's own pixels are scaled there; in a match its corners
/// through the renderer; without one, the canvas's own.
///
/// @param place how the window shows the canvas
/// @param edges the rectangle's edges on the canvas
/// @return the rectangle, in the window's pixels
layout::Rect window_rect_of(const WindowPlace& place, const Edges& edges) {
    if (place.renderer == nullptr) {
        const auto whole = [](double edge) { return static_cast<int32_t>(std::lround(edge)); };
        return {
            whole(edges.left),
            whole(edges.top),
            whole(edges.right) - whole(edges.left),
            whole(edges.bottom) - whole(edges.top)
        };
    }
    if (place.front_end) {
        const auto pixel = [](double area_start, double scale, double edge) {
            return static_cast<int32_t>(std::ceil(area_start + edge * scale - 0.5));
        };
        const int32_t left =
            std::clamp(pixel(place.picture.x, place.scale_x, edges.left), 0, place.output_width);
        const int32_t first_row =
            std::clamp(pixel(place.picture.y, place.scale_y, edges.top), 0, place.output_height);
        const int32_t right = std::clamp(
            pixel(place.picture.x, place.scale_x, edges.right), left, place.output_width
        );
        const int32_t bottom = std::clamp(
            pixel(place.picture.y, place.scale_y, edges.bottom), first_row, place.output_height
        );
        return {left, first_row, right - left, bottom - first_row};
    }
    float left = 0.0F;
    float first_row = 0.0F;
    float right = 0.0F;
    float bottom = 0.0F;
    if (!frame_to_window(
            place.renderer,
            static_cast<float>(edges.left),
            static_cast<float>(edges.top),
            &left,
            &first_row
        ) ||
        !frame_to_window(
            place.renderer,
            static_cast<float>(edges.right),
            static_cast<float>(edges.bottom),
            &right,
            &bottom
        ))
        return {};
    const auto pixel = [&place](float coordinate) {
        return static_cast<int32_t>(std::lround(coordinate * place.density));
    };
    return {
        pixel(left), pixel(first_row), pixel(right) - pixel(left), pixel(bottom) - pixel(first_row)
    };
}

/// Returns the window's pixels a rectangle of a front-end screen is drawn on:
/// its edges, which are window pixels already, clipped to the window.
///
/// @param place how the window shows the canvas
/// @param edges the rectangle's edges, in the window's pixels
/// @return the rectangle, in the window's pixels
layout::Rect window_rect_at(const WindowPlace& place, const Edges& edges) {
    const auto whole = [](double edge) { return static_cast<int32_t>(std::lround(edge)); };
    const int32_t left = std::clamp(whole(edges.left), 0, place.output_width);
    const int32_t first_row = std::clamp(whole(edges.top), 0, place.output_height);
    const int32_t right = std::clamp(whole(edges.right), left, place.output_width);
    const int32_t bottom = std::clamp(whole(edges.bottom), first_row, place.output_height);
    return {left, first_row, right - left, bottom - first_row};
}

/// Returns the canvas edges a window rectangle covers: its corners mapped
/// back through the canvas's placement, as the game maps the pointer.
///
/// @param place how the window shows the canvas
/// @param window the rectangle, in the window's pixels
/// @return the edges, in canvas pixels; the window's own without a renderer
Edges canvas_edges_of(const WindowPlace& place, const layout::Rect& window) {
    const Edges own{
        static_cast<double>(window.x),
        static_cast<double>(window.y),
        static_cast<double>(window.x) + static_cast<double>(window.width),
        static_cast<double>(window.y) + static_cast<double>(window.height)
    };
    if (place.renderer == nullptr)
        return own;
    const FrameShift shift = renderer_frame_shift(place.renderer);
    const auto to_canvas = [&place,
                            &shift](int32_t x, int32_t y, float& canvas_x, float& canvas_y) {
        if (!SDL_RenderCoordinatesFromWindow(
                place.renderer,
                static_cast<float>(x) / place.density,
                static_cast<float>(y) / place.density,
                &canvas_x,
                &canvas_y
            ))
            return false;
        canvas_x += shift.x;
        canvas_y += shift.y;
        return true;
    };
    float left = 0.0F;
    float first_row = 0.0F;
    float right = 0.0F;
    float bottom = 0.0F;
    if (!to_canvas(window.x, window.y, left, first_row) ||
        !to_canvas(window.x + window.width, window.y + window.height, right, bottom))
        return own;
    return {left, first_row, right, bottom};
}

/// Returns the canvas rectangle a window rectangle covers: its edges
/// (canvas_edges_of), the top left rounded down and the bottom right up.
///
/// @param place how the window shows the canvas
/// @param window the rectangle, in the window's pixels
/// @return the rectangle, in canvas pixels; the window's own without a renderer
layout::Rect canvas_rect_of(const WindowPlace& place, const layout::Rect& window) {
    const Edges edges = canvas_edges_of(place, window);
    const auto down = [](double edge) { return static_cast<int32_t>(std::floor(edge)); };
    const auto up = [](double edge) { return static_cast<int32_t>(std::ceil(edge)); };
    return {
        down(edges.left),
        down(edges.top),
        up(edges.right) - down(edges.left),
        up(edges.bottom) - down(edges.top)
    };
}

/// Returns how far a canvas point lies from a rectangle's edges, in canvas
/// pixels.
///
/// A point inside the edges is no distance. Outside, the distance is to the
/// nearest edge, as the touch dispatcher measures a gadget's, unrounded so
/// that a control drawn between canvas pixels is no nearer than it shows.
/// Edges with no area are as far as a distance can be.
///
/// @param x the point's column, in canvas pixels
/// @param y the point's row
/// @param edges the rectangle's edges, in canvas pixels
/// @return the distance
float distance_to_edges(float x, float y, const Edges& edges) noexcept {
    if (!(edges.right > edges.left) || !(edges.bottom > edges.top))
        return std::numeric_limits<float>::infinity();
    const double across = std::max({edges.left - x, 0.0, x - edges.right});
    const double down = std::max({edges.top - y, 0.0, y - edges.bottom});
    return static_cast<float>(std::hypot(across, down));
}

/// Sets a control's rectangles: in the window's pixels, and on the canvas.
///
/// @param[out] control the control
/// @param place how the window shows the canvas
/// @param window where it lies, in the window's pixels (window_rect_of, window_rect_at)
void place_control(
    AutomationControl& control, const WindowPlace& place, const layout::Rect& window
) {
    const layout::Rect canvas = canvas_rect_of(place, window);
    control.x = canvas.x;
    control.y = canvas.y;
    control.width = canvas.width;
    control.height = canvas.height;
    control.window_pixels = true;
    control.window_x = window.x;
    control.window_y = window.y;
    control.window_width = window.width;
    control.window_height = window.height;
}

/// The automation text of the main menu's Settings button.
constexpr std::string_view kSettingsButtonText = "Settings";

/// GET MAP's screen over a battle room, which a game pushes. Its button,
/// its line and its bar ("get-map", "get-map-text" and "get-map-progress")
/// stand on the battle room as the OA button stands on the main menu, so
/// automation lists them as it lists that button, with no dialog.
constexpr std::string_view kGetMapScreen = "get-map";

/// Returns a quotient rounded down, for a numerator below 0 too.
///
/// @param numerator the numerator
/// @param denominator the denominator, above 0
/// @return floor(numerator / denominator)
int32_t floor_div(int32_t numerator, int32_t denominator) noexcept {
    const int32_t quotient = numerator / denominator;
    return numerator % denominator < 0 ? quotient - 1 : quotient;
}

/// Returns the size class a screen of the front end is laid out at.
///
/// @param view what the screen is placed on
/// @return the view's class; Compact in a match
kit::SizeClass front_class(const LayerView& view) noexcept {
    return view.match ? kit::SizeClass::compact : view.frame.size_class;
}

/// Returns where a notice or a question shows: centred in the view's room at
/// its scale, its corners rounded with the class's dialog radius.
///
/// @param view what it is placed on
/// @param box_width its width, in points
/// @param box_height its height, in points
/// @return its place
LayerPlacement centred_box(const LayerView& view, int32_t box_width, int32_t box_height) noexcept {
    const kit::Metrics& sized = kit::metrics_of(front_class(view));
    LayerPlacement placed = centred_placement(view, box_width, box_height);
    placed.corner_radius = sized.dialog_radius;
    return placed;
}

/// Returns where a notice of a height shows: centred, its class's notice
/// width wide.
///
/// @param view what it is placed on
/// @param box_height its height, in points
/// @return its place
LayerPlacement centred_box(const LayerView& view, int32_t box_height) noexcept {
    const kit::Metrics& sized = kit::metrics_of(front_class(view));
    return centred_box(view, sized.notice_width, box_height);
}

/// Returns one of the Library's words in the language shown.
///
/// @param english the word, in English as the Library's text.hpp writes it
/// @return its translation, or the English
std::string_view library_word(void* /*context*/, std::string_view english) {
    return oa::data::languages::interface_text(english);
}

/// Returns the main menu's OA button's text for automation, in the language
/// shown. While the package count is final it is "Library · 1 package" or
/// "Library · N packages", and "Library · N packages · 1 update" or
/// "Library · N packages · M updates" while updates wait. A package is a
/// mod, a map pack, a language pack, a mutator or a downloaded expansion. While the
/// count is 0 or not final the package count is left out: "Library", or
/// "Library · 1 update" and "Library · N updates".
///
/// @param updates the updates that wait (EngineServices::library_update_count)
/// @param packages_ready the package count is final and is not 0
/// @param packages how many packages the player has added
/// @return the text
std::string library_button_text(std::size_t updates, bool packages_ready, std::size_t packages) {
    namespace words = oa::ui::library::words;
    const oa::ui::library::TextHooks lookup{nullptr, library_word};
    std::string text(oa::ui::library::shown(lookup, words::title_library));
    const auto join = [&](std::string_view pattern, std::string number) {
        text += " \u00B7 ";
        text += oa::ui::library::filled(lookup, pattern, {{"count", number}});
    };
    if (packages_ready)
        join(
            packages == 1 ? words::package_count_one : words::package_count_many,
            std::to_string(packages)
        );
    if (updates != 0)
        join(
            updates == 1 ? words::update_count_one : words::update_count_many,
            std::to_string(updates)
        );
    return text;
}

/// Returns the parts of a notice or a question that its pointer and its keys
/// move: the hover, the press, the marked button and a finger's shift.
///
/// @param box the notice or the question
/// @return those parts
template <typename Box>
auto pointed_look(const Box& box) noexcept {
    return std::make_tuple(
        box.hovered, box.pressed, box.marked, box.finger_shift_x, box.finger_shift_y
    );
}

/// Returns the parts of a screen's interaction its drawing shows.
///
/// @param shown the interaction
/// @return the hover, the press, the focus, whether it shows and a
///     finger's shift
auto pointed_look(const kit::Interaction& shown) noexcept {
    return std::make_tuple(
        shown.hovered,
        shown.pressed,
        shown.focused,
        shown.focus_shown,
        shown.finger_shift.x,
        shown.finger_shift.y
    );
}

/// Counts a look an input moved in a screen's revision, so that a press
/// that hit no button but took the hover with it is drawn too.
///
/// @param answer what the screen answered the input
/// @param moved the input moved the screen's look
/// @param[in,out] revision the screen's revision
/// @return the answer; redraw in place of none when the look moved
LayerAnswer with_moved_look(LayerAnswer answer, bool moved, uint64_t& revision) noexcept {
    if (!moved)
        return answer;
    ++revision;
    return answer == LayerAnswer::none ? LayerAnswer::redraw : answer;
}

} // namespace

// ---------------------------------------------------------------------------------------------
// The settings dialog as a screen of the layer

namespace {

/// Returns the practice pad's key for a key the player pressed or let go:
/// Shift, Ctrl and Alt, either side, and the letters and digits by the
/// legend their keycap shows.
///
/// @param sdl_key the SDL keycode
/// @return the pad's key; nothing for a key the dialog answers itself (Tab,
///     the arrows, Space, Enter, Escape, the page keys) and every other key
std::optional<settings::PracticeKey> practice_key(uint32_t sdl_key) {
    using settings::PracticeModifier;
    switch (sdl_key) {
    case SDLK_LSHIFT:
    case SDLK_RSHIFT:
        return settings::PracticeKey{PracticeModifier::shift, "Shift"};
    case SDLK_LCTRL:
    case SDLK_RCTRL:
        return settings::PracticeKey{PracticeModifier::ctrl, "Ctrl"};
    case SDLK_LALT:
    case SDLK_RALT:
        return settings::PracticeKey{PracticeModifier::alt, "Alt"};
    default:
        break;
    }
    if ((sdl_key >= SDLK_A && sdl_key <= SDLK_Z) || (sdl_key >= SDLK_0 && sdl_key <= SDLK_9))
        return settings::PracticeKey{PracticeModifier::none, std::string(SDL_GetKeyName(sdl_key))};
    return std::nullopt;
}

} // namespace

/// The settings dialog as a screen of the OA layer: modal, over a backdrop,
/// centred on the main menu's picture or on the match's window, and moved by
/// its title.
struct OaLayer::SettingsScreen final : LayerScreen {
    /// Makes the screen of the dialog open now.
    ///
    /// @param layer the layer, whose dialog it shows
    /// @param in_match the dialog was opened in a match; otherwise on the main menu
    SettingsScreen(OaLayer& layer, bool in_match) noexcept : layer_(layer), in_match_(in_match) {}

    /// Returns "settings".
    ///
    /// @return the name
    [[nodiscard]] std::string_view name() const override { return kSettingsName; }

    /// Returns where the dialog shows unmoved: on the main menu at the
    /// view's size class, centred in the window at its scale; in a match at
    /// the class, scale and place OaLayer::match_dialog gives, or on a phone
    /// at Compact fitted to the safe area. Its corners take its class's
    /// window radius. The layer moves it where the player put it
    /// (OaLayer::shown_placement).
    ///
    /// @param view what the screen is placed on
    /// @return its place; empty once the dialog closed, or off its screen
    [[nodiscard]] LayerPlacement placement(const LayerView& view) const override {
        if (layer_.settings_dialog() == nullptr)
            return {};
        if (!in_match_) {
            if (view.match || layer_.place() != GamePlace::main_menu)
                return {};
            // On a phone the whole room, with square corners.
            if (view.phone)
                return centred_placement(view, view.frame.area.width, view.frame.area.height);
            // At the view's class (lay_out), centred at its scale.
            const kit::Metrics& sized = kit::metrics_of(front_class(view));
            LayerPlacement placed =
                centred_placement(view, sized.dialog_width, sized.dialog_height);
            placed.corner_radius = sized.window_radius;
            return placed;
        }
        if (!view.match || view.match_layout == nullptr)
            return {};
        if (view.phone) {
            const auto place = window_placement::phone_window(*view.match_layout);
            return {place.shown, place.size.x, place.size.y, place.scale_percent, 0};
        }
        // At its own class (lay_out) and scale, which input maps back by.
        const MatchDialogPlace place = OaLayer::match_dialog(
            *view.match_layout, view.interface_percent, view.fit_safe_area, view.window_size
        );
        const kit::Metrics& sized = kit::metrics_of(place.size_class);
        return {
            place.shown,
            sized.dialog_width,
            sized.dialog_height,
            place.scale_percent,
            sized.window_radius
        };
    }

    /// Tells that the dialog takes every input.
    ///
    /// @return true
    [[nodiscard]] bool modal() const override { return true; }

    /// Tells that what lies under the dialog darkens.
    ///
    /// @return true
    [[nodiscard]] bool backdrop() const override { return true; }

    /// Tells whether every change to what the dialog draws moves its
    /// revision: in a match, where tick moves it for every change the dialog
    /// takes from outside its input (the downloads, the Library, the
    /// practice pad), so the match's layer keeps its drawing while the
    /// revision holds; on the main menu it is drawn again each frame.
    ///
    /// @return true in a match
    [[nodiscard]] bool revision_covers_drawing() const override { return in_match_; }

    /// Lays the dialog out at the view's size class on the main menu, and in
    /// a match at the class OaLayer::match_dialog gives (Dialog::size_class),
    /// and gives it that class's fonts, which its drawing and its input share.
    ///
    /// @param view what the screen is placed on
    void lay_out(const LayerView& view) override {
        auto* dialog = layer_.settings_dialog();
        if (dialog == nullptr)
            return;
        // Off its match the dialog keeps its class until its tick closes it.
        if (!(in_match_ && (!view.match || view.match_layout == nullptr))) {
            const kit::SizeClass size_class = in_match_ ? OaLayer::match_dialog(
                                                              *view.match_layout,
                                                              view.interface_percent,
                                                              view.fit_safe_area,
                                                              view.window_size
                                                          )
                                                              .size_class
                                                        : front_class(view);
            kit::Point phone_room{};
            if (view.phone && in_match_)
                phone_room = window_placement::phone_window(*view.match_layout).size;
            else if (view.phone)
                phone_room = {view.frame.area.width, view.frame.area.height};
            if (dialog->size_class != size_class || dialog->phone_room.x != phone_room.x ||
                dialog->phone_room.y != phone_room.y) {
                dialog->size_class = size_class;
                dialog->phone_room = phone_room;
                ++revision_;
            }
        }
        // The pointer, the keys and the wheel find each control where the
        // drawing puts it (drawing_fonts passes the same fonts on the canvas).
        dialog->drawn_fonts = layer_.screen_fonts(dialog->size_class);
    }

    /// Draws the dialog with the dialog's fonts and the settings icon, at
    /// the canvas's scale. The layer's canvas carries the app icon; this
    /// screen replaces it, on the main menu and in a match.
    ///
    /// @param canvas where it draws
    void draw(const kit::Canvas& canvas) const override {
        const auto* dialog = layer_.settings_dialog();
        if (dialog == nullptr || !kit::can_draw(canvas) || canvas.fonts == nullptr)
            return;
        kit::Canvas drawn = canvas;
        drawn.icon = layer_.settings_icon();
        settings::draw_dialog(drawn, *dialog);
    }

    /// Takes a pointer's move, press or release: a finger's press takes the
    /// nearest control within reach.
    ///
    /// @param kind pointer_move, pointer_down or pointer_up
    /// @param button the pointer's button
    /// @param at the pointer, in the dialog's pixels
    /// @param finger_reach a finger's reach in the dialog's pixels; 0 for a mouse
    /// @return what the dialog did
    LayerAnswer
    pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) override {
        auto* dialog = layer_.settings_dialog();
        if (dialog == nullptr)
            return LayerAnswer::close;
        auto action = settings::DialogAction::none;
        switch (kind) {
        case ScreenInputKind::pointer_move:
            action = settings::dialog_pointer_move(*dialog, at.x, at.y);
            break;
        case ScreenInputKind::pointer_down:
            if (button == SDL_BUTTON_LEFT)
                action = finger_reach > 0
                             ? settings::dialog_finger_down(*dialog, at.x, at.y, finger_reach)
                             : settings::dialog_pointer_down(*dialog, at.x, at.y);
            break;
        case ScreenInputKind::pointer_up:
            if (button == SDL_BUTTON_LEFT)
                action = settings::dialog_pointer_up(*dialog, at.x, at.y);
            break;
        default:
            break;
        }
        return take_action(action);
    }

    /// Takes a key's press. The dialog has nothing more to tell of its
    /// controls, so the information key goes on, which under the modal
    /// dialog does nothing.
    ///
    /// @param pressed the key
    /// @return what the dialog did; pass for the information key
    LayerAnswer key(kit::Key pressed, uint32_t /*sdl_key*/) override {
        auto* dialog = layer_.settings_dialog();
        if (dialog == nullptr)
            return LayerAnswer::close;
        if (pressed == kit::Key::info)
            return LayerAnswer::pass;
        return take_action(settings::dialog_key(*dialog, pressed));
    }

    /// Takes a key's press before the layer maps it to the kit's keys: on
    /// Accessibility, the practice pad takes Shift, Ctrl, Alt, the letters
    /// and the digits (practice_key), which reach nothing else; every other
    /// key, and every key on the other sections, goes on to key.
    ///
    /// @param sdl_key the SDL keycode
    /// @return redraw when the pad shows something else, none when it took
    ///     the key and shows the same; pass for a key it does not take
    LayerAnswer shortcut(uint32_t sdl_key, uint16_t /*modifiers*/) override {
        const auto action = layer_.section_action();
        if (action != pad_controls::Action::none)
            return pad_action(action);
        return practice(sdl_key, true);
    }

    /// Steps through the sections in their displayed order, including registered pages.
    LayerAnswer pad_action(pad_controls::Action action) override {
        const bool next = action == pad_controls::Action::focus_next;
        if (!next && action != pad_controls::Action::focus_previous)
            return LayerAnswer::pass;
        auto* dialog = layer_.settings_dialog();
        if (!dialog || dialog->open_list != settings::no_control)
            return LayerAnswer::pass;
        const auto list = display_list();
        for (const auto& section : list.composites) {
            if (section.id != settings::section_list_control || section.parts.size() < 2)
                continue;
            const auto& parts = section.parts;
            for (std::size_t index = 0; index < parts.size(); ++index) {
                const auto* tab = kit::control_of(list, parts[index]);
                if (!tab || !tab->checked)
                    continue;
                const auto step = next ? 1 : parts.size() - 1;
                dialog->focused = parts[(index + step) % parts.size()];
                dialog->focus_shown = true;
                dialog->pointer_hid_ring = false;
                return take_action(settings::dialog_key(*dialog, kit::Key::space));
            }
        }
        return LayerAnswer::pass;
    }

    /// Takes a key's release: the practice pad's keys on Accessibility, as
    /// shortcut takes their presses.
    ///
    /// @param sdl_key the SDL keycode
    /// @return what the pad did; pass for a key it does not take
    LayerAnswer key_up(uint32_t sdl_key, uint16_t /*modifiers*/) override {
        return practice(sdl_key, false);
    }

    /// Takes a turn of the wheel, which scrolls the open section; nothing
    /// under the dialog sees it.
    ///
    /// @param at the pointer, in the dialog's pixels
    /// @param notches how far the wheel turned
    /// @return what the dialog did
    LayerAnswer wheel(kit::Point at, float notches) override {
        auto* dialog = layer_.settings_dialog();
        if (dialog == nullptr)
            return LayerAnswer::close;
        return take_action(settings::dialog_wheel(*dialog, at.x, at.y, notches));
    }

    /// Returns the dialog's display list, measured in the fonts it is drawn in.
    ///
    /// @return the list; empty once the dialog closed
    [[nodiscard]] kit::DisplayList display_list() const override {
        const auto* dialog = layer_.settings_dialog();
        if (dialog == nullptr)
            return {};
        return settings::geometry::dialog_list(*dialog, layer_.screen_fonts(dialog->size_class));
    }

    /// Returns the fonts of the dialog's size class, on the menu and in a match.
    ///
    /// @return the fonts; null once the dialog closed
    [[nodiscard]] const kit::Fonts* drawing_fonts() const override {
        const auto* dialog = layer_.settings_dialog();
        if (dialog == nullptr)
            return nullptr;
        return layer_.screen_fonts(dialog->size_class);
    }

    /// Returns the dialog's hover, press and focus.
    ///
    /// @return the interaction; none once the dialog closed
    [[nodiscard]] kit::Interaction interaction() const override {
        const auto* dialog = layer_.settings_dialog();
        if (dialog == nullptr)
            return {};
        kit::Interaction shown{};
        shown.hovered = dialog->hovered;
        shown.pressed = dialog->pressed;
        shown.focused = dialog->focused;
        shown.focus_shown = dialog->focus_shown;
        shown.pointer_hid_ring = dialog->pointer_hid_ring;
        shown.finger_shift = {dialog->finger_shift_x, dialog->finger_shift_y};
        return shown;
    }

    /// Brings the dialog up to date: Hardware acceleration's status follows
    /// the renderer, Touch shows once a finger turns the touch controls on,
    /// and Controller once a gamepad sends input, with its Steam Input
    /// notice while that applies. Language's rows follow the catalogues and
    /// the download queue, so a match draws the field again as a pack
    /// arrives, and Mods' updates and its line on the check for updates
    /// follow the Library's model and the registries. Off the main menu the
    /// main menu's dialog closes as Cancel; once the in-game menu's column no
    /// longer shows under it, the match's closes as OK. Accessibility's
    /// practice pad is told the time (dialog_practice_tick).
    ///
    /// @return close when the dialog closed
    LayerAnswer tick() override {
        auto* dialog = layer_.settings_dialog();
        if (dialog == nullptr)
            return LayerAnswer::close;
        if (in_match_) {
            if (!layer_.in_match() || !layer_.game_says(layer_.game_.game_menu_shown)) {
                // OK always closes the dialog; a failed save is reported
                // where it happens.
                ++revision_;
                std::ignore = layer_.take_settings_action(settings::DialogAction::accepted);
                return LayerAnswer::close;
            }
        } else if (layer_.place() != GamePlace::main_menu) {
            // Cancel always closes an open dialog.
            std::ignore = layer_.take_settings_action(settings::DialogAction::cancelled);
            return LayerAnswer::close;
        }
        // The front end draws every frame. A match draws this dialog again
        // only when the revision moves, so a download's progress has to.
        bool changed = layer_.engine_.refresh_settings != nullptr &&
                       layer_.engine_.refresh_settings(layer_.engine_.context, *dialog);
        // The practice pad's time: Slow keys' wait and Hold to confirm's bar
        // move while a key is held.
        changed = settings::dialog_practice_tick(*dialog, SDL_GetTicks()) ==
                      settings::DialogAction::redraw ||
                  changed;
        if (!changed)
            return LayerAnswer::none;
        ++revision_;
        return LayerAnswer::redraw;
    }

    /// Returns the dialog's revision, which counts the actions it took.
    ///
    /// @return the revision
    [[nodiscard]] uint64_t revision() const override { return revision_; }

    /// Closes a dialog still open as Cancel closes it.
    void close(bool /*by_key*/) override {
        if (layer_.settings_dialog() != nullptr)
            std::ignore = layer_.take_settings_action(settings::DialogAction::cancelled);
    }

    /// Puts an action of the dialog in effect and plays its sound: OK and
    /// Cancel have their own, and a press that worked a control clicks,
    /// unless it opened a screen, which had its sound as it opened.
    ///
    /// @param action what the dialog's event asked
    /// @return close when the dialog closed; none when it asked nothing
    LayerAnswer take_action(settings::DialogAction action) {
        auto* dialog = layer_.settings_dialog();
        const bool clicked = dialog != nullptr && std::exchange(dialog->clicked, false);
        const uint64_t played = layer_.sounds_played();
        if (action == settings::DialogAction::accepted)
            layer_.play_sound(LayerSound::accept);
        else if (action == settings::DialogAction::cancelled)
            layer_.play_sound(LayerSound::cancel);
        if (action == settings::DialogAction::none)
            return LayerAnswer::none;
        ++revision_;
        const bool closed = layer_.take_settings_action(action);
        if (clicked && layer_.sounds_played() == played)
            layer_.play_sound(LayerSound::press);
        return closed ? LayerAnswer::close : LayerAnswer::redraw;
    }

  private:

    /// Hands a key's press or release to the practice pad while
    /// Accessibility shows in the engine's settings.
    ///
    /// @param sdl_key the SDL keycode
    /// @param down true for a press, false for a release
    /// @return redraw or none when the pad took the key; pass otherwise
    LayerAnswer practice(uint32_t sdl_key, bool down) {
        auto* dialog = layer_.settings_dialog();
        if (dialog == nullptr || dialog->page != settings::Page::accessibility ||
            dialog->kind != settings::DialogKind::engine)
            return LayerAnswer::pass;
        const std::optional<settings::PracticeKey> pressed = practice_key(sdl_key);
        if (!pressed)
            return LayerAnswer::pass;
        if (settings::dialog_practice_key(*dialog, *pressed, down, SDL_GetTicks()) !=
            settings::DialogAction::redraw)
            return LayerAnswer::none;
        ++revision_;
        return LayerAnswer::redraw;
    }

    OaLayer& layer_;      ///< the layer whose dialog it shows
    bool in_match_{};     ///< opened in a match; otherwise on the main menu
    uint64_t revision_{}; ///< counts the actions the dialog took and the changes its tick made
};

namespace {

/// Returns the Library's tab a tab of the settings dialog names.
///
/// @param tab the dialog's tab (Dialog::library_tab)
/// @return the Library's
oa::ui::library::Tab library_tab_of(settings::LibraryTab tab) noexcept {
    namespace library = oa::ui::library;
    switch (tab) {
    case settings::LibraryTab::mods:
        return library::Tab::mods;
    case settings::LibraryTab::maps:
        return library::Tab::maps;
    case settings::LibraryTab::languages:
        return library::Tab::languages;
    case settings::LibraryTab::updates:
        return library::Tab::updates;
    case settings::LibraryTab::registries:
        return library::Tab::registries;
    case settings::LibraryTab::keys:
        return library::Tab::keys;
    }
    return library::Tab::mods;
}

/// Returns the layer's Window size for the setting's: the same four choices
/// under the same preference key.
///
/// @param size the setting
/// @return the layer's choice
window_placement::WindowSize placement_window_size(settings::WindowSize size) noexcept {
    switch (size) {
    case settings::WindowSize::compact:
        return window_placement::WindowSize::compact;
    case settings::WindowSize::regular:
        return window_placement::WindowSize::regular;
    case settings::WindowSize::large:
        return window_placement::WindowSize::large;
    case settings::WindowSize::automatic:
        break;
    }
    return window_placement::WindowSize::automatic;
}

/// Returns the pages a registry of settings pages holds, as the dialog lists them.
///
/// @param registry the registry
/// @return the pages, in registration order
std::vector<settings::RegisteredPage> registered_pages(const SettingsRegistry& registry) {
    std::vector<settings::RegisteredPage> pages;
    pages.reserve(registry.page_count);
    for (uint32_t index = 0; index < registry.page_count; ++index) {
        const SettingsPageDesc& desc = registry.pages[index];
        settings::RegisteredPage page;
        if (desc.id != nullptr)
            page.id = desc.id;
        if (desc.title != nullptr)
            page.title = desc.title;
        if (desc.owner != nullptr)
            page.owner = desc.owner;
        page.rows = desc.rows;
        page.row_count = desc.row_count;
        page.applied = desc.applied;
        page.state = desc.state;
        pages.push_back(std::move(page));
    }
    return pages;
}

} // namespace

void OaLayer::push_settings(bool in_match) {
    push(std::make_unique<SettingsScreen>(*this, in_match));
    play_sound(LayerSound::open);
}

void OaLayer::take_settings_screen_action(settings::DialogAction action) {
    auto* screen = dynamic_cast<SettingsScreen*>(find(kSettingsName));
    if (screen == nullptr) {
        std::ignore = take_settings_action(action);
        return;
    }
    take_answer(*screen, screen->take_action(action), 0);
}

void OaLayer::tell_game_rows(
    const settings::EngineSettings& before,
    const settings::EngineSettings& chosen,
    SettingsStep step
) const {
    if (game_.apply_game_rows != nullptr)
        game_.apply_game_rows(game_.context, before, chosen, step);
}

void OaLayer::tell_mod_options(const settings::ModOptions& options, SettingsStep step) const {
    if (game_.apply_mod_options != nullptr)
        game_.apply_mod_options(game_.context, options, step);
}

settings::Locks
OaLayer::settings_locks(settings::GameState engine, bool match_loaded, const SettingsFacts& facts) {
    engine.in_game = match_loaded;
    engine.shared_game = facts.shared_match;
    engine.replay = facts.replay;
    auto locks = settings::settings_locks(engine);
    locks.enhanced_mode = facts.enhanced_mode_lock;
    locks.card_draws_effects = facts.card_draws_effects;
    return locks;
}

settings::Dialog& OaLayer::make_settings_dialog(settings::DialogKind kind) {
    const settings::EngineSettings taken = settings_taken_live();
    if (kind == settings::DialogKind::mod_options) {
        ModOptionsFacts facts;
        if (engine_.mod_options != nullptr)
            engine_.mod_options(engine_.context, facts);
        settings::EngineSettings current = taken;
        current.mod_options = facts.current;
        settings::EngineSettings defaults = current;
        defaults.mod_options = facts.defaults;
        auto& dialog = settings_dialog_.emplace();
        settings::open_mod_options_dialog(dialog, current, defaults, facts.locks, facts.version);
        return dialog;
    }
    tell_game_rows(taken, taken, SettingsStep::opened);
    SettingsOpening opening;
    if (engine_.settings_opening != nullptr)
        engine_.settings_opening(engine_.context, opening);
    SettingsFacts facts;
    if (game_.settings_facts != nullptr)
        game_.settings_facts(game_.context, facts);
    const bool on_main_menu = place() == GamePlace::main_menu;
    settings::EngineSettings current = taken;
    // The slider shows the count the game's setup has. Zero means the setup
    // is not loaded yet, so the dialog keeps the settings' own count and OK
    // writes nothing until the player moves the slider.
    if (facts.skirmish_players > 0)
        current.skirmish_players = facts.skirmish_players;
    auto& dialog = settings_dialog_.emplace();
    settings::open_dialog(
        dialog,
        current,
        opening.defaults,
        settings_locks(opening.state, game_says(game_.match_loaded), facts),
        opening.version,
        opening.page,
        opening.acceleration,
        facts.highest_unit_limit,
        facts.profile_hacks,
        opening.system_language,
        opening.touch,
        // The Game files section is the main menu's: where the platform
        // brings game files in, Manage… runs over the menu, never over a match.
        on_main_menu && opening.game_files,
        opening.controller
    );
    if (facts.match_enhanced_mode)
        dialog.match_enhanced_mode = facts.match_enhanced_mode;
    dialog.game_controls = facts.game_controls;
    dialog.left_out = facts.left_out;
    settings::list_hacks(dialog, facts.hacks_game, facts.profile_hacks);
    if (!facts.offered_renderers.empty())
        dialog.offered_renderers = std::move(facts.offered_renderers);
    if (engine_.fill_settings != nullptr)
        engine_.fill_settings(engine_.context, dialog);
    // On the main menu the dialog links to the Library, which opens over it.
    // No game's dialog does during a match.
    dialog.library_link = on_main_menu;
    // Developer Mode opens as it was left: its open areas and hacks and its filter.
    if (opening.developer) {
        dialog.developer.areas_open = opening.developer->areas_open;
        dialog.developer.hacks_open = opening.developer->hacks_open;
        dialog.developer.active_only = opening.developer->active_only;
    }
    // Registered pages join the engine's dialog after it is open, so open
    // does not wipe them. A mod's options never lists them. The rows stay
    // the registry's caller.
    std::vector<settings::RegisteredPage> pages = registered_pages(settings_pages_);
    if (game_.registered_pages != nullptr) {
        const auto own = game_.registered_pages(game_.context);
        pages.insert(pages.end(), own.begin(), own.end());
    }
    settings::set_registered_pages(dialog, pages, preferences());
    dialog.mod_limits = facts.mod_limits;
    if (engine_.finish_filling_settings != nullptr)
        engine_.finish_filling_settings(engine_.context, dialog);
    return dialog;
}

void OaLayer::open_settings_in_match(settings::DialogKind kind) {
    if (!in_match() || !game_says(game_.match_loaded) || game_says(game_.match_finished) ||
        settings_dialog() != nullptr || shared_fonts() == nullptr)
        return;
    if (kind == settings::DialogKind::mod_options && !engine_says(engine_.mod_options_offered))
        return;
    if (!game_says(game_.game_menu_shown) && !game_says(game_.pause))
        return;
    // The dialog is drawn and fed as the layer's settings screen. A settings
    // screen whose dialog closed outside its events goes first.
    if (find(kSettingsName) != nullptr) {
        close_above(kSettingsName);
        close_top();
    }
    make_settings_dialog(kind);
    push_settings(true);
}

void OaLayer::drop_settings_dialog() {
    if (!settings_dialog_)
        return;
    if (settings_dialog_->kind == settings::DialogKind::engine &&
        engine_.note_settings_left != nullptr)
        engine_.note_settings_left(
            engine_.context, settings_dialog_->page, settings_dialog_->developer
        );
    settings_dialog_.reset();
}

void OaLayer::change_settings(settings::Dialog& dialog) {
    if (dialog.kind == settings::DialogKind::mod_options) {
        tell_mod_options(dialog.chosen.mod_options, SettingsStep::changed);
        return;
    }
    if (engine_.take_renderer_retry != nullptr)
        engine_.take_renderer_retry(engine_.context, dialog);
    // Reset window positions: every moved window goes back at once, the open
    // dialog among them, and Cancel does not undo it.
    if (std::exchange(dialog.window_reset_asked, false)) {
        std::ignore = reset_window_places();
        dialog.window_places_reset = true;
    }
    if (engine_.apply_changed_settings != nullptr)
        engine_.apply_changed_settings(engine_.context, dialog);
    // An Interface size applies as it is chosen: the open dialog and every
    // OA screen are laid out at it.
    lay_out_for_size();
    if (engine_.apply_access_choices != nullptr)
        engine_.apply_access_choices(engine_.context, dialog.chosen);
}

void OaLayer::accept_settings(settings::Dialog& dialog) {
    if (dialog.kind == settings::DialogKind::mod_options) {
        tell_mod_options(dialog.chosen.mod_options, SettingsStep::kept);
        drop_settings_dialog();
        return;
    }
    tell_game_rows(dialog.opened, dialog.chosen, SettingsStep::closing);
    if (engine_.take_renderer_retry != nullptr)
        engine_.take_renderer_retry(engine_.context, dialog);
    const bool window_size_moved = dialog.chosen.window_size != dialog.opened.window_size;
    const settings::WindowSize window_size = dialog.chosen.window_size;
    const KeptSettings kept = engine_.keep_settings != nullptr
                                  ? engine_.keep_settings(engine_.context, dialog)
                                  : KeptSettings{};
    drop_settings_dialog();
    if (kept.screen_size && engine_.apply_screen_size != nullptr)
        engine_.apply_screen_size(engine_.context, *kept.screen_size);
    // Window size takes effect at OK, as Interface size does: every OA
    // screen is laid out at the class it chooses.
    if (window_size_moved)
        set_window_size(placement_window_size(window_size));
    if (kept.failure) {
        // A mod that was not stored would not be the one the restart plays:
        // the game stays as it is and says so.
        if (engine_.report_failed_save != nullptr)
            engine_.report_failed_save(engine_.context, *kept.failure);
        return;
    }
    for (const settings::RegisteredWrite& write : kept.registered)
        if (write.applied != nullptr)
            write.applied(write.state, write.key.c_str(), write.value.c_str());
}

void OaLayer::cancel_settings(settings::Dialog& dialog) {
    if (dialog.kind == settings::DialogKind::mod_options) {
        tell_mod_options(dialog.opened.mod_options, SettingsStep::put_back);
        drop_settings_dialog();
        return;
    }
    tell_game_rows(dialog.opened, dialog.chosen, SettingsStep::closing);
    if (engine_.put_back_settings != nullptr)
        engine_.put_back_settings(engine_.context, dialog);
    tell_game_rows(dialog.opened, dialog.chosen, SettingsStep::put_back);
    drop_settings_dialog();
}

void OaLayer::open_player_folder(settings::Dialog& dialog) const {
    // Your files. The dialog stays open.
    std::filesystem::path folder;
    if (game_.player_folder != nullptr)
        folder = game_.player_folder(game_.context, dialog.folder_to_open);
    FolderOpening opening;
    if (!folder.empty() && engine_.open_folder != nullptr)
        opening = engine_.open_folder(engine_.context, folder);
    std::ignore = settings::set_folder_notice(dialog, opening.opened ? "" : opening.reason);
}

bool OaLayer::take_settings_action(settings::DialogAction action) {
    settings::Dialog* dialog = settings_dialog();
    if (dialog == nullptr)
        return false;
    switch (action) {
    case settings::DialogAction::none:
    case settings::DialogAction::redraw:
        return false;
    case settings::DialogAction::open_folder:
        open_player_folder(*dialog);
        return false;
    case settings::DialogAction::changed:
        change_settings(*dialog);
        return false;
    case settings::DialogAction::accepted:
    case settings::DialogAction::cancelled:
        if (engine_.end_settings_work != nullptr)
            engine_.end_settings_work(engine_.context);
        if (action == settings::DialogAction::accepted)
            accept_settings(*dialog);
        else
            cancel_settings(*dialog);
        return true;
    case settings::DialogAction::show_gallery:
        // The gallery covers the window over the dialog, which stays open
        // under it; Escape and its CLOSE come back to Developer.
        open_gallery();
        return false;
    case settings::DialogAction::arrange_overlays:
        // The picture of the match covers the window over the dialog, which
        // stays open under it; Done and Cancel come back to Accessibility.
        std::ignore = open_arrange_overlays();
        return false;
    case settings::DialogAction::open_library:
        // More languages: the Library opens over the dialog, which
        // stays open under it; where the Library is under the dialog
        // already, the dialog closes back to it.
        open_library(library_tab_of(dialog->library_tab));
        return false;
    default:
        // Every other button's work is the engine's. The dialog stays open.
        if (engine_.take_settings_request != nullptr)
            engine_.take_settings_request(engine_.context, *dialog, action);
        return false;
    }
}

// ---------------------------------------------------------------------------------------------
// A work dialog as a screen of the layer

WorkScreen::WorkScreen(
    OaLayer& layer, GameScreen shown_over, std::string title, std::string line, Host answers
)
    : layer_(layer), over_(shown_over), host_(std::move(answers)),
      began_ms_(oa::platform::tick_ms()) {
    dialog_.title = std::move(title);
    dialog_.line = std::move(line);
}

LayerPlacement WorkScreen::placement(const LayerView& view) const {
    if (view.match || layer_.screen_fonts() == nullptr || view.game_screen != over_)
        return {};
    kit::WorkDialog sized = dialog_;
    sized.size_class = front_class(view);
    return centred_box(view, kit::place_work_dialog(sized, layer_.screen_fonts()).height);
}

void WorkScreen::lay_out(const LayerView& view) {
    const kit::SizeClass size_class = front_class(view);
    if (dialog_.size_class == size_class)
        return;
    dialog_.size_class = size_class;
    ++revision_;
}

void WorkScreen::draw(const kit::Canvas& canvas) const {
    if (!kit::can_draw(canvas) || canvas.fonts == nullptr)
        return;
    kit::draw_work_dialog(canvas, dialog_);
}

kit::DisplayList WorkScreen::display_list() const {
    return kit::work_dialog_list(dialog_, layer_.screen_fonts());
}

LayerAnswer WorkScreen::tick() {
    if (host_.tick && host_.tick())
        return LayerAnswer::close;
    const uint32_t turn = kit::refresh_eighth(oa::platform::tick_ms() - began_ms_);
    if (turn == dialog_.turn)
        return LayerAnswer::none;
    dialog_.turn = turn;
    ++revision_;
    return LayerAnswer::redraw;
}

// ---------------------------------------------------------------------------------------------
// A notice as a screen of the layer

NoticeScreen::NoticeScreen(OaLayer& layer, GameScreen shown_over, kit::Notice told, Host answers)
    : layer_(layer), over_(shown_over), notice_(std::move(told)), host_(std::move(answers)) {
    // The first button is focused. The ring waits for a key, unless the
    // preference asks for it.
    if (!notice_.open_caption.empty())
        notice_.marked = kit::notice_open;
    notice_.focus_shown = layer_.always_show_focus();
}

int32_t NoticeScreen::shown_height() const {
    return settings::notice_height(notice_, layer_.screen_fonts());
}

LayerPlacement NoticeScreen::placement(const LayerView& view) const {
    if (layer_.screen_fonts() == nullptr)
        return {};
    if (view.match ? !over_match_ : (!any_menu_ && view.game_screen != over_))
        return {};
    // As tall as its text makes it at the view's class.
    kit::Notice sized = notice_;
    sized.size_class = front_class(view);
    return centred_box(view, settings::notice_height(sized, layer_.screen_fonts()));
}

void NoticeScreen::lay_out(const LayerView& view) {
    const kit::SizeClass size_class = front_class(view);
    if (notice_.size_class == size_class)
        return;
    notice_.size_class = size_class;
    ++revision_;
}

void NoticeScreen::draw(const kit::Canvas& canvas) const {
    if (!kit::can_draw(canvas) || canvas.fonts == nullptr)
        return;
    settings::draw_notice(canvas, notice_);
}

LayerAnswer
NoticeScreen::pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) {
    const auto before = pointed_look(notice_);
    const int32_t tall = shown_height();
    auto action = kit::NoticeAction::none;
    switch (kind) {
    case ScreenInputKind::pointer_move:
        action = kit::notice_pointer_move(notice_, at, tall);
        break;
    case ScreenInputKind::pointer_down:
        // A finger's press takes the nearer button within reach.
        if (button == SDL_BUTTON_LEFT)
            action = finger_reach > 0 ? kit::notice_finger_down(notice_, at, tall, finger_reach)
                                      : kit::notice_pointer_down(notice_, at, tall);
        break;
    case ScreenInputKind::pointer_up:
        if (button == SDL_BUTTON_LEFT)
            action = kit::notice_pointer_up(notice_, at, tall);
        break;
    default:
        break;
    }
    const LayerAnswer answer = take(action);
    return with_moved_look(answer, pointed_look(notice_) != before, revision_);
}

LayerAnswer NoticeScreen::key(kit::Key pressed, uint32_t /*sdl_key*/) {
    const auto before = pointed_look(notice_);
    const LayerAnswer answer = take(kit::notice_model_key(notice_, pressed));
    return with_moved_look(answer, pointed_look(notice_) != before, revision_);
}

kit::DisplayList NoticeScreen::display_list() const {
    return kit::notice_list(notice_, layer_.screen_fonts(), oa::data::languages::interface_text);
}

kit::Interaction NoticeScreen::interaction() const {
    kit::Interaction shown{};
    shown.hovered = notice_.hovered;
    shown.pressed = notice_.pressed;
    shown.focused = notice_.marked;
    shown.focus_shown = notice_.focus_shown;
    shown.pointer_hid_ring = notice_.pointer_hid_ring;
    shown.finger_shift = {notice_.finger_shift_x, notice_.finger_shift_y};
    return shown;
}

LayerAnswer NoticeScreen::tick() {
    return host_.tick && host_.tick() ? LayerAnswer::close : LayerAnswer::none;
}

LayerAnswer NoticeScreen::take(kit::NoticeAction action) {
    switch (action) {
    case kit::NoticeAction::open_folder:
        // The notice stays, saying why the folder could not be shown.
        notice_.failure = host_.open ? host_.open() : std::string();
        ++revision_;
        return LayerAnswer::redraw;
    case kit::NoticeAction::closed:
        if (host_.ok)
            host_.ok();
        ++revision_;
        return LayerAnswer::close;
    case kit::NoticeAction::redraw:
        ++revision_;
        return LayerAnswer::redraw;
    case kit::NoticeAction::none:
        break;
    }
    return LayerAnswer::none;
}

// ---------------------------------------------------------------------------------------------
// A question as a screen of the layer

QuestionScreen::QuestionScreen(
    OaLayer& layer, GameScreen shown_over, kit::Question asked, Host answers
)
    : layer_(layer), over_(shown_over), question_(std::move(asked)), host_(std::move(answers)) {
    size_class_ = question_.size_class;
    changed();
}

const kit::Fonts* QuestionScreen::drawing_fonts() const {
    return menu_scale_ ? layer_.screen_fonts(question_.size_class) : nullptr;
}

const kit::Fonts* QuestionScreen::fonts() const {
    const kit::Fonts* own = drawing_fonts();
    return own != nullptr ? own : layer_.screen_fonts();
}

LayerView QuestionScreen::own_view(const LayerView& view) const {
    LayerView seen = view;
    if (menu_scale_) {
        seen.frame = view.menu_frame;
        seen.scale_percent = view.menu_frame.scale_percent;
        seen.scale = std::max(seen.scale_percent / 100, int32_t{1});
    }
    return seen;
}

int32_t QuestionScreen::shown_height() const {
    return settings::prompt_height(question_, fonts());
}

LayerPlacement QuestionScreen::placement(const LayerView& given) const {
    const LayerView view = own_view(given);
    if (layer_.screen_fonts() == nullptr)
        return {};
    if (view.match ? !over_match_ : (!any_menu_ && view.game_screen != over_))
        return {};
    // As wide as its words and as tall as its text, at the view's class.
    kit::Question sized = question_;
    sized.size_class = front_class(view);
    const kit::Fonts* fonts =
        menu_scale_ ? layer_.screen_fonts(sized.size_class) : layer_.screen_fonts();
    const kit::PlacedQuestion placed = kit::place_question(sized, fonts);
    return centred_box(view, placed.width, placed.height);
}

void QuestionScreen::lay_out(const LayerView& view) {
    size_class_ = front_class(own_view(view));
    if (question_.size_class == size_class_)
        return;
    question_.size_class = size_class_;
    ++revision_;
}

void QuestionScreen::draw(const kit::Canvas& canvas) const {
    if (!kit::can_draw(canvas) || canvas.fonts == nullptr)
        return;
    settings::draw_prompt(canvas, question_);
}

LayerAnswer
QuestionScreen::pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) {
    const auto before = pointed_look(question_);
    const int32_t tall = shown_height();
    // The buttons are tested where the fonts the question is drawn in place them.
    const kit::Fonts* drawn = fonts();
    kit::QuestionAnswer outcome{};
    switch (kind) {
    case ScreenInputKind::pointer_move:
        outcome = kit::question_pointer_move(question_, at, tall, drawn);
        break;
    case ScreenInputKind::pointer_down:
        // A finger's press takes the nearest button within reach.
        if (button == SDL_BUTTON_LEFT)
            outcome = finger_reach > 0
                          ? kit::question_finger_down(question_, at, tall, finger_reach, drawn)
                          : kit::question_pointer_down(question_, at, tall, drawn);
        break;
    case ScreenInputKind::pointer_up:
        if (button == SDL_BUTTON_LEFT)
            outcome = kit::question_pointer_up(question_, at, tall, drawn);
        break;
    default:
        break;
    }
    const LayerAnswer answer = take(outcome, 0);
    return with_moved_look(answer, pointed_look(question_) != before, revision_);
}

LayerAnswer QuestionScreen::key(kit::Key pressed, uint32_t sdl_key) {
    const auto before = pointed_look(question_);
    const kit::QuestionAnswer outcome = kit::question_model_key(question_, pressed);
    // Enter may leave the same question open, for example during a download.
    question_.focus_shown = true;
    const LayerAnswer answer = take(outcome, sdl_key);
    return with_moved_look(answer, pointed_look(question_) != before, revision_);
}

LayerAnswer QuestionScreen::pad_action(pad_controls::Action action) {
    if (action != pad_controls::Action::back)
        return LayerAnswer::pass;
    return take(kit::question_key(question_, kit::Key::escape), 0);
}

kit::DisplayList QuestionScreen::display_list() const {
    return kit::question_list(question_, fonts());
}

kit::Interaction QuestionScreen::interaction() const {
    kit::Interaction shown{};
    shown.hovered = question_.hovered;
    shown.pressed = question_.pressed;
    shown.focused = question_.marked;
    shown.focus_shown = question_.focus_shown;
    shown.pointer_hid_ring = question_.pointer_hid_ring;
    shown.finger_shift = {question_.finger_shift_x, question_.finger_shift_y};
    return shown;
}

LayerAnswer QuestionScreen::tick() {
    return host_.tick && host_.tick() ? LayerAnswer::close : LayerAnswer::none;
}

void QuestionScreen::close(bool /*by_key*/) {
    if (host_.closed)
        host_.closed(*this);
}

LayerAnswer QuestionScreen::take(kit::QuestionAnswer outcome, uint32_t sdl_key) {
    switch (outcome.action) {
    case kit::QuestionAction::answered: {
        // The key that answered does nothing more until it is released,
        // whether the question closes or stays with what its host shows next.
        if (sdl_key != 0)
            layer_.latch_key(sdl_key);
        ++revision_;
        const auto played = layer_.sounds_played();
        const bool cancel =
            question_.buttons.size() > 1 && outcome.button == question_.cancel_button;
        const bool primary = outcome.button == question_.primary_button;
        const bool last = !host_.answer || host_.answer(outcome.button);
        if (layer_.sounds_played() == played)
            layer_.play_sound(
                cancel            ? LayerSound::cancel
                : primary && last ? LayerSound::accept
                                  : LayerSound::press
            );
        return last ? LayerAnswer::close : LayerAnswer::redraw;
    }
    case kit::QuestionAction::redraw:
        ++revision_;
        return LayerAnswer::redraw;
    case kit::QuestionAction::none:
        break;
    }
    return LayerAnswer::none;
}

// ---------------------------------------------------------------------------------------------
// The UI kit gallery as a screen of the layer

GalleryScreen::GalleryScreen(OaLayer& layer, bool in_match) noexcept
    : layer_(layer), in_match_(in_match) {
}

kit::Frame GalleryScreen::frame_for(const LayerView& view) const {
    kit::Frame given{};
    if (view.match != in_match_ || layer_.screen_fonts() == nullptr)
        return given;
    if (view.match) {
        if (view.match_layout == nullptr)
            return given;
        given = OaLayer::match_gallery(*view.match_layout, view.interface_percent);
    } else {
        // The view's room at its scale, and the class of its points.
        given = view.frame;
        given.scale_percent = view.scale_percent;
    }
    given.area.x = 0;
    given.area.y = 0;
    return given;
}

LayerPlacement GalleryScreen::placement(const LayerView& view) const {
    const kit::Frame given = frame_for(view);
    if (given.area.width <= 0 || given.area.height <= 0)
        return {};
    if (!view.match)
        return centred_placement(view, given.area.width, given.area.height);
    // The match's canvas at the gallery's own scale, centred in its safe area.
    const auto safe = OaLayer::match_safe_area(*view.match_layout);
    const kit::Rect drawn = kit::to_canvas(given.area, given.scale_percent);
    return {
        {safe.x + (safe.width - drawn.width) / 2,
         safe.y + (safe.height - drawn.height) / 2,
         drawn.width,
         drawn.height},
        given.area.width,
        given.area.height,
        given.scale_percent
    };
}

void GalleryScreen::lay_out(const LayerView& view) {
    const kit::Frame given = frame_for(view);
    const kit::Fonts* fonts = layer_.screen_fonts();
    if (fonts == nullptr || given.area.width <= 0 || given.area.height <= 0)
        return;
    if (given.area.width == frame_.area.width && given.area.height == frame_.area.height &&
        given.size_class == frame_.size_class && given.scale_percent == frame_.scale_percent)
        return;
    frame_ = given;
    layout_ = kit::gallery_layout(model_, frame_, *fonts);
    ++revision_;
}

void GalleryScreen::draw(const kit::Canvas& canvas) const {
    if (!kit::can_draw(canvas) || canvas.fonts == nullptr)
        return;
    kit::draw_gallery(canvas, layout_);
}

LayerAnswer
GalleryScreen::pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) {
    kit::GalleryEvent event;
    event.at = at;
    event.reach = finger_reach;
    switch (kind) {
    case ScreenInputKind::pointer_move:
        event.kind = kit::GalleryEventKind::pointer_move;
        break;
    case ScreenInputKind::pointer_down:
        if (button != SDL_BUTTON_LEFT)
            return LayerAnswer::none;
        event.kind = kit::GalleryEventKind::pointer_down;
        break;
    case ScreenInputKind::pointer_up:
        if (button != SDL_BUTTON_LEFT)
            return LayerAnswer::none;
        event.kind = kit::GalleryEventKind::pointer_up;
        break;
    default:
        return LayerAnswer::none;
    }
    return take(event);
}

LayerAnswer GalleryScreen::key(kit::Key pressed, uint32_t /*sdl_key*/) {
    if (pressed == kit::Key::info)
        return LayerAnswer::none;
    kit::GalleryEvent event;
    event.kind = kit::GalleryEventKind::key;
    event.key = pressed;
    return take(event);
}

LayerAnswer GalleryScreen::wheel(kit::Point at, float notches) {
    kit::GalleryEvent event;
    event.kind = kit::GalleryEventKind::wheel;
    event.at = at;
    event.notches = notches;
    return take(event);
}

LayerAnswer GalleryScreen::text(std::string_view utf8) {
    kit::GalleryEvent event;
    event.kind = kit::GalleryEventKind::text;
    event.text = utf8;
    return take(event);
}

std::optional<kit::Rect> GalleryScreen::text_field() const {
    return kit::gallery_text_field(model_, layout_);
}

LayerAnswer GalleryScreen::tick() {
    // The gallery shows over the settings dialog, and leaves with it.
    return layer_.find("settings") == nullptr ? LayerAnswer::close : LayerAnswer::none;
}

LayerAnswer GalleryScreen::take(const kit::GalleryEvent& event) {
    const kit::Fonts* fonts = layer_.screen_fonts();
    if (fonts == nullptr || frame_.area.width <= 0 || frame_.area.height <= 0)
        return LayerAnswer::none;
    switch (kit::gallery_act(model_, frame_, *fonts, event)) {
    case kit::GalleryResult::close:
        layer_.play_sound(LayerSound::cancel);
        return LayerAnswer::close;
    case kit::GalleryResult::redraw:
        layout_ = kit::gallery_layout(model_, frame_, *fonts);
        ++revision_;
        return LayerAnswer::redraw;
    case kit::GalleryResult::none:
        break;
    }
    return LayerAnswer::none;
}

// ---------------------------------------------------------------------------------------------
// The layer

uint64_t LayerScreen::next_identity() noexcept {
    static std::atomic<uint64_t> made{0};
    return made.fetch_add(1, std::memory_order_relaxed) + 1;
}

kit::Point layer_point(const LayerPlacement& placement, float x, float y) noexcept {
    const auto& shown = placement.shown;
    // Drawn at a scale as large as its place: the window pixels over the
    // scale, as the drawing's own edges are lround(point * scale).
    if (placement.scale_percent > 0) {
        const auto map = [&placement](float offset) {
            return static_cast<int32_t>(std::floor(
                static_cast<double>(offset) * 100.0 / static_cast<double>(placement.scale_percent)
            ));
        };
        return {map(x - static_cast<float>(shown.x)), map(y - static_cast<float>(shown.y))};
    }
    const auto map = [](float offset, int32_t length, int32_t points) {
        if (length <= 0)
            return 0;
        return static_cast<int32_t>(
            std::floor(static_cast<double>(offset) * static_cast<double>(points) / length)
        );
    };
    return {
        map(x - static_cast<float>(shown.x), shown.width, placement.points_width),
        map(y - static_cast<float>(shown.y), shown.height, placement.points_height)
    };
}

LayerPlacement
centred_placement(const LayerView& view, int32_t width_points, int32_t height_points) noexcept {
    const int32_t percent = std::max(view.scale_percent, int32_t{100});
    const kit::Rect drawn = kit::to_canvas({0, 0, width_points, height_points}, percent);
    return {
        {view.room.x + floor_div(view.room.width - drawn.width, 2),
         view.room.y + floor_div(view.room.height - drawn.height, 2),
         drawn.width,
         drawn.height},
        width_points,
        height_points,
        percent
    };
}

artless::Surface layer_drawing(
    int32_t points_width,
    int32_t points_height,
    int32_t scale_percent,
    const kit::Fonts* fonts,
    text_font::FontStack* modern_fonts,
    const artless::RgbaPicture& icon,
    const kit::Tones& tones,
    const std::function<void(const kit::Canvas&)>& draw,
    uint8_t ground
) {
    const int32_t percent = std::max(scale_percent, int32_t{100});
    const kit::Rect size =
        kit::to_canvas({0, 0, std::max(points_width, 0), std::max(points_height, 0)}, percent);
    artless::Surface drawn;
    drawn.width = static_cast<uint32_t>(size.width);
    drawn.height = static_cast<uint32_t>(size.height);
    drawn.rgb.assign(static_cast<std::size_t>(drawn.width) * drawn.height * 3U, ground);
    if (drawn.rgb.empty())
        return drawn;
    // A picture is a paint of its own for the text-fit check: its text is
    // compared with the rest of it, not with another screen's picture nor
    // with this screen drawn before, which a clear drawing does twice and a
    // match does every frame.
    kit::text_fit_begin_paint();
    kit::Canvas canvas{};
    canvas.fonts = fonts;
    canvas.icon = icon;
    canvas.tones = &tones;
    if (percent % 100 == 0) {
        // At the scale itself on the crisp form: never drawn at 1x and enlarged.
        canvas.surface = &drawn;
        canvas.placement = {0, 0, percent / 100};
        draw(canvas);
        return drawn;
    }
    // A fractional scale is laid out and drawn at itself on the smooth form,
    // its every pixel starting opaque at the ground as the crisp form's do.
    paint::Canvas pixels = paint::make_canvas(size.width, size.height);
    for (std::size_t at = 0; at < pixels.rgba.size(); at += 4) {
        pixels.rgba[at] = ground;
        pixels.rgba[at + 1U] = ground;
        pixels.rgba[at + 2U] = ground;
        pixels.rgba[at + 3U] = 255U;
    }
    paint::Painter painter(pixels);
    canvas.smooth.painter = &painter;
    canvas.smooth.fonts = modern_fonts;
    canvas.smooth.scale_percent = percent;
    draw(canvas);
    for (std::size_t pixel = 0; pixel < drawn.rgb.size() / 3U; ++pixel) {
        drawn.rgb[pixel * 3U] = pixels.rgba[pixel * 4U];
        drawn.rgb[pixel * 3U + 1U] = pixels.rgba[pixel * 4U + 1U];
        drawn.rgb[pixel * 3U + 2U] = pixels.rgba[pixel * 4U + 2U];
    }
    return drawn;
}

void round_layer_corners(
    LayerDrawing& drawing, int32_t radius_points, int32_t scale_percent, const kit::Tones& tones
) {
    artless::Surface& picture = drawing.picture;
    const auto width = static_cast<int32_t>(picture.width);
    const auto height = static_cast<int32_t>(picture.height);
    if (radius_points <= 0 || width <= 0 || height <= 0)
        return;
    const int32_t percent = scale_percent > 0 ? scale_percent : 100;
    // The radius and the edge's thickness at the canvas's own pixels, as the
    // kit's rounded shapes take them.
    const int32_t radius = std::min(
        kit::to_canvas({0, 0, radius_points, 0}, percent).width, std::min(width, height) / 2
    );
    const int32_t edge = std::max(
        int32_t{1}, static_cast<int32_t>(std::lround(static_cast<double>(percent) / 100.0))
    );
    if (radius <= 0)
        return;
    // Stepped at every scale: a pixel is the window's or clear, so what lies
    // behind shows through whole pixels and no blend of the window's own
    // rounds them differently.
    const std::vector<uint8_t> shape = kit::corner_coverage(radius, 0, true);
    const std::vector<uint8_t> ring = kit::corner_coverage(radius, edge, true);
    if (shape.empty() || ring.size() != shape.size())
        return;
    const std::size_t pixels = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    if (drawing.opacity.size() != pixels)
        drawing.opacity.assign(pixels, 255U);
    const paint::Rgba light = kit::colour::edge_light.in(tones);
    const paint::Rgba dark = kit::colour::edge_dark.in(tones);

    // Each corner: whether its column and row count from the right and the
    // bottom, and the colour where it meets the top or bottom edge and where
    // it meets the left or right one.
    struct Corner {
        bool right{};       ///< the corner's columns count from the right
        bool bottom{};      ///< its rows count from the bottom
        paint::Rgba across; ///< the edge along the top or bottom
        paint::Rgba down;   ///< the edge along the left or right
    };

    const std::array<Corner, 4> corners{{
        {false, false, light, light},
        {true, false, light, dark},
        {false, true, dark, light},
        {true, true, dark, dark},
    }};
    for (const Corner& corner : corners) {
        for (int32_t from_edge_down = 0; from_edge_down < radius; ++from_edge_down) {
            for (int32_t from_edge_across = 0; from_edge_across < radius; ++from_edge_across) {
                const std::size_t sample =
                    static_cast<std::size_t>(from_edge_down) * static_cast<std::size_t>(radius) +
                    static_cast<std::size_t>(from_edge_across);
                const int32_t column =
                    corner.right ? width - 1 - from_edge_across : from_edge_across;
                const int32_t row = corner.bottom ? height - 1 - from_edge_down : from_edge_down;
                const std::size_t at =
                    static_cast<std::size_t>(row) * static_cast<std::size_t>(width) +
                    static_cast<std::size_t>(column);
                uint8_t* colour = picture.rgb.data() + at * 3U;
                if (shape[sample] == 0) {
                    drawing.opacity[at] = 0;
                    colour[0] = 0;
                    colour[1] = 0;
                    colour[2] = 0;
                    continue;
                }
                if (ring[sample] == 0)
                    continue;
                // Nearer the top or bottom edge than the side, that edge's
                // colour, and nearer the side the side's; on the diagonal the
                // dark edge but at the top left, as the dark edges run the
                // whole width and height.
                const paint::Rgba& ink =
                    from_edge_down < from_edge_across ? corner.across : corner.down;
                const paint::Rgba& shown =
                    from_edge_down == from_edge_across && (corner.right || corner.bottom) ? dark
                                                                                          : ink;
                colour[0] = shown.r;
                colour[1] = shown.g;
                colour[2] = shown.b;
            }
        }
    }
}

LayerDrawing clear_drawing(
    int32_t points_width,
    int32_t points_height,
    int32_t scale_percent,
    const kit::Fonts* fonts,
    text_font::FontStack* modern_fonts,
    const artless::RgbaPicture& icon,
    const kit::Tones& tones,
    const std::function<void(const kit::Canvas&)>& draw
) {
    LayerDrawing drawing;
    drawing.picture = layer_drawing(
        points_width, points_height, scale_percent, fonts, modern_fonts, icon, tones, draw
    );
    artless::Surface& drawn = drawing.picture;
    if (drawn.rgb.empty())
        return drawing;
    // A surface cleared to clear: what is drawn over white tells how much of
    // what lies under each pixel it leaves showing.
    const artless::Surface over_white = layer_drawing(
        points_width, points_height, scale_percent, fonts, modern_fonts, icon, tones, draw, 255U
    );
    const std::size_t pixels = static_cast<std::size_t>(drawn.width) * drawn.height;
    drawing.opacity.assign(pixels, 0);
    for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
        uint8_t* colour = drawn.rgb.data() + pixel * 3U;
        const uint8_t* white = over_white.rgb.data() + pixel * 3U;
        int32_t through = 0;
        for (std::size_t channel = 0; channel < 3U; ++channel)
            through = std::max(through, int32_t{white[channel]} - int32_t{colour[channel]});
        const auto opacity = static_cast<uint32_t>(255 - std::clamp(through, 0, 255));
        drawing.opacity[pixel] = static_cast<uint8_t>(opacity);
        // Straight colours: the colour over black is the colour times its
        // opacity; a clear pixel keeps none.
        for (std::size_t channel = 0; channel < 3U; ++channel)
            colour[channel] =
                opacity == 0 ? uint8_t{0}
                             : static_cast<uint8_t>(
                                   std::min(255U, (colour[channel] * 255U + opacity / 2U) / opacity)
                               );
    }
    return drawing;
}

WindowPosition window_position(const LayerView& view, float x, float y) noexcept {
    if (view.match || view.picture_size.x <= 0 || view.picture_size.y <= 0)
        return {static_cast<double>(x), static_cast<double>(y)};
    // The picture's pixels as the window draws them; a pixel's edge mapped
    // back from the picture lands on it to the nearest 64th.
    const auto along = [](float at, int32_t start, int32_t shown, int32_t size) {
        const double exact = static_cast<double>(start) + static_cast<double>(at) *
                                                              static_cast<double>(shown) /
                                                              static_cast<double>(size);
        return std::round(exact * 64.0) / 64.0;
    };
    return {
        along(x, view.picture.x, view.picture.width, view.picture_size.x),
        along(y, view.picture.y, view.picture.height, view.picture_size.y)
    };
}

bool layer_paste(uint32_t sdl_key, uint16_t modifiers) noexcept {
    if (sdl_key != SDLK_V)
        return false;
#ifdef SDL_PLATFORM_MACOS
    if ((modifiers & SDL_KMOD_GUI) != 0)
        return true;
#endif
    return (modifiers & SDL_KMOD_CTRL) != 0;
}

std::optional<kit::Key> focus_key(pad_controls::Action action) noexcept {
    using pad_controls::FocusStep;
    switch (pad_controls::focus_step(action)) {
    case FocusStep::up:
        return kit::Key::up;
    case FocusStep::down:
        return kit::Key::down;
    case FocusStep::left:
        return kit::Key::left;
    case FocusStep::right:
        return kit::Key::right;
    case FocusStep::previous:
        return kit::Key::back_tab;
    case FocusStep::next:
        return kit::Key::tab;
    case FocusStep::press:
        return kit::Key::enter;
    default:
        return std::nullopt;
    }
}

std::optional<kit::Key> layer_key(uint32_t sdl_key, uint16_t modifiers, bool in_match) noexcept {
    switch (sdl_key) {
    case SDLK_RETURN:
        return kit::Key::enter;
    case SDLK_ESCAPE:
        return kit::Key::escape;
    case SDLK_UP:
        return kit::Key::up;
    case SDLK_DOWN:
        return kit::Key::down;
    case SDLK_LEFT:
        return kit::Key::left;
    case SDLK_RIGHT:
        return kit::Key::right;
    case SDLK_SPACE:
        return kit::Key::space;
    case SDLK_TAB:
        return (modifiers & SDL_KMOD_SHIFT) != 0 ? kit::Key::back_tab : kit::Key::tab;
    case SDLK_PAGEUP:
        return kit::Key::page_up;
    case SDLK_PAGEDOWN:
        return kit::Key::page_down;
    case SDLK_HOME:
        return kit::Key::home;
    case SDLK_END:
        return kit::Key::end;
    case SDLK_Y:
        return kit::Key::yes;
    case SDLK_N:
        return kit::Key::no;
    case SDLK_BACKSPACE:
        return kit::Key::backspace;
    case SDLK_DELETE:
        return kit::Key::delete_forward;
    case SDLK_F1:
        // In a match F1 is the game's unit information.
        if (in_match)
            return std::nullopt;
        return kit::Key::info;
    default:
        return std::nullopt;
    }
}

OaLayer::OaLayer(const GameSurface& game, const EngineServices& engine) noexcept
    : game_(game), engine_(engine) {
    if (engine_.library_host != nullptr)
        static_cast<LibraryHost*>(engine_.library_host)->layer = this;
}

struct OaLayer::RegisteredPrompt {
    uint32_t id{};
    void (*answered)(void* user, uint32_t id, int32_t button){};
    void* user{};
    bool done{};
    QuestionScreen* screen{};
};

OaLayer::~OaLayer() {
    drop_pending_prompts();
    // The kit draws its maker's mark from this layer's copies of the icon.
    if (app_icon_ && kit::open_annihilation_mark().full.pixels.data() == app_icon_->pixels.data())
        kit::set_open_annihilation_mark({});
}

int OaLayer::overlay_event(ScreenContext* context, void* state) {
    if (context == nullptr || context->input == nullptr || state == nullptr)
        return 0;
    return static_cast<OaLayer*>(state)->take_input(*context->input) ? 1 : 0;
}

void OaLayer::overlay_tick(ScreenContext* /*context*/, void* state) {
    if (state == nullptr)
        return;
    static_cast<OaLayer*>(state)->tick();
}

void OaLayer::overlay_draw(ScreenContext* context, void* state) {
    if (context == nullptr || state == nullptr || context->surface == nullptr)
        return;
    auto& layer = *static_cast<OaLayer*>(state);
    // A match draws its layer over its composed frame and its other layers.
    if (layer.in_match())
        return;
    layer.lay_out_screens();
    layer.darken_front_end(*context->surface);
    // With a renderer the screens go into the window over the picture
    // (present); the frame holds them without one, and for a picture of the
    // frame without its cursor.
    if (layer.host_renderer() == nullptr || layer.engine_says(layer.engine_.frame_without_cursor))
        layer.compose_front_end(*context->surface);
}

GamePlace OaLayer::place() const {
    return game_.place != nullptr ? game_.place(game_.context) : GamePlace::front_end;
}

GameScreen OaLayer::game_screen() const {
    return GameScreen(game_.screen != nullptr ? game_.screen(game_.context) : ScreenId{});
}

const layout::MatchLayout* OaLayer::match_layout() const {
    return game_.match_layout != nullptr ? game_.match_layout(game_.context) : nullptr;
}

FrontPictureSize OaLayer::front_picture() const {
    return game_.front_picture_size != nullptr ? game_.front_picture_size(game_.context)
                                               : FrontPictureSize{};
}

FrontButtonPlaces OaLayer::front_button_places() const {
    return game_.front_button_places != nullptr ? game_.front_button_places(game_.context)
                                                : FrontButtonPlaces{};
}

SDL_Renderer* OaLayer::host_renderer() const {
    return engine_.renderer != nullptr ? engine_.renderer(engine_.context) : nullptr;
}

SDL_Window* OaLayer::host_window() const {
    return engine_.window != nullptr ? engine_.window(engine_.context) : nullptr;
}

uint32_t OaLayer::texture_limit() const {
    return engine_.texture_limit != nullptr ? engine_.texture_limit(engine_.context) : 0U;
}

settings::MenuScaling OaLayer::menu_scaling() const {
    return engine_.menu_scaling != nullptr ? engine_.menu_scaling(engine_.context)
                                           : settings::MenuScaling{};
}

OaLayer::Gamma OaLayer::gamma() const {
    Gamma shown;
    const PresentGamma given =
        engine_.gamma != nullptr ? engine_.gamma(engine_.context) : PresentGamma{};
    shown.identity = given.identity;
    for (std::size_t level = 0; level < shown.levels.size(); ++level)
        shown.levels[level] =
            level < given.levels.size() ? given.levels[level] : static_cast<uint8_t>(level);
    return shown;
}

void OaLayer::correct_gamma(uint8_t* rgb, std::size_t pixels, std::size_t stride) const {
    if (engine_.gamma == nullptr || engine_.apply_gamma == nullptr ||
        engine_.gamma(engine_.context).identity)
        return;
    engine_.apply_gamma(engine_.context, rgb, pixels, stride);
}

const settings::EngineSettings& OaLayer::settings_in_effect() const {
    static const settings::EngineSettings defaults{};
    const settings::EngineSettings* current = engine_.settings_in_effect != nullptr
                                                  ? engine_.settings_in_effect(engine_.context)
                                                  : nullptr;
    return current != nullptr ? *current : defaults;
}

const settings::EngineSettings& OaLayer::settings_taken_live() const {
    const settings::EngineSettings* taken = engine_.settings_taken_live != nullptr
                                                ? engine_.settings_taken_live(engine_.context)
                                                : nullptr;
    return taken != nullptr ? *taken : settings_in_effect();
}

std::map<std::string, std::string>& OaLayer::preferences() const {
    if (engine_.preferences != nullptr)
        if (std::map<std::string, std::string>* kept = engine_.preferences(engine_.context))
            return *kept;
    no_preferences_.clear();
    return no_preferences_;
}

std::span<const oa::ui::key_bindings::ActionEvent> OaLayer::action_events() const {
    if (engine_.action_events == nullptr)
        return {};
    return engine_.action_events(engine_.context);
}

pad_controls::Action OaLayer::section_action() const {
    const auto events = action_events();
    if (key_bindings::fired_action(events, "ui.screen-next-tab") != nullptr)
        return pad_controls::Action::focus_next;
    if (key_bindings::fired_action(events, "ui.screen-previous-tab") != nullptr)
        return pad_controls::Action::focus_previous;
    return pad_controls::Action::none;
}

void OaLayer::play_sound(LayerSound sound) const {
    ++sounds_played_;
    if (game_.play_sound == nullptr)
        return;
    game_.play_sound(game_.context, sound);
    if (layer_notes_requested()) {
        const char* action = sound == LayerSound::open     ? "open"
                             : sound == LayerSound::accept ? "accept"
                             : sound == LayerSound::cancel ? "cancel"
                                                           : "press";
        std::cout << "Layer sound " << (top() ? top()->name() : "-") << ' ' << action << '\n';
    }
}

void OaLayer::open_library(oa::ui::library::Tab tab) const {
    if (engine_.open_library != nullptr)
        engine_.open_library(engine_.library_host, tab);
}

const kit::Fonts* OaLayer::shared_fonts() const {
    if (!fonts_ && !fonts_missing_) {
        kit::Fonts loaded;
        own_fonts_ = game_.classic_fonts != nullptr && game_.classic_fonts(game_.context, loaded);
        if (own_fonts_ || game_.classic_fonts == nullptr || game_.classic_fonts_optional)
            fonts_ = std::move(loaded);
        else
            fonts_missing_ = true;
    }
    if (!fonts_)
        return nullptr;
    // The Look in effect: Modern draws every OA screen and overlay in Barlow
    // from the bundled fonts, which follow the language shown; Classic, or
    // bundled fonts that did not open, in the game's own two fonts. A game
    // without fonts of its own has the bundled ones alone.
    const bool bundled = !own_fonts_ || settings_in_effect().look == settings::Look::modern;
    fonts_->modern = bundled ? smooth_fonts() : nullptr;
    if (!own_fonts_ && fonts_->modern == nullptr)
        return nullptr;
    return &*fonts_;
}

artless::RgbaPicture OaLayer::app_icon() const {
    if (!app_icon_ && !app_icon_missing_) {
        WindowIcon decoded;
        std::string error;
        if (decode_window_icon(window_icon_png(), decoded, error))
            app_icon_ = visible_part(decoded);
        if (!app_icon_ || app_icon_->pixels.empty()) {
            app_icon_.reset();
            app_icon_missing_ = true;
            std::cerr << "open-annihilation: the app icon is missing"
                      << (error.empty() ? std::string{} : ": " + error) << '\n';
        } else {
            const WindowIcon& full = *app_icon_;
            if (full.width <= maker_mark_prepared_side && full.height <= maker_mark_prepared_side)
                maker_mark_ = full;
            else
                maker_mark_ = area_scaled(full, maker_mark_prepared_side);
            kit::OpenAnnihilationMark mark;
            mark.full = {full.width, full.height, full.pixels};
            if (!maker_mark_->pixels.empty())
                mark.prepared = {maker_mark_->width, maker_mark_->height, maker_mark_->pixels};
            kit::set_open_annihilation_mark(mark);
        }
    }
    if (!app_icon_)
        return {};
    return {app_icon_->width, app_icon_->height, app_icon_->pixels};
}

artless::RgbaPicture OaLayer::settings_icon() const {
    if (!settings_icon_ && !settings_icon_missing_) {
        WindowIcon decoded;
        std::string error;
        if (decode_window_icon(settings_icon_png(), decoded, error))
            settings_icon_ = visible_part(decoded);
        if (!settings_icon_ || settings_icon_->pixels.empty()) {
            settings_icon_.reset();
            settings_icon_missing_ = true;
            std::cerr << "open-annihilation: the settings icon is missing"
                      << (error.empty() ? std::string{} : ": " + error) << '\n';
        }
    }
    if (!settings_icon_)
        return {};
    return {settings_icon_->width, settings_icon_->height, settings_icon_->pixels};
}

void OaLayer::push(std::unique_ptr<LayerScreen> screen) {
    if (!screen)
        return;
    screen->lay_out(view());
    screens_.push_back(std::move(screen));
    if (top()->button_sounds())
        play_sound(LayerSound::open);
    button_hovered_ = false;
    button_pressed_ = false;
    ++revision_;
    sync_text_input();
}

void OaLayer::show_replay_notice(std::string paragraph) {
    kit::Notice told;
    told.title = std::string(oa::data::languages::interface_text("REPLAYS"));
    told.paragraphs.push_back({std::move(paragraph), false});
    told.word = "replay-import";
    auto screen =
        std::make_unique<NoticeScreen>(*this, game_screen(), std::move(told), NoticeScreen::Host{});
    if (in_match() && find(library_screen_name) != nullptr)
        screen->show_over_match();
    push(std::move(screen));
}

void OaLayer::show_when_free(std::unique_ptr<LayerScreen> screen) {
    if (!screen)
        return;
    queue_.push_back(std::move(screen));
    show_waiting();
}

void OaLayer::close(const LayerScreen* screen) {
    if (screen == nullptr)
        return;
    // A screen that is taking an input or its tick leaves once that is done.
    if (screen == calling_) {
        close_asked_ = true;
        return;
    }
    if (holds(screen))
        remove(screen, false);
    else
        drop_waiting(screen);
    show_waiting();
}

void OaLayer::close_top() {
    if (!screens_.empty())
        remove(screens_.back().get(), false);
}

void OaLayer::close_above(std::string_view name) {
    for (;;) {
        const LayerScreen* named = find(name);
        if (named == nullptr || screens_.back().get() == named)
            return;
        remove(screens_.back().get(), false);
    }
}

void OaLayer::return_to(std::string_view name) {
    const LayerScreen* named = find(name);
    if (named == nullptr)
        return;
    std::vector<const LayerScreen*> above;
    for (auto it = screens_.rbegin(); it != screens_.rend() && it->get() != named; ++it)
        above.push_back(it->get());
    for (const LayerScreen* screen : above)
        close(screen);
}

LayerScreen* OaLayer::top() const noexcept {
    return screens_.empty() ? nullptr : screens_.back().get();
}

LayerScreen* OaLayer::find(std::string_view name) const noexcept {
    for (auto it = screens_.rbegin(); it != screens_.rend(); ++it)
        if ((*it)->name() == name)
            return it->get();
    return nullptr;
}

LayerScreen* OaLayer::waiting(std::string_view name) const noexcept {
    for (const auto& screen : queue_)
        if (screen->name() == name)
            return screen.get();
    return nullptr;
}

const kit::Fonts* OaLayer::screen_fonts(kit::SizeClass size_class) const {
    const kit::Fonts* source = shared_fonts();
    if (source == nullptr)
        return nullptr;
    const auto index = static_cast<std::size_t>(size_class);
    if (index >= class_fonts_.size())
        return nullptr;
    // Copied once a load. A later call only follows the Look, and leaves each
    // slot's class where the copy pinned it. The shared fonts' class is set
    // by screen_fonts(), after this, and must not be copied onto a slot.
    if (!class_fonts_ready_ || class_fonts_source_ != source) {
        for (std::size_t slot = 0; slot < class_fonts_.size(); ++slot) {
            class_fonts_[slot] = *source;
            class_fonts_[slot].size_class = static_cast<kit::SizeClass>(static_cast<uint8_t>(slot));
        }
        class_fonts_ready_ = true;
        class_fonts_source_ = source;
    } else {
        for (kit::Fonts& slot : class_fonts_)
            slot.modern = source->modern;
    }
    return &class_fonts_[index];
}

const kit::Fonts* OaLayer::screen_fonts() const {
    // Compact in a match from the first frame, before its screens are laid
    // out: the overlays, the gallery, the key editor and the HUD. The HUD
    // reads the shared fonts' class, so that class is set here too.
    const kit::SizeClass shown = in_match() ? kit::SizeClass::compact : fonts_class_;
    const kit::Fonts* shown_fonts = screen_fonts(shown);
    if (fonts_)
        fonts_->size_class = shown;
    return shown_fonts;
}

const kit::Fonts* OaLayer::fonts_for(const LayerScreen& screen) const {
    if (const kit::Fonts* own = screen.drawing_fonts())
        return own;
    return screen_fonts();
}

text_font::FontStack* OaLayer::smooth_fonts() const {
    if (!smooth_fonts_tried_) {
        smooth_fonts_tried_ = true;
        try {
            const uint32_t fonts_began = oa::platform::tick_ms();
            smooth_fonts_ = text_font::FontStack::open(text_font::bundled_font_directory());
            if (engine_.note_timing != nullptr)
                engine_.note_timing(engine_.context, "fonts", fonts_began);
        } catch (const std::exception&) {
            smooth_fonts_.reset();
        }
    }
    // The language shown may add faces of its pack, for its own letters.
    if (engine_.follow_language_fonts != nullptr)
        std::ignore = engine_.follow_language_fonts(
            engine_.context, smooth_fonts_.get(), smooth_fonts_generation_
        );
    return smooth_fonts_.get();
}

LayerView OaLayer::view() const {
    LayerView seen{};
    seen.match = in_match();
    seen.game_screen = game_screen();
    // The Interface size in effect, chosen in Settings as it is chosen.
    // Cancel puts back the size the dialog opened with, and OK keeps it.
    // 150% is drawn in the modern fonts, and is 100% while they are off or
    // cannot be opened, unless the game draws that step without them.
    const settings::EngineSettings& current = settings_in_effect();
    // Auto counts 150% among its steps only while the modern fonts are on
    // and the layer's stack of them opened, or the game offers the step
    // without those fonts.
    const bool half_step =
        (current.modern_fonts || current.interface_half_step) && smooth_fonts() != nullptr;
    seen.interface_percent = settings::layer_interface_percent(current.interface_size, half_step);
    seen.window_size = window_size();
    if (seen.match) {
        // The in-match Settings takes its own class and scale from the area
        // beside the side column (match_dialog).
        seen.match_layout = match_layout();
        // Without a layout the match has no room for a screen.
        if (seen.match_layout == nullptr)
            return seen;
        const layout::MatchLayout& laid_out = *seen.match_layout;
        seen.fit_safe_area = match_fits_safe_area();
        seen.phone = seen.fit_safe_area;
        const auto safe = match_safe_area(laid_out);
        seen.frame.area = {safe.x, safe.y, safe.width, safe.height};
        seen.frame.size_class = kit::SizeClass::compact;
        seen.frame.scale_percent = 100;
        seen.menu_frame = seen.frame;
        seen.room = safe;
        seen.picture = {0, 0, laid_out.width, laid_out.height};
        seen.picture_size = {laid_out.width, laid_out.height};
        return seen;
    }
    // The front end's picture, which without a renderer is the canvas too.
    const auto [picture_width, picture_height] = front_picture();
    seen.picture_size = {picture_width, picture_height};
    seen.picture = {0, 0, picture_width, picture_height};
    kit::Viewport viewport;
    viewport.width = picture_width;
    viewport.height = picture_height;
    SDL_Renderer* sdl_renderer = host_renderer();
    SDL_Window* window = host_window();
    if (sdl_renderer != nullptr && window != nullptr) {
        int frame_w = picture_width;
        int frame_h = picture_height;
        int logical_width = 0;
        int logical_height = 0;
        SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
        if (SDL_GetRenderLogicalPresentation(
                sdl_renderer, &logical_width, &logical_height, &mode
            ) &&
            mode != SDL_LOGICAL_PRESENTATION_DISABLED && logical_width > 0 && logical_height > 0) {
            frame_w = logical_width;
            frame_h = logical_height;
        }
        const WindowSurface surface = window_surface(window, sdl_renderer);
        if (surface.pixel_width > 0 && surface.pixel_height > 0 && surface.points_width > 0) {
            // The canvas in pixels, and the points a pixel's density lays out
            // at. A 2× surface of a 1000×628 point window is that window.
            viewport.width = surface.pixel_width;
            viewport.height = surface.pixel_height;
            viewport.density = surface.density;
            if (engine_says(engine_.touch_controls_active)) {
                const SurfaceInsets safe = surface_safe_insets(window, surface);
                viewport.safe = {safe.left, safe.top, safe.right, safe.bottom};
            }
            const bool whole_steps =
                mode == SDL_LOGICAL_PRESENTATION_INTEGER_SCALE ||
                (mode == SDL_LOGICAL_PRESENTATION_DISABLED &&
                 render_policy::frame_fit(
                     menu_scaling(), surface.pixel_width, surface.pixel_height, frame_w, frame_h
                 ) == render_policy::FrameFit::whole_steps);
            const PlacedFrame placed =
                place_frame(window, sdl_renderer, frame_w, frame_h, whole_steps);
            if (placed.drawn.w > 0.0F && placed.drawn.h > 0.0F) {
                const SDL_Rect drawn = drawn_frame_rect(placed.drawn);
                seen.picture = {drawn.x, drawn.y, drawn.w, drawn.h};
                seen.picture_size = {frame_w, frame_h};
            }
        }
    }
    seen.room = {
        viewport.safe.left,
        viewport.safe.top,
        viewport.width - viewport.safe.left - viewport.safe.right,
        viewport.height - viewport.safe.top - viewport.safe.bottom
    };
    // The Interface size in effect, or the Auto scale serving the class the
    // Window size wants, no larger than lets Compact's dialog fit the room,
    // and at least 1; the class from the points left over, or the Window
    // size's held to them.
    seen.menu_frame = kit::frame_of(
        kit::layer_viewport(viewport, seen.interface_percent, kit::SizeClass::compact)
    );
    viewport = kit::layer_viewport(
        viewport, seen.interface_percent, window_placement::wanted_class(seen.window_size)
    );
    seen.scale_percent = viewport.scale_percent;
    seen.scale = std::max(viewport.scale_percent / 100, int32_t{1});
    seen.frame = kit::frame_of(viewport);
    seen.frame.size_class = window_placement::class_under(
        seen.window_size, seen.frame.size_class, seen.frame.area.width, seen.frame.area.height
    );
    seen.phone = engine_says(engine_.touch_controls_active) &&
                 window_placement::phone_room(seen.frame.area.width, seen.frame.area.height);
    return seen;
}

LayerPlacement OaLayer::placement_of(std::string_view name) const {
    const LayerScreen* named = find(name);
    if (named == nullptr)
        return {};
    return shown_placement(*named, view());
}

LayerPlacement OaLayer::own_placement(const LayerScreen& screen, const LayerView& seen) const {
    if (!seen.match && game_.front_picture_size == nullptr)
        return {};
    return screen.placement(seen);
}

LayerPlacement OaLayer::shown_placement(const LayerScreen& screen, const LayerView& seen) const {
    LayerPlacement own = own_placement(screen, seen);
    // A window that moves takes its class's window radius unless it gives
    // its own; one that fills its whole room keeps square corners.
    if (own.corner_radius <= 0 && window_placement::moves(screen.name()))
        own.corner_radius = kit::metrics_of(window_class(seen)).window_radius;
    if (empty_rect(own.shown) ||
        (own.shown.width >= seen.room.width && own.shown.height >= seen.room.height))
        own.corner_radius = 0;
    const auto room = window_room(screen, seen, own);
    if (!room)
        return own;
    const kit::Point offset =
        drag_ && dragged_ == &screen
            ? drag_->offset
            : window_placement::stored_offset(preferences(), screen.name(), window_class(seen));
    const kit::Rect shown = window_placement::shown_at(*room, offset);
    own.shown = {shown.x, shown.y, shown.width, shown.height};
    return own;
}

std::optional<window_placement::WindowRoom> OaLayer::window_room(
    const LayerScreen& screen, const LayerView& seen, const LayerPlacement& own
) const {
    // A window fitted to a place of its own size, as the phone's Settings
    // is, and one that fills the whole room stay where they are.
    if (!window_placement::moves(screen.name()) || own.scale_percent <= 0 ||
        empty_rect(own.shown) || empty_rect(seen.room))
        return std::nullopt;
    if (own.shown.width >= seen.room.width && own.shown.height >= seen.room.height)
        return std::nullopt;
    window_placement::WindowRoom room;
    room.room = {seen.room.x, seen.room.y, seen.room.width, seen.room.height};
    room.centred = {own.shown.x, own.shown.y, own.shown.width, own.shown.height};
    room.scale_percent = own.scale_percent;
    return room;
}

kit::SizeClass OaLayer::window_class(const LayerView& seen) const {
    if (seen.match && seen.match_layout != nullptr)
        return match_dialog(
                   *seen.match_layout, seen.interface_percent, seen.fit_safe_area, seen.window_size
        )
            .size_class;
    return seen.frame.size_class;
}

window_placement::WindowSize OaLayer::window_size() const {
    return window_placement::stored_window_size(preferences());
}

void OaLayer::set_window_size(window_placement::WindowSize size) {
    const std::string key(window_placement::window_size_key);
    std::map<std::string, std::string>& values = preferences();
    bool changed = false;
    if (size == window_placement::WindowSize::automatic) {
        changed = values.erase(key) != 0;
    } else {
        const std::string word(window_placement::window_size_word(size));
        std::string& stored = values[key];
        changed = stored != word;
        stored = word;
    }
    if (changed)
        write_window_preferences();
    ++revision_;
    lay_out_screens();
}

bool OaLayer::reset_window_places() {
    drag_.reset();
    dragged_ = nullptr;
    ++revision_;
    if (!window_placement::forget_places(preferences()))
        return false;
    write_window_preferences();
    return true;
}

kit::Point OaLayer::window_offset(std::string_view name) const {
    const LayerScreen* named = find(name);
    if (named == nullptr)
        return {};
    const LayerView seen = view();
    const auto room = window_room(*named, seen, own_placement(*named, seen));
    if (!room)
        return {};
    const LayerPlacement shown = shown_placement(*named, seen);
    return window_placement::offset_at(
        *room, {shown.shown.x, shown.shown.y, shown.shown.width, shown.shown.height}
    );
}

void OaLayer::remember_window(
    std::string_view window, kit::SizeClass size_class, kit::Point offset
) {
    ++revision_;
    if (window_placement::store_offset(preferences(), window, size_class, offset))
        write_window_preferences();
}

void OaLayer::write_window_preferences() {
    if (engine_.write_preferences == nullptr)
        return;
    try {
        engine_.write_preferences(engine_.context);
    } catch (const std::exception& error) {
        if (window_write_failure_told_)
            return;
        window_write_failure_told_ = true;
        std::cerr << "open-annihilation: a window's place was not saved: " << error.what() << '\n';
    }
}

bool OaLayer::take_window_move(const LayerView& seen, const ScreenInput& input) {
    namespace places = window_placement;
    const WindowPosition at = window_position(seen, input.x, input.y);
    const kit::Point pointer{
        static_cast<int32_t>(std::floor(at.x)), static_cast<int32_t>(std::floor(at.y))
    };
    if (drag_) {
        // A drag ends once the window it moves leaves or no longer moves.
        std::optional<places::WindowRoom> room;
        if (dragged_ != nullptr && holds(dragged_))
            room = window_room(*dragged_, seen, own_placement(*dragged_, seen));
        if (!room) {
            drag_.reset();
            dragged_ = nullptr;
        } else {
            switch (input.kind) {
            case ScreenInputKind::pointer_move: {
                const kit::Point before = drag_->offset;
                if (places::drag_move(*drag_, *room, pointer, SDL_GetTicks()) ==
                    places::DragStep::cancelled) {
                    drag_.reset();
                    dragged_ = nullptr;
                } else if (drag_->offset.x != before.x || drag_->offset.y != before.y) {
                    ++revision_;
                }
                return true;
            }
            case ScreenInputKind::pointer_up: {
                if (input.button != SDL_BUTTON_LEFT)
                    return true;
                const places::TitleDrag ended = *drag_;
                drag_.reset();
                dragged_ = nullptr;
                if (ended.moving)
                    remember_window(ended.window, ended.size_class, ended.offset);
                return true;
            }
            case ScreenInputKind::pointer_down:
                return true;
            default:
                // Keys, text and the wheel go on to the screens.
                return false;
            }
        }
    }
    if (input.kind == ScreenInputKind::key_down && (input.modifiers & kInputModifierAlt) != 0) {
        int32_t across = 0;
        int32_t down = 0;
        switch (input.key) {
        case SDLK_LEFT:
            across = -1;
            break;
        case SDLK_RIGHT:
            across = 1;
            break;
        case SDLK_UP:
            down = -1;
            break;
        case SDLK_DOWN:
            down = 1;
            break;
        default:
            return false;
        }
        LayerScreen* focused = top_modal(seen);
        if (focused == nullptr)
            return false;
        const auto room = window_room(*focused, seen, own_placement(*focused, seen));
        if (!room)
            return false;
        const kit::SizeClass size_class = window_class(seen);
        const kit::Point offset = places::stored_offset(preferences(), focused->name(), size_class);
        const bool large = (input.modifiers & SDL_KMOD_SHIFT) != 0;
        remember_window(
            focused->name(), size_class, places::moved_by_key(*room, offset, across, down, large)
        );
        return true;
    }
    if (input.kind != ScreenInputKind::pointer_down || input.button != SDL_BUTTON_LEFT)
        return false;
    // The screen the press reaches: the top modal one, else the topmost
    // that shows under it.
    LayerScreen* pressed = top_modal(seen);
    if (pressed == nullptr)
        for (auto it = screens_.rbegin(); it != screens_.rend() && pressed == nullptr; ++it) {
            const LayerPlacement shown = shown_placement(**it, seen);
            if (!empty_rect(shown.shown) &&
                rect_contains(shown.shown, static_cast<float>(at.x), static_cast<float>(at.y)))
                pressed = it->get();
        }
    if (pressed == nullptr)
        return false;
    const auto room = window_room(*pressed, seen, own_placement(*pressed, seen));
    if (!room)
        return false;
    // The title: the window's header, where no control lies.
    const LayerPlacement shown = shown_placement(*pressed, seen);
    const kit::Point point = layer_point(shown, static_cast<float>(at.x), static_cast<float>(at.y));
    const kit::DisplayList list = pressed->display_list();
    const auto header = std::find_if(list.items.begin(), list.items.end(), [](const auto& item) {
        return item.role == kit::Role::header;
    });
    if (header == list.items.end() || !kit::contains(header->rect, point) ||
        kit::hit(list, point) != kit::no_control)
        return false;
    const kit::SizeClass size_class = window_class(seen);
    if (input.clicks >= 2) {
        // A double-click puts the window back in its centre.
        drag_.reset();
        dragged_ = nullptr;
        remember_window(pressed->name(), size_class, {});
        return true;
    }
    places::TitleDrag drag;
    drag.window = std::string(pressed->name());
    drag.size_class = size_class;
    drag.grab = pointer;
    drag.start_offset = places::offset_at(
        *room, {shown.shown.x, shown.shown.y, shown.shown.width, shown.shown.height}
    );
    drag.offset = drag.start_offset;
    drag.finger = engine_says(engine_.finger_pointer);
    drag.moving = !drag.finger;
    drag.pressed_ms = SDL_GetTicks();
    drag_ = std::move(drag);
    dragged_ = pressed;
    return true;
}

void OaLayer::lay_out_screens() {
    const LayerView seen = view();
    fonts_class_ = seen.frame.size_class;
    std::ignore = screen_fonts();
    for (const auto& screen : screens_)
        screen->lay_out(seen);
    for (const auto& screen : queue_)
        screen->lay_out(seen);
}

void OaLayer::lay_out_for_size() {
    lay_out_screens();
}

bool OaLayer::shows(bool match) const {
    const LayerView seen = view();
    if (seen.match != match)
        return false;
    return std::any_of(screens_.begin(), screens_.end(), [this, &seen](const auto& screen) {
        return !empty_rect(own_placement(*screen, seen).shown);
    });
}

bool OaLayer::modal_shown(bool match) const {
    const LayerView seen = view();
    return seen.match == match && top_modal(seen) != nullptr;
}

int32_t OaLayer::modal_scale_percent(bool match) const {
    const LayerView seen = view();
    const LayerScreen* shown = seen.match == match ? top_modal(seen) : nullptr;
    const int32_t scale = shown != nullptr ? shown_placement(*shown, seen).scale_percent : 0;
    return scale > 0 ? scale : 100;
}

bool OaLayer::covers_pointer(float x, float y) const {
    if (!screens_.empty()) {
        const LayerView seen = view();
        if (top_modal(seen) != nullptr)
            return true;
        const WindowPosition at = window_position(seen, x, y);
        const auto column = static_cast<float>(at.x);
        const auto row = static_cast<float>(at.y);
        for (const auto& screen : screens_) {
            const LayerPlacement placed = shown_placement(*screen, seen);
            if (!empty_rect(placed.shown) && rect_contains(placed.shown, column, row) &&
                screen->covers_point(layer_point(placed, column, row)))
                return true;
        }
    }
    return in_match() && match_button_shown() && rect_contains(match_button_rect(), x, y);
}

LayerScreen* OaLayer::top_modal(const LayerView& seen) const {
    for (auto it = screens_.rbegin(); it != screens_.rend(); ++it)
        if ((*it)->modal() && !empty_rect(own_placement(**it, seen).shown))
            return it->get();
    return nullptr;
}

bool OaLayer::holds(const LayerScreen* screen) const noexcept {
    return std::any_of(screens_.begin(), screens_.end(), [screen](const auto& held) {
        return held.get() == screen;
    });
}

bool OaLayer::queued(const LayerScreen* screen) const noexcept {
    return std::any_of(queue_.begin(), queue_.end(), [screen](const auto& waiting_screen) {
        return waiting_screen.get() == screen;
    });
}

std::vector<uint32_t> OaLayer::backdrops_above(const LayerView& seen) const {
    std::vector<uint32_t> above(screens_.size(), 0U);
    uint32_t darkening = 0;
    for (std::size_t index = screens_.size(); index > 0; --index) {
        above[index - 1] = darkening;
        const auto& screen = *screens_[index - 1];
        if (darkens(screen) && !empty_rect(own_placement(screen, seen).shown))
            ++darkening;
    }
    return above;
}

bool OaLayer::take_input(const ScreenInput& input) {
    // The key that closed a screen does nothing more until it is released,
    // so that a held key never reaches what lies under the layer.
    if (latched_key_ != 0 && input.key == latched_key_ &&
        (input.kind == ScreenInputKind::key_down || input.kind == ScreenInputKind::key_up)) {
        if (input.kind == ScreenInputKind::key_up)
            latched_key_ = 0;
        return true;
    }
    lay_out_screens();
    const LayerView seen = view();
    // A window's title, held or pressed, and Alt with an arrow move it.
    if (take_window_move(seen, input)) {
        show_waiting();
        sync_text_input();
        return true;
    }
    const uint32_t key_down = input.kind == ScreenInputKind::key_down ? input.key : 0U;
    bool taken = false;
    if (LayerScreen* modal = top_modal(seen)) {
        // A modal screen takes every input: nothing under it sees any.
        take_answer(*modal, deliver(*modal, seen, input), key_down);
        taken = true;
    } else {
        // Each screen that shows sees it from the top; the first that answers
        // other than pass takes it. A move that only changes a screen's own
        // hover is answered pass, and goes on.
        std::vector<LayerScreen*> shown_screens;
        for (auto it = screens_.rbegin(); it != screens_.rend(); ++it)
            if (!empty_rect(own_placement(**it, seen).shown))
                shown_screens.push_back(it->get());
        for (LayerScreen* screen : shown_screens) {
            if (!holds(screen))
                continue;
            const LayerAnswer answer = deliver(*screen, seen, input);
            if (answer == LayerAnswer::pass)
                continue;
            take_answer(*screen, answer, key_down);
            taken = true;
            break;
        }
        if (!taken && seen.match)
            taken = take_match_button(input);
    }
    // A screen that closed may free the layer for the next one waiting.
    show_waiting();
    sync_text_input();
    return taken;
}

LayerAnswer OaLayer::deliver(LayerScreen& screen, const LayerView& seen, const ScreenInput& input) {
    calling_ = &screen;
    close_asked_ = false;
    const LayerAnswer answer = hand_input(screen, seen, input);
    calling_ = nullptr;
    // A screen whose host closed it while it took the input leaves now.
    return std::exchange(close_asked_, false) ? LayerAnswer::close : answer;
}

namespace {

/// The kit key a screen action delivers. Cancel, paste and a screen's own
/// shortcut are answered apart from these.
std::optional<kit::Key> screen_kit_key(std::string_view action) {
    if (action == "ui.screen-accept")
        return kit::Key::enter;
    if (action == "ui.screen-up")
        return kit::Key::up;
    if (action == "ui.screen-down")
        return kit::Key::down;
    if (action == "ui.screen-left")
        return kit::Key::left;
    if (action == "ui.screen-right")
        return kit::Key::right;
    if (action == "ui.screen-press")
        return kit::Key::space;
    if (action == "ui.screen-focus-next")
        return kit::Key::tab;
    if (action == "ui.screen-focus-previous")
        return kit::Key::back_tab;
    if (action == "ui.screen-page-up")
        return kit::Key::page_up;
    if (action == "ui.screen-page-down")
        return kit::Key::page_down;
    if (action == "ui.screen-home")
        return kit::Key::home;
    if (action == "ui.screen-end")
        return kit::Key::end;
    if (action == "ui.screen-yes")
        return kit::Key::yes;
    if (action == "ui.screen-info")
        return kit::Key::info;
    return std::nullopt;
}

} // namespace

LayerAnswer
OaLayer::hand_input(LayerScreen& screen, const LayerView& seen, const ScreenInput& input) {
    const LayerPlacement placed = shown_placement(screen, seen);
    // The pointer in the window's pixels, mapped to the screen's points by
    // its placement.
    const WindowPosition at = window_position(seen, input.x, input.y);
    const kit::Point point =
        layer_point(placed, static_cast<float>(at.x), static_cast<float>(at.y));
    switch (input.kind) {
    case ScreenInputKind::pointer_move:
    case ScreenInputKind::pointer_down:
    case ScreenInputKind::pointer_up: {
        // A finger's reach, in the screen's points as it shows: the pick
        // distance in the canvas the touch controls measure it in (the
        // picture's pixels on the front end), over the canvas pixels a
        // point takes.
        int32_t reach = 0;
        if (engine_says(engine_.finger_pointer) && placed.points_width > 0 &&
            seen.picture.width > 0) {
            const double window_per_point =
                static_cast<double>(placed.shown.width) / static_cast<double>(placed.points_width);
            const double canvas_per_window =
                static_cast<double>(seen.picture_size.x) / static_cast<double>(seen.picture.width);
            reach =
                engine_.finger_reach != nullptr
                    ? engine_.finger_reach(engine_.context, window_per_point * canvas_per_window)
                    : 1;
        }
        // Only a release over the control that took the press works it. The
        // kit has already adjusted the hover for a finger's reach.
        const auto held = input.kind == ScreenInputKind::pointer_up && screen.button_sounds()
                              ? screen.interaction().pressed
                              : kit::no_control;
        const auto played = sounds_played();
        const auto answer = screen.pointer_with_clicks(
            input.kind, input.button, point, reach, input.clicks, input.modifiers
        );
        if (held != kit::no_control && played == sounds_played()) {
            if (answer == LayerAnswer::close)
                play_sound(LayerSound::accept);
            else if (answer == LayerAnswer::redraw && screen.interaction().hovered == held)
                play_sound(LayerSound::press);
        }
        return answer;
    }
    case ScreenInputKind::wheel:
        return screen.wheel(point, input.wheel_y);
    case ScreenInputKind::key_down: {
        const LayerAnswer own = screen.shortcut(input.key, input.modifiers);
        if (own != LayerAnswer::pass)
            return own;
        // Backspace, Delete, and Home, End and the left and right arrows in a
        // focused field stay text editing. They are the physical keys, so a
        // layout cannot move them off the field.
        if (const auto editing = layer_key(input.key, input.modifiers, seen.match)) {
            if (*editing == kit::Key::backspace || *editing == kit::Key::delete_forward)
                return screen.key(*editing, input.key);
            if (screen.text_field() && (*editing == kit::Key::home || *editing == kit::Key::end ||
                                        *editing == kit::Key::left || *editing == kit::Key::right))
                return screen.key(*editing, input.key);
        }
        const auto send_key = [&](kit::Key key) {
            const auto played = sounds_played();
            const auto answer = screen.key(key, input.key);
            if (played == sounds_played() && screen.button_sounds()) {
                if (answer == LayerAnswer::close)
                    play_sound(key == kit::Key::escape ? LayerSound::cancel : LayerSound::accept);
                else if (
                    answer == LayerAnswer::redraw &&
                    (key == kit::Key::enter || key == kit::Key::space)
                )
                    play_sound(LayerSound::press);
            }
            return answer;
        };
        // Without the player's layout the kit's own keys reach the screen.
        if (engine_.screen_action_for_key == nullptr) {
            const auto own_key = layer_key(input.key, input.modifiers, seen.match);
            return own_key ? send_key(*own_key) : LayerAnswer::pass;
        }
        const std::string action =
            engine_.screen_action_for_key(engine_.context, input.key, input.modifiers);
        // Escape always cancels the screen on top, whichever action a layout
        // gives the key in another context.
        if (action == "ui.screen-cancel" || input.key == SDLK_ESCAPE)
            return send_key(kit::Key::escape);
        if (const std::optional<kit::Key> pressed = screen_kit_key(action)) {
            // In a match the information key is the game's unit information.
            if (*pressed == kit::Key::info && seen.match)
                return LayerAnswer::pass;
            return send_key(*pressed);
        }
        // Paste gives a focused field the clipboard's text up to its first
        // line break, as typed text arrives. With no field, the key goes on.
        if (action == "ui.screen-paste" && screen.text_field()) {
            const std::string pasted = clipboard_line();
            if (pasted.empty())
                return LayerAnswer::none;
            return screen.text(pasted);
        }
        return LayerAnswer::pass;
    }
    case ScreenInputKind::text:
        return screen.text(
            input.text != nullptr ? std::string_view(input.text) : std::string_view()
        );
    case ScreenInputKind::key_up:
        return screen.key_up(input.key, input.modifiers);
    }
    return LayerAnswer::pass;
}

bool OaLayer::finish_pad(LayerScreen& screen, LayerAnswer answer) {
    calling_ = nullptr;
    if (std::exchange(close_asked_, false))
        answer = LayerAnswer::close;
    if (answer == LayerAnswer::pass)
        return false;
    take_answer(screen, answer, 0);
    show_waiting();
    sync_text_input();
    return true;
}

bool OaLayer::take_pad_action(oa::ui::pad_controls::Action action) {
    lay_out_screens();
    const LayerView seen = view();
    // A modal screen is the only one offered the action, so Y under a
    // question never reaches the button. One it passes on becomes a key or a
    // click, which the modal screen then takes as input.
    if (LayerScreen* modal = top_modal(seen)) {
        if (!holds(modal))
            return false;
        calling_ = modal;
        close_asked_ = false;
        return finish_pad(*modal, modal->pad_action(action));
    }
    // The same walk as take_input: top down, skipping a screen that is not
    // showing, until one answers other than pass.
    std::vector<LayerScreen*> shown_screens;
    for (auto it = screens_.rbegin(); it != screens_.rend(); ++it)
        if (!empty_rect(own_placement(**it, seen).shown))
            shown_screens.push_back(it->get());
    for (LayerScreen* screen : shown_screens) {
        if (!holds(screen))
            continue;
        calling_ = screen;
        close_asked_ = false;
        if (finish_pad(*screen, screen->pad_action(action)))
            return true;
    }
    return false;
}

bool OaLayer::take_pad_stick(float notches) {
    lay_out_screens();
    const LayerView seen = view();
    if (LayerScreen* modal = top_modal(seen)) {
        if (!holds(modal))
            return false;
        calling_ = modal;
        close_asked_ = false;
        return finish_pad(*modal, modal->pad_stick(notches));
    }
    std::vector<LayerScreen*> shown_screens;
    for (auto it = screens_.rbegin(); it != screens_.rend(); ++it)
        if (!empty_rect(own_placement(**it, seen).shown))
            shown_screens.push_back(it->get());
    for (LayerScreen* screen : shown_screens) {
        if (!holds(screen))
            continue;
        calling_ = screen;
        close_asked_ = false;
        if (finish_pad(*screen, screen->pad_stick(notches)))
            return true;
    }
    return false;
}

void OaLayer::take_answer(LayerScreen& screen, LayerAnswer answer, uint32_t key_down) {
    if (answer != LayerAnswer::close || !holds(&screen))
        return;
    // The key that closed the screen does nothing more until it is released.
    if (key_down != 0)
        latched_key_ = key_down;
    remove(&screen, key_down != 0);
    show_waiting();
}

void OaLayer::remove(const LayerScreen* screen, bool by_key) {
    const auto it = std::find_if(screens_.begin(), screens_.end(), [screen](const auto& held) {
        return held.get() == screen;
    });
    if (it == screens_.end())
        return;
    std::unique_ptr<LayerScreen> leaving = std::move(*it);
    screens_.erase(it);
    if (dragged_ == screen) {
        drag_.reset();
        dragged_ = nullptr;
    }
    button_hovered_ = false;
    button_pressed_ = false;
    ++revision_;
    leaving->close(by_key);
    sync_text_input();
}

void OaLayer::drop_waiting(const LayerScreen* screen) {
    const auto it = std::find_if(queue_.begin(), queue_.end(), [screen](const auto& held) {
        return held.get() == screen;
    });
    if (it == queue_.end())
        return;
    std::unique_ptr<LayerScreen> leaving = std::move(*it);
    queue_.erase(it);
    leaving->close(false);
}

void OaLayer::show_waiting() {
    // One at a time. Nothing is promoted over a modal screen, a frontend
    // message box, or a match being played. The next waits while one shows.
    while (!queue_.empty() && !in_match() && !game_says(game_.game_modal_shown) &&
           top_modal(view()) == nullptr) {
        std::unique_ptr<LayerScreen> next = std::move(queue_.front());
        queue_.erase(queue_.begin());
        push(std::move(next));
    }
}

namespace {

/// Tells whether a notice's or a prompt's paragraphs can be copied.
///
/// @param paragraphs the paragraphs; null only while none are given
/// @param count how many paragraphs are given
/// @return false when a paragraph is missing
bool paragraphs_ok(const char* const* paragraphs, std::size_t count) noexcept {
    if (count == 0)
        return true;
    if (paragraphs == nullptr)
        return false;
    for (std::size_t index = 0; index < count; ++index)
        if (paragraphs[index] == nullptr)
            return false;
    return true;
}

/// Gives one drawn part the pointer's hover and press, on its look, so the
/// painter shows them. The extension's list is not this copy.
///
/// @param[in,out] item one part of the copy
/// @param interaction the pointer and the focus
void show_pointer(kit::Item& item, const kit::Interaction& interaction) {
    if (item.control == kit::no_control)
        return;
    const bool over = item.control == interaction.hovered;
    const bool held = item.control == interaction.pressed;
    std::visit(
        [&](auto& look) {
            using Look = std::decay_t<decltype(look)>;
            if constexpr (requires(Look& value) { value.hovered = true; })
                look.hovered = over || held;
            if constexpr (requires(Look& value) { value.held = true; })
                look.held = over && held;
            if constexpr (std::is_same_v<Look, kit::OaButtonLook>) {
                if (over && held)
                    look.state = kit::OaButtonState::pressed;
                else if (over || held)
                    look.state = kit::OaButtonState::hovered;
                else
                    look.state = kit::OaButtonState::idle;
            }
        },
        item.look
    );
}

/// A registered kit screen: modal, over a backdrop, filling the front end's
/// room. Its layout is the descriptor's, drawn with the kit. act returning 2
/// closes it; closed runs once, from close.
class RegisteredKitScreen final : public LayerScreen {
  public:

    /// Makes the screen from a descriptor copied at the open.
    ///
    /// @param name the screen's name, copied
    /// @param desc the descriptor; its function pointers and model are copied
    /// @param show_focus true when the ring is drawn on the first item at open
    RegisteredKitScreen(std::string name, KitScreenDesc desc, bool show_focus)
        : name_(std::move(name)), desc_(desc), show_focus_(show_focus) {}

    /// Returns the screen's name.
    ///
    /// @return the name
    [[nodiscard]] std::string_view name() const override { return name_; }

    /// Returns the front end's room, in window pixels, as wide and tall as
    /// the frame's area in points. Empty in a match, or while the room or
    /// the area is empty.
    ///
    /// @param seen what the screen is placed on
    /// @return its place
    [[nodiscard]] LayerPlacement placement(const LayerView& seen) const override {
        if (seen.match || seen.room.width <= 0 || seen.room.height <= 0 ||
            seen.frame.area.width <= 0 || seen.frame.area.height <= 0)
            return {};
        return {seen.room, seen.frame.area.width, seen.frame.area.height};
    }

    /// Tells that the screen takes every input.
    ///
    /// @return true
    [[nodiscard]] bool modal() const override { return true; }

    /// Tells that what lies under the screen darkens.
    ///
    /// @return true
    [[nodiscard]] bool backdrop() const override { return true; }

    /// Uses the layer's button sounds.
    ///
    /// @return true
    [[nodiscard]] bool button_sounds() const override { return true; }

    /// Lays the screen out from its descriptor when the frame changes.
    ///
    /// @param seen what the screen is placed on
    void lay_out(const LayerView& seen) override {
        if (desc_.lay_out == nullptr)
            return;
        if (has_frame_ && seen.frame.area.width == frame_.area.width &&
            seen.frame.area.height == frame_.area.height &&
            seen.frame.size_class == frame_.size_class &&
            seen.frame.scale_percent == frame_.scale_percent)
            return;
        frame_ = seen.frame;
        has_frame_ = true;
        list_ = desc_.lay_out(desc_.model, frame_);
        // The first layout names the first control. A later one leaves a
        // focus the player has already moved.
        kit::focus_opened(interaction_, list_, show_focus_);
        ++revision_;
    }

    /// Draws a copy of the screen's display list, with the pointer's hover
    /// and press and the focus ring on it.
    ///
    /// @param canvas where it draws
    void draw(const kit::Canvas& canvas) const override { kit::paint(canvas, shown_list()); }

    /// Takes a pointer's move, press or release. A release over the control
    /// it held is a press of that control (act, with enter). A hover or a
    /// press only redraws.
    ///
    /// @param kind pointer_move, pointer_down or pointer_up
    /// @param button the pointer's button
    /// @param at the pointer, in the screen's points
    /// @param finger_reach a finger's reach in the screen's points; 0 for a mouse
    /// @return what the screen did
    LayerAnswer
    pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) override {
        const auto before = pointed_look(interaction_);
        const LayerAnswer answer = take_pointer(kind, button, at, finger_reach);
        return with_moved_look(answer, pointed_look(interaction_) != before, revision_);
    }

    /// Takes a key. A move of the focus redraws and does not call act. A key
    /// the focused control takes calls act with that control. Any other key
    /// calls act with no control.
    ///
    /// @param pressed the key
    /// @return what the screen did
    LayerAnswer key(kit::Key pressed, uint32_t /*sdl_key*/) override {
        const auto before = pointed_look(interaction_);
        const LayerAnswer answer = take_key(pressed);
        return with_moved_look(answer, pointed_look(interaction_) != before, revision_);
    }

    /// Takes a turn of the wheel, which the screen swallows.
    ///
    /// @return none
    LayerAnswer wheel(kit::Point /*at*/, float /*notches*/) override { return LayerAnswer::none; }

    /// Returns the screen's display list, with the hover, the press and the
    /// focus ring it draws.
    ///
    /// @return the list
    [[nodiscard]] kit::DisplayList display_list() const override { return shown_list(); }

    /// Returns the screen's hover, press and focus.
    ///
    /// @return the interaction
    [[nodiscard]] kit::Interaction interaction() const override { return interaction_; }

    /// Has nothing to do once a frame.
    ///
    /// @return none
    LayerAnswer tick() override { return LayerAnswer::none; }

    /// Returns the screen's revision.
    ///
    /// @return the revision
    [[nodiscard]] uint64_t revision() const override { return revision_; }

    /// Tells that the screen draws its layout and its pointer and focus
    /// alone, each change of which moves its revision.
    ///
    /// @return true
    [[nodiscard]] bool revision_covers_drawing() const override { return true; }

    /// Tells the descriptor the screen closed, once.
    void close(bool /*by_key*/) override {
        if (closed_ || desc_.closed == nullptr)
            return;
        closed_ = true;
        desc_.closed(desc_.model);
    }

  private:

    /// Takes a pointer's move, press or release, as pointer does, before
    /// the look it moved is counted.
    ///
    /// @param kind pointer_move, pointer_down or pointer_up
    /// @param button the pointer's button
    /// @param at the pointer, in the screen's points
    /// @param finger_reach a finger's reach in the screen's points; 0 for a mouse
    /// @return what the screen did
    LayerAnswer
    take_pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) {
        kit::PointerOutcome outcome{};
        switch (kind) {
        case ScreenInputKind::pointer_move:
            outcome = kit::pointer_move(interaction_, list_, at);
            break;
        case ScreenInputKind::pointer_down:
            if (button != SDL_BUTTON_LEFT)
                return LayerAnswer::none;
            outcome = finger_reach > 0 ? kit::finger_down(interaction_, list_, at, finger_reach)
                                       : kit::pointer_down(interaction_, list_, at);
            break;
        case ScreenInputKind::pointer_up:
            if (button != SDL_BUTTON_LEFT)
                return LayerAnswer::none;
            outcome = kit::pointer_up(interaction_, list_, at);
            break;
        default:
            return LayerAnswer::none;
        }
        if (outcome.result == kit::PointerResult::activated)
            return take_act({outcome.control, kit::Key::enter});
        if (outcome.result == kit::PointerResult::redraw) {
            ++revision_;
            return LayerAnswer::redraw;
        }
        return LayerAnswer::none;
    }

    /// Takes a key, as key does, before the look it moved is counted.
    ///
    /// @param pressed the key
    /// @return what the screen did
    LayerAnswer take_key(kit::Key pressed) {
        const kit::KeyOutcome outcome = kit::key(interaction_, list_, pressed);
        if (outcome.result == kit::KeyResult::redraw) {
            ++revision_;
            return LayerAnswer::redraw;
        }
        if (outcome.result == kit::KeyResult::to_control)
            return take_act({outcome.control, outcome.key});
        return take_act({kit::no_control, outcome.key});
    }

    /// Gives one action to the descriptor. 0 changes nothing, 1 lays the
    /// screen out again, and 2 closes it. The layer calls close, which tells
    /// the descriptor; this does not.
    ///
    /// @param action the press or the key
    /// @return what the screen answers
    LayerAnswer take_act(const KitScreenAction& action) {
        if (desc_.act == nullptr)
            return LayerAnswer::none;
        const int result = desc_.act(desc_.model, action);
        if (result == 2)
            return LayerAnswer::close;
        if (result == 1) {
            if (desc_.lay_out != nullptr && has_frame_) {
                list_ = desc_.lay_out(desc_.model, frame_);
                kit::focus_opened(interaction_, list_, show_focus_);
            }
            ++revision_;
            return LayerAnswer::redraw;
        }
        return LayerAnswer::none;
    }

    /// Returns a copy of the layout with the pointer's hover and press and
    /// the focus ring marked on it. The extension's list is left as lay_out
    /// returned it.
    ///
    /// @return the list the screen draws
    [[nodiscard]] kit::DisplayList shown_list() const {
        kit::DisplayList shown = list_;
        std::vector<kit::Item> items;
        items.reserve(shown.items.size());
        for (kit::Item& item : shown.items) {
            if (item.role == kit::Role::focus_ring)
                continue;
            show_pointer(item, interaction_);
            items.push_back(std::move(item));
        }
        shown.items = std::move(items);
        kit::mark_states(shown, interaction_);
        if (kit::focus_ring_visible(interaction_))
            if (const kit::Control* control = kit::control_of(shown, interaction_.focused))
                kit::add_focus_ring(shown, control->rect, true);
        return shown;
    }

    std::string name_;               ///< the screen's name
    KitScreenDesc desc_{};           ///< the descriptor, copied at the open
    bool show_focus_{};              ///< the ring is drawn on the first item at open
    kit::DisplayList list_{};        ///< what it draws, from lay_out
    kit::Interaction interaction_{}; ///< the pointer and the focus
    kit::Frame frame_{};             ///< the frame it was laid out for
    bool has_frame_{};               ///< frame_ was set by lay_out
    uint64_t revision_{};            ///< counts the changes to its look
    bool closed_{};                  ///< closed has been called
};

/// The scale a front-end screen is drawn at: its placement's, which is the
/// view's for every screen but the setup, or the view's when it has none.
///
/// @param placed where the screen shows
/// @param seen the view
/// @return the scale, in percent
int32_t front_scale_of(const LayerPlacement& placed, const LayerView& seen) noexcept {
    return placed.scale_percent > 0 ? placed.scale_percent : seen.scale_percent;
}

} // namespace

uint32_t OaLayer::take_request_id() noexcept {
    const uint32_t id = next_request_ == 0 ? 1U : next_request_;
    next_request_ = id == std::numeric_limits<uint32_t>::max() ? 1U : id + 1U;
    return id;
}

GalleryScreen& OaLayer::open_gallery() {
    auto screen = std::make_unique<GalleryScreen>(*this, view().match);
    GalleryScreen& opened = *screen;
    push(std::move(screen));
    return opened;
}

bool OaLayer::always_show_focus() const {
    const std::map<std::string, std::string>& values = preferences();
    const auto found = values.find("open-annihilation.access.always-show-focus");
    if (found == values.end())
        return false;
    // A whole number above 0. A blank, a sign, a space or any other
    // character leaves the ring hidden. A number too long to store still
    // counts when one of its digits is not zero.
    bool above_zero = false;
    for (const char digit : found->second) {
        if (digit < '0' || digit > '9')
            return false;
        if (digit != '0')
            above_zero = true;
    }
    return above_zero;
}

bool OaLayer::open_registered_screen(std::string_view name) {
    const ScreenRegistry* registry =
        game_.screen_registry != nullptr ? game_.screen_registry(game_.context) : nullptr;
    if (registry == nullptr)
        return false;
    const KitScreenDesc* found = nullptr;
    for (uint32_t index = 0; index < registry->kit_screen_count; ++index) {
        const char* registered = registry->kit_screens[index].name;
        if (registered != nullptr && name == registered) {
            found = &registry->kit_screens[index];
            break;
        }
    }
    if (found == nullptr || found->lay_out == nullptr)
        return false;
    push(std::make_unique<RegisteredKitScreen>(std::string(name), *found, always_show_focus()));
    return true;
}

uint32_t OaLayer::queue_notice(const NoticeRequest& request) {
    if (request.title == nullptr || !paragraphs_ok(request.paragraphs, request.paragraph_count))
        return 0;
    kit::Notice notice;
    notice.title = request.title;
    notice.word = "registered";
    notice.paragraphs.reserve(request.paragraph_count);
    for (std::size_t index = 0; index < request.paragraph_count; ++index)
        notice.paragraphs.push_back(kit::Paragraph{request.paragraphs[index], false});
    const uint32_t id = take_request_id();
    auto screen = std::make_unique<NoticeScreen>(
        *this, game_screen(), std::move(notice), NoticeScreen::Host{}
    );
    screen->request_ = id;
    screen->show_on_any_menu();
    show_when_free(std::move(screen));
    return id;
}

uint32_t OaLayer::queue_prompt(const PromptRequest& request) {
    if (request.title == nullptr || !paragraphs_ok(request.paragraphs, request.paragraph_count))
        return 0;
    if (request.button_count < 1 || request.button_count > most_prompt_buttons ||
        request.buttons == nullptr)
        return 0;
    for (std::size_t index = 0; index < request.button_count; ++index)
        if (request.buttons[index] == nullptr)
            return 0;
    if (request.button_ids != nullptr) {
        for (std::size_t index = 0; index < request.button_count; ++index) {
            const char* word = request.button_ids[index];
            if (word == nullptr || !kit::row_word(word))
                return 0;
        }
    }
    const auto buttons = static_cast<int32_t>(request.button_count);
    if (request.cancel_button < -1 || request.cancel_button >= buttons ||
        request.primary_button < -1 || request.primary_button >= buttons)
        return 0;

    const uint32_t id = take_request_id();
    auto ticket = std::make_shared<RegisteredPrompt>();
    ticket->id = id;
    ticket->answered = request.answered;
    ticket->user = request.user;
    prompts_.push_back(ticket);

    kit::Question question;
    question.title = request.title;
    question.paragraphs.reserve(request.paragraph_count);
    for (std::size_t index = 0; index < request.paragraph_count; ++index)
        question.paragraphs.push_back(kit::Paragraph{request.paragraphs[index], false});
    question.buttons.reserve(request.button_count);
    for (std::size_t index = 0; index < request.button_count; ++index) {
        kit::QuestionButton button;
        button.caption = request.buttons[index];
        if (request.button_ids != nullptr)
            button.id = request.button_ids[index];
        if (static_cast<int32_t>(index) == request.primary_button)
            button.accent = true;
        question.buttons.push_back(std::move(button));
    }
    question.cancel_button = request.cancel_button;
    question.primary_button = request.primary_button;

    QuestionScreen::Host host;
    host.answer = [ticket](int32_t button) {
        if (ticket->done)
            return true;
        ticket->done = true;
        if (ticket->answered != nullptr)
            ticket->answered(ticket->user, ticket->id, button);
        return true;
    };
    host.closed = [ticket](const QuestionScreen&) { ticket->screen = nullptr; };
    auto screen = std::make_unique<QuestionScreen>(
        *this, game_screen(), std::move(question), std::move(host)
    );
    ticket->screen = screen.get();
    screen->request_ = id;
    screen->show_on_any_menu();
    show_when_free(std::move(screen));
    return id;
}

LayerScreen* OaLayer::requested(uint32_t id) const noexcept {
    if (id == 0)
        return nullptr;
    for (const auto* held : {&screens_, &queue_})
        for (const auto& screen : *held)
            if (screen->request_ == id)
                return screen.get();
    return nullptr;
}

void OaLayer::drop_pending_prompts() {
    const std::vector<std::shared_ptr<RegisteredPrompt>> pending = prompts_;
    for (const auto& ticket : pending) {
        if (!ticket || ticket->done)
            continue;
        ticket->done = true;
        if (ticket->answered != nullptr)
            ticket->answered(ticket->user, ticket->id, -1);
    }
    for (const auto& ticket : pending) {
        if (!ticket)
            continue;
        QuestionScreen* screen = ticket->screen;
        ticket->screen = nullptr;
        if (screen != nullptr && (holds(screen) || queued(screen)))
            close(screen);
    }
    std::vector<std::shared_ptr<RegisteredPrompt>> kept;
    for (auto& ticket : prompts_) {
        bool dropped = false;
        for (const auto& old : pending) {
            if (old == ticket) {
                dropped = true;
                break;
            }
        }
        if (!dropped)
            kept.push_back(std::move(ticket));
    }
    prompts_ = std::move(kept);
}

void OaLayer::tick() {
    const auto tell = [](void (*step)(void* context), void* context) {
        if (step != nullptr)
            step(context);
    };
    // One read of a room serves placement, this tick, the draw and the
    // room's chat. The draw of this frame still sees its rows.
    tell(engine_.forget_room_reads, engine_.context);
    // The window's size, and with it the screens' class, may have changed.
    lay_out_screens();
    tell(engine_.keep_setup_screens, engine_.context);
    keep_setup_pickers(*this);
    tell(game_.keep_own_screens, game_.context);
    tell(engine_.keep_room_screens, engine_.context);
    // A tick may close a screen, or open another. The screens waiting are
    // ticked too, so that one whose screen of the game goes leaves the queue.
    std::vector<LayerScreen*> ticking;
    ticking.reserve(screens_.size() + queue_.size());
    for (const auto& screen : screens_)
        ticking.push_back(screen.get());
    for (const auto& screen : queue_)
        ticking.push_back(screen.get());
    for (LayerScreen* screen : ticking) {
        const bool on_stack = holds(screen);
        if (!on_stack && !queued(screen))
            continue;
        calling_ = screen;
        close_asked_ = false;
        const LayerAnswer answer = screen->tick();
        calling_ = nullptr;
        if (answer != LayerAnswer::close && !std::exchange(close_asked_, false))
            continue;
        if (holds(screen))
            remove(screen, false);
        else
            drop_waiting(screen);
    }
    show_waiting();
    sync_text_input();
    note_top_screen();
}

void OaLayer::note_top_screen() {
    if (!layer_notes_requested())
        return;
    const LayerScreen* shown = top();
    if (shown == nullptr) {
        noted_ = {};
        return;
    }
    const LayerView seen = view();
    const LayerPlacement placed = shown_placement(*shown, seen);
    if (empty_rect(placed.shown))
        return;
    NotedScreen now;
    now.screen = shown->identity();
    now.revision = shown->revision();
    now.place = {placed.shown.x, placed.shown.y, placed.shown.width, placed.shown.height};
    now.scale_percent = placed.scale_percent > 0 ? placed.scale_percent : seen.scale_percent;
    if (now == noted_)
        return;
    noted_ = now;
    kit::Viewport canvas;
    canvas.width = seen.match ? seen.picture.width : seen.room.width + 2 * seen.room.x;
    canvas.height = seen.match ? seen.picture.height : seen.room.height + 2 * seen.room.y;
    canvas.scale_percent = now.scale_percent;
    note_dialog_place(
        "oa_" + std::string(shown->name()),
        canvas,
        {placed.shown.x, placed.shown.y, placed.shown.width, placed.shown.height},
        shown->display_list()
    );
}

bool OaLayer::take_match_button(const ScreenInput& input) {
    if (input.kind == ScreenInputKind::key_down && input.key == SDLK_L &&
        (input.modifiers & SDL_KMOD_CTRL) != 0 && match_button_shown()) {
        open_library(oa::ui::library::Tab::games);
        return true;
    }
    if (input.kind == ScreenInputKind::key_down) {
        const auto* settings_action =
            oa::ui::key_bindings::fired_action(action_events(), "ui.settings");
        if (settings_action != nullptr &&
            settings_action->phase == oa::ui::key_bindings::Phase::pressed) {
            open_settings_in_match();
            return true;
        }
    }
    // The options action opens the mod options while the mod offers them. The
    // press was already given to the dispatcher, so a moved chord still opens
    // it and Ctrl+F2 does not when the player has moved the key.
    if (input.kind == ScreenInputKind::key_down && engine_says(engine_.mod_options_offered)) {
        for (const oa::ui::key_bindings::ActionEvent& fed : action_events()) {
            if (fed.action == "game.options-dialog" &&
                fed.phase == oa::ui::key_bindings::Phase::pressed) {
                open_settings_in_match(settings::DialogKind::mod_options);
                return true;
            }
        }
    }
    const bool pointer = input.kind == ScreenInputKind::pointer_move ||
                         input.kind == ScreenInputKind::pointer_down ||
                         input.kind == ScreenInputKind::pointer_up;
    if (!pointer)
        return false;
    if (!match_button_shown()) {
        if (button_hovered_ || button_pressed_)
            ++revision_;
        button_hovered_ = false;
        button_pressed_ = false;
        return false;
    }
    // The OA Settings button is hovered while the pointer is over it, held
    // by a left press on it, and opens Settings on the release over it.
    const bool over = rect_contains(match_button_rect(), input.x, input.y);
    if (over != button_hovered_)
        ++revision_;
    button_hovered_ = over;
    if (input.kind == ScreenInputKind::pointer_down && input.button == SDL_BUTTON_LEFT && over) {
        button_pressed_ = true;
        ++revision_;
        return true;
    }
    if (input.kind == ScreenInputKind::pointer_up && input.button == SDL_BUTTON_LEFT &&
        button_pressed_) {
        button_pressed_ = false;
        ++revision_;
        if (over)
            open_settings_in_match();
        return true;
    }
    return false;
}

void OaLayer::focus_match_button(bool focused) noexcept {
    if (button_focused_ == focused)
        return;
    button_focused_ = focused;
    ++revision_;
}

void OaLayer::restart_text_input() {
    if (!text_field_)
        return;
    if (engine_.stop_text_input != nullptr)
        engine_.stop_text_input(engine_.context);
    if (engine_.start_text_input != nullptr)
        engine_.start_text_input(engine_.context, *text_field_);
}

void OaLayer::sync_text_input() {
    const LayerView seen = view();
    // The field of a screen, in the coordinates input arrives in: through
    // its placement into the window, and on the front end through the
    // picture's rectangle into the picture.
    const auto field_of = [this, &seen](const LayerScreen& screen) -> std::optional<layout::Rect> {
        const auto field = screen.text_field();
        if (!field)
            return std::nullopt;
        const LayerPlacement placed = shown_placement(screen, seen);
        if (empty_rect(placed.shown) || placed.points_width <= 0 || placed.points_height <= 0 ||
            empty_rect(seen.picture))
            return std::nullopt;
        const auto start =
            [](int32_t shown_start, int32_t shown_length, int32_t points, int32_t at) {
                return shown_start +
                       static_cast<int32_t>(static_cast<int64_t>(at) * shown_length / points);
            };
        const auto in_x = [&seen](int32_t window) {
            return static_cast<int32_t>(
                static_cast<int64_t>(window - seen.picture.x) * seen.picture_size.x /
                seen.picture.width
            );
        };
        const auto in_y = [&seen](int32_t window) {
            return static_cast<int32_t>(
                static_cast<int64_t>(window - seen.picture.y) * seen.picture_size.y /
                seen.picture.height
            );
        };
        const int32_t left =
            in_x(start(placed.shown.x, placed.shown.width, placed.points_width, field->x));
        const int32_t first_row =
            in_y(start(placed.shown.y, placed.shown.height, placed.points_height, field->y));
        const int32_t right = in_x(
            start(placed.shown.x, placed.shown.width, placed.points_width, field->x + field->width)
        );
        const int32_t bottom = in_y(start(
            placed.shown.y, placed.shown.height, placed.points_height, field->y + field->height
        ));
        return layout::Rect{left, first_row, right - left, bottom - first_row};
    };
    std::optional<layout::Rect> wanted;
    if (const LayerScreen* modal = top_modal(seen))
        wanted = field_of(*modal);
    else
        for (auto it = screens_.rbegin(); it != screens_.rend() && !wanted; ++it)
            if (!empty_rect(own_placement(**it, seen).shown))
                wanted = field_of(**it);
    if (wanted) {
        if (!text_field_ || !same_rect(*text_field_, *wanted)) {
            if (engine_.start_text_input != nullptr)
                engine_.start_text_input(engine_.context, *wanted);
            text_field_ = wanted;
        }
        return;
    }
    // Only the text input the layer started stops with its field.
    if (text_field_) {
        if (engine_.stop_text_input != nullptr)
            engine_.stop_text_input(engine_.context);
        text_field_.reset();
    }
}

LayerDrawing OaLayer::draw_screen(
    const LayerScreen& screen, const LayerPlacement& placed, int32_t scale_percent
) const {
    // At the scale itself: never drawn at another and enlarged.
    const bool whole = scale_percent % 100 == 0;
    text_font::FontStack* modern = whole ? nullptr : smooth_fonts();
    const kit::Fonts* fonts = fonts_for(screen);
    const auto draw = [&screen](const kit::Canvas& canvas) { screen.draw(canvas); };
    if (!screen.opaque())
        return clear_drawing(
            placed.points_width,
            placed.points_height,
            scale_percent,
            fonts,
            modern,
            app_icon(),
            *game_.tones,
            draw
        );
    LayerDrawing drawing;
    drawing.picture = layer_drawing(
        placed.points_width,
        placed.points_height,
        scale_percent,
        fonts,
        modern,
        app_icon(),
        *game_.tones,
        draw
    );
    // A window's and a dialog's rounded corners leave what lies behind them
    // showing.
    if (!drawing.picture.rgb.empty())
        round_layer_corners(drawing, placed.corner_radius, scale_percent, *game_.tones);
    return drawing;
}

OaLayer::DrawingInputs OaLayer::common_drawing_inputs() const {
    DrawingInputs common{};
    common.fonts = screen_fonts();
    const artless::RgbaPicture icon = app_icon();
    common.icon = icon.pixels.data();
    common.icon_bytes = icon.pixels.size();
    common.icon_width = icon.width;
    common.icon_height = icon.height;
    common.language = &oa::data::languages::interface_language();
    common.languages = oa::data::languages::registry_generation();
    common.interface_words = oa::data::languages::interface_generation();
    const oa::present::TextSettings text = oa::present::game_text_settings();
    common.modern_text = text.style.modern_fonts;
    common.outline = text.style.outline;
    common.shadow = text.style.shadow;
    common.background = text.style.background;
    common.text_size = text.style.size;
    common.utf8 = text.utf8;
    return common;
}

OaLayer::DrawingInputs OaLayer::screen_drawing_inputs(
    const DrawingInputs& common,
    const LayerScreen& screen,
    const LayerPlacement& placed,
    int32_t scale_percent,
    uint32_t darkenings
) const {
    DrawingInputs inputs = common;
    // Where it shows draws nothing different: a window moved keeps its drawing.
    inputs.shown = {0, 0, placed.shown.width, placed.shown.height};
    inputs.points_width = placed.points_width;
    inputs.points_height = placed.points_height;
    inputs.placed_percent = placed.scale_percent;
    inputs.scale_percent = scale_percent;
    inputs.darkenings = darkenings;
    inputs.corner_radius = placed.corner_radius;
    inputs.opaque = screen.opaque();
    inputs.fonts = fonts_for(screen);
    inputs.modern_fonts = scale_percent % 100 == 0 ? nullptr : smooth_fonts();
    return inputs;
}

uint32_t OaLayer::front_darkenings() const {
    const LayerView seen = view();
    if (seen.match)
        return 0;
    return static_cast<uint32_t>(
        std::count_if(screens_.begin(), screens_.end(), [this, &seen](const auto& screen) {
            return darkens(*screen) && !empty_rect(own_placement(*screen, seen).shown);
        })
    );
}

void OaLayer::forget_kept_drawings() noexcept {
    front_drawings_.clear();
}

uint64_t OaLayer::kept_drawing(const LayerScreen& screen) const noexcept {
    for (const KeptDrawing& drawing : front_drawings_)
        if (drawing.screen == screen.identity())
            return drawing.drawing;
    return 0;
}

void OaLayer::darken_front_end(artless::Surface& frame) const {
    // A blend of the frame itself, in 256ths, for each: the same picture the
    // window shows at every size. A match is left as it is.
    darken(frame, game_.tones->backdrop, front_darkenings(), kit::menu_backdrop_opacity);
}

void OaLayer::compose_front_end(artless::Surface& frame) const {
    const LayerView seen = view();
    if (seen.match || empty_rect(seen.picture) || seen.picture_size.x <= 0 ||
        seen.picture_size.y <= 0)
        return;
    const std::vector<uint32_t> above = backdrops_above(seen);
    for (std::size_t index = 0; index < screens_.size(); ++index) {
        const auto& screen = *screens_[index];
        const LayerPlacement placed = shown_placement(screen, seen);
        if (empty_rect(placed.shown))
            continue;
        // A screen under a modal screen with a backdrop darkens with what
        // lies under it.
        // At the screen's own scale, which every screen but the setup takes
        // from the view.
        LayerDrawing drawn = draw_screen(screen, placed, front_scale_of(placed, seen));
        darken(drawn.picture, game_.tones->backdrop, above[index], kit::menu_backdrop_opacity);
        stamp_onto_picture(frame, drawn, placed.shown, seen);
    }
}

namespace {

/// One character of the badge, five dots wide and seven tall. Bit 4 is the left column.
struct BadgeGlyph {
    char32_t code{};
    int advance{};
    uint8_t rows[7]{};
};

/// The characters of "MCP · realtime" and "MCP · stepped".
constexpr BadgeGlyph kBadgeGlyphs[] = {
    {' ', 4, {0, 0, 0, 0, 0, 0, 0}},
    {'M', 6, {0b10001, 0b11011, 0b10101, 0b10001, 0b10001, 0b10001, 0b10001}},
    {'C', 6, {0b01110, 0b10001, 0b10000, 0b10000, 0b10000, 0b10001, 0b01110}},
    {'P', 6, {0b11110, 0b10001, 0b10001, 0b11110, 0b10000, 0b10000, 0b10000}},
    {U'·', 6, {0, 0, 0b00100, 0b01110, 0b00100, 0, 0}},
    {'a', 6, {0, 0, 0b01110, 0b00001, 0b01111, 0b10001, 0b01111}},
    {'d', 6, {0, 0b00001, 0b00001, 0b01111, 0b10001, 0b10001, 0b01111}},
    {'e', 6, {0, 0, 0b01110, 0b10101, 0b11100, 0b10000, 0b01110}},
    {'i', 6, {0, 0b00100, 0, 0b00100, 0b00100, 0b00100, 0b00100}},
    {'l', 6, {0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00111}},
    {'m', 6, {0, 0, 0b11010, 0b10101, 0b10101, 0b10001, 0b10001}},
    {'p', 6, {0, 0, 0b11110, 0b10001, 0b11110, 0b10000, 0b10000}},
    {'r', 6, {0, 0, 0b01110, 0b01000, 0b01000, 0b01000, 0b01000}},
    {'s', 6, {0, 0, 0b01111, 0b10000, 0b01110, 0b00001, 0b11110}},
    {'t', 6, {0b00100, 0b00100, 0b01110, 0b00100, 0b00100, 0b00100, 0b00011}},
};

/// The glyph for one character, or null.
const BadgeGlyph* badge_glyph(char32_t code) noexcept {
    for (const BadgeGlyph& glyph : kBadgeGlyphs)
        if (glyph.code == code)
            return &glyph;
    return nullptr;
}

/// The next Unicode scalar in a UTF-8 badge label. Stops at the end.
char32_t badge_character(std::string_view text, std::size_t& index) noexcept {
    if (index >= text.size())
        return 0;
    const auto lead = static_cast<unsigned char>(text[index]);
    ++index;
    if (lead < 0x80U)
        return static_cast<char32_t>(lead);
    if ((lead & 0xE0U) == 0xC0U && index < text.size()) {
        const auto next = static_cast<unsigned char>(text[index]);
        if ((next & 0xC0U) == 0x80U) {
            ++index;
            return (static_cast<char32_t>(lead & 0x1FU) << 6) | static_cast<char32_t>(next & 0x3FU);
        }
    }
    return U'\uFFFD';
}

/// How wide the label is, in font pixels.
int badge_text_width(std::string_view text) noexcept {
    int width = 0;
    std::size_t index = 0;
    while (index < text.size()) {
        const BadgeGlyph* glyph = badge_glyph(badge_character(text, index));
        width += glyph != nullptr ? glyph->advance : 6;
    }
    return width;
}

/// Fills a rectangle. A failed draw is left; the badge is not worth a thrown frame.
void fill_badge(SDL_Renderer* renderer, int x, int y, int width, int height) noexcept {
    if (width <= 0 || height <= 0)
        return;
    const SDL_FRect block{
        static_cast<float>(x),
        static_cast<float>(y),
        static_cast<float>(width),
        static_cast<float>(height)
    };
    std::ignore = SDL_RenderFillRect(renderer, &block);
}

/// Draws the label in the badge colour, one font pixel a square of scale.
void draw_badge_text(
    SDL_Renderer* renderer, std::string_view text, int origin_x, int origin_y, int scale
) noexcept {
    int cursor = origin_x;
    std::size_t index = 0;
    while (index < text.size()) {
        const BadgeGlyph* glyph = badge_glyph(badge_character(text, index));
        const int advance = glyph != nullptr ? glyph->advance : 6;
        if (glyph != nullptr) {
            for (int row = 0; row < 7; ++row) {
                const uint8_t bits = glyph->rows[row];
                int run = 0;
                int run_at = 0;
                for (int column = 0; column < 5; ++column) {
                    const bool lit = (bits & (1U << (4 - column))) != 0;
                    if (lit) {
                        if (run == 0)
                            run_at = column;
                        ++run;
                    }
                    if ((!lit || column == 4) && run > 0) {
                        fill_badge(
                            renderer,
                            cursor + run_at * scale,
                            origin_y + row * scale,
                            run * scale,
                            scale
                        );
                        run = 0;
                    }
                }
            }
        }
        cursor += advance * scale;
    }
}

} // namespace

namespace {

constexpr std::string_view k_family_prefix = OaLayer::automation_prefix;

/// Tells whether an OA screen of this dialog draws the kit's own focus ring.
///
/// A dialog that is not one of those screens does not. An unknown screen is
/// treated as drawing its own, so a second ring is not added on top of it.
///
/// @param layer the layer
/// @param dialog the control's dialog
/// @return true when that screen draws kit::draw_focus_ring
bool kit_ring_dialog(const OaLayer& layer, std::string_view dialog) {
    if (dialog.size() <= k_family_prefix.size() || !dialog.starts_with(k_family_prefix))
        return false;
    const LayerScreen* screen = layer.find(dialog.substr(k_family_prefix.size()));
    if (screen == nullptr)
        return true;
    return screen->draws_kit_focus_ring();
}

/// Tells whether the control takes the family's ring.
///
/// A gadget of the original screens does. So does a button of an OA screen
/// that does not draw the kit's ring and that sits in those screens' order.
/// A screen that draws the kit's ring does not. The Library and Settings
/// icons have no dialog: they take the ring only once the cross-family order
/// has landed on them.
///
/// @param layer the layer
/// @param control the control
/// @return true when the family's ring may be drawn around it
bool takes_family_ring(const OaLayer& layer, const AutomationControl& control) {
    if (!control.name.starts_with(k_family_prefix))
        return true;
    if (!control.dialog.starts_with(k_family_prefix))
        return control.holds_focus;
    return !kit_ring_dialog(layer, control.dialog);
}

/// The control the family's ring is drawn around.
///
/// A shown control wins. A control the strip covers is still the focus when
/// nothing shown is. An extension window takes the ring only when that
/// window itself holds the focus: a reported first stop stays in the tree
/// and is not ringed. A shown control of a screen that draws the kit's ring
/// owns the focus, and nothing under it is ringed.
///
/// @param layer the layer
/// @param controls the screen's controls
/// @return the control, or null when the ring is not drawn
AutomationControl*
family_ring_target(const OaLayer& layer, std::vector<AutomationControl>& controls) {
    AutomationControl* covered = nullptr;
    for (AutomationControl& control : controls) {
        if (!control.focused)
            continue;
        if (!takes_family_ring(layer, control)) {
            if (!control.hidden && control.name.starts_with(k_family_prefix))
                return nullptr;
            continue;
        }
        if (!control.window.empty() && !control.package_window && !control.holds_focus)
            continue;
        if (control.hidden) {
            if (covered == nullptr)
                covered = &control;
            continue;
        }
        return &control;
    }
    return covered;
}

/// Where the canvas lies in the window, for a control that is not already
/// placed in window pixels.
///
/// @param placement the window
/// @return the map; an identity map when the renderer presents no picture
FamilyWindowMap window_map(const automation::WindowPlacement& placement) {
    FamilyWindowMap map;
    map.density = placement.density > 0.0F ? placement.density : 1.0F;
    map.identity = true;
    if (placement.renderer == nullptr)
        return map;
    int frame_width = 0;
    int frame_height = 0;
    SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
    if (!SDL_GetRenderLogicalPresentation(placement.renderer, &frame_width, &frame_height, &mode) ||
        mode == SDL_LOGICAL_PRESENTATION_DISABLED || frame_width <= 0 || frame_height <= 0)
        return map;
    float left = 0.0F;
    float top = 0.0F;
    float right = 0.0F;
    float bottom = 0.0F;
    if (!automation::canvas_to_window(placement, 0.0F, 0.0F, left, top) ||
        !automation::canvas_to_window(
            placement,
            static_cast<float>(frame_width),
            static_cast<float>(frame_height),
            right,
            bottom
        ))
        return map;
    map.identity = false;
    map.origin_x = left;
    map.origin_y = top;
    map.scale_x = (right - left) / static_cast<float>(frame_width);
    map.scale_y = (bottom - top) / static_cast<float>(frame_height);
    return map;
}

/// The control's box, in window pixels or on the canvas.
///
/// @param control the control
/// @return its box
FamilyControlBox control_box(const AutomationControl& control) {
    FamilyControlBox box;
    box.window_pixels = control.window_pixels;
    if (control.window_pixels) {
        box.x = control.window_x;
        box.y = control.window_y;
        box.width = control.window_width;
        box.height = control.window_height;
        return box;
    }
    box.x = control.x;
    box.y = control.y;
    box.width = control.width;
    box.height = control.height;
    return box;
}

/// Draws the ring by reading the ground and blending each pixel as the kit does.
///
/// @param renderer the renderer, already drawing in window pixels
/// @param pixels the ring
/// @param ink the ring's colour
/// @param crisp true at a whole scale
/// @return false when the ground cannot be read
bool paint_family_ring(
    SDL_Renderer* renderer, const std::vector<FamilyRingPixel>& pixels, paint::Rgba ink, bool crisp
) {
    int32_t least_x = pixels.front().x;
    int32_t least_y = pixels.front().y;
    int32_t most_x = pixels.front().x;
    int32_t most_y = pixels.front().y;
    for (const FamilyRingPixel& pixel : pixels) {
        least_x = std::min(least_x, pixel.x);
        least_y = std::min(least_y, pixel.y);
        most_x = std::max(most_x, pixel.x);
        most_y = std::max(most_y, pixel.y);
    }
    int output_w = 0;
    int output_h = 0;
    if (!SDL_GetRenderOutputSize(renderer, &output_w, &output_h) || output_w <= 0 || output_h <= 0)
        return false;
    const int left = std::max(least_x, 0);
    const int top = std::max(least_y, 0);
    const int right = std::min(most_x + 1, output_w);
    const int bottom = std::min(most_y + 1, output_h);
    if (left >= right || top >= bottom)
        return false;
    const SDL_Rect rect{left, top, right - left, bottom - top};
    SDL_Surface* ground = SDL_RenderReadPixels(renderer, &rect);
    if (ground == nullptr)
        return false;
    for (const FamilyRingPixel& pixel : pixels) {
        const int column = pixel.x - left;
        const int row = pixel.y - top;
        if (column < 0 || row < 0 || column >= rect.w || row >= rect.h)
            continue;
        uint8_t red = 0;
        uint8_t green = 0;
        uint8_t blue = 0;
        uint8_t alpha = 255;
        if (!SDL_ReadSurfacePixel(ground, column, row, &red, &green, &blue, &alpha))
            continue;
        blend_family_coverage(red, green, blue, ink, pixel.coverage, crisp);
        std::ignore = SDL_WriteSurfacePixel(ground, column, row, red, green, blue, 255);
    }
    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, ground);
    SDL_DestroySurface(ground);
    if (texture == nullptr)
        return false;
    const SDL_FRect destination{
        static_cast<float>(rect.x),
        static_cast<float>(rect.y),
        static_cast<float>(rect.w),
        static_cast<float>(rect.h)
    };
    std::ignore = SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
    std::ignore = SDL_RenderTexture(renderer, texture, nullptr, &destination);
    SDL_DestroyTexture(texture);
    return true;
}

/// Draws the ring with the renderer's blend, one share at a time.
///
/// Used when the ground cannot be read. A full share is opaque. Any other
/// share is that many 255ths of the ring's colour.
///
/// @param renderer the renderer, already drawing in window pixels
/// @param pixels the ring
/// @param ink the ring's colour
/// @param crisp true at a whole scale
void blend_family_blocks(
    SDL_Renderer* renderer, const std::vector<FamilyRingPixel>& pixels, paint::Rgba ink, bool crisp
) {
    std::ignore = SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    std::vector<uint16_t> drawn;
    std::vector<SDL_FRect> blocks;
    for (const FamilyRingPixel& pixel : pixels) {
        if (std::find(drawn.begin(), drawn.end(), pixel.coverage) != drawn.end())
            continue;
        drawn.push_back(pixel.coverage);
        blocks.clear();
        for (const FamilyRingPixel& same : pixels) {
            if (same.coverage != pixel.coverage)
                continue;
            blocks.push_back(
                SDL_FRect{static_cast<float>(same.x), static_cast<float>(same.y), 1.0F, 1.0F}
            );
        }
        uint8_t alpha = 255;
        if (crisp) {
            const uint32_t share = std::min<uint32_t>(pixel.coverage, 256U);
            alpha = share >= 256U ? static_cast<uint8_t>(255)
                                  : static_cast<uint8_t>((share * 255U + 128U) / 256U);
        } else
            alpha = static_cast<uint8_t>(std::min<uint32_t>(pixel.coverage, 255U));
        std::ignore = SDL_SetRenderDrawColor(renderer, ink.r, ink.g, ink.b, alpha);
        std::ignore = SDL_RenderFillRects(renderer, blocks.data(), static_cast<int>(blocks.size()));
    }
}

} // namespace

void OaLayer::mark_family_ring(std::vector<AutomationControl>& controls) const {
    // A button that joins the original screens' order writes its own flag.
    // The family's rule replaces it, so a hidden ring is not reported shown.
    for (AutomationControl& control : controls) {
        if (!takes_family_ring(*this, control) || !control.name.starts_with(k_family_prefix))
            continue;
        control.focus_shown = false;
    }
    if (!family_ring_shown_)
        return;
    if (AutomationControl* target = family_ring_target(*this, controls))
        target->focus_shown = true;
}

namespace {

/// The pixel that holds a pointer coordinate, counted as a screen counts it.
///
/// The Boneyards toolkit, whose arrows follow its own record of the ring,
/// truncates the coordinate. Rounding here instead would let a move of less
/// than a pixel at a scaled window hide the ring while the toolkit keeps its
/// ring keys, or keep the ring while the toolkit drops them.
///
/// @param coordinate a column or row in the coordinates the screen is given
/// @return the pixel's column or row
int32_t family_pixel(float coordinate) noexcept {
    return static_cast<int32_t>(coordinate);
}

} // namespace

void OaLayer::present_family_ring() noexcept {
    // Hidden, and nothing this frame asked for it, and Always show focus is
    // off: a screen that opens later is seen when the ring is next shown.
    if (!family_ring_shown_ && !family_tabbed_ && !always_show_focus())
        return;
    SDL_Renderer* renderer = host_renderer();
    if (renderer == nullptr) {
        // No frame will draw it. Drop the ask so a later open is not kept shown.
        family_tabbed_ = false;
        return;
    }
    try {
        std::vector<AutomationControl> controls;
        if (game_.automation_controls != nullptr)
            game_.automation_controls(game_.context, controls);
        FamilyPlace place;
        if (game_.screen_name != nullptr)
            place.screen = game_.screen_name(game_.context);
        place.dialogs = automation::dialog_names(controls);
        // A page of the in-game panel is no dialog of the tree: a quick key
        // that turns the page (O for Options) must hide the ring as well.
        if (in_match() && game_.match_panel_page != nullptr)
            place.panel = game_.match_panel_page(game_.context);
        for (const AutomationControl& control : controls) {
            if (control.window.empty() || control.package_window)
                continue;
            if (std::find(place.windows.begin(), place.windows.end(), control.window) ==
                place.windows.end())
                place.windows.push_back(control.window);
        }
        // A newly shown screen, dialog, panel page or extension window hides
        // the ring. Always show focus shows it on that new place. A key that
        // just asked for the ring shows it there too.
        bool show = family_ring_shown_;
        if (always_show_focus()) {
            if (!family_place_known_ || place != family_place_)
                show = true;
        } else if (family_place_known_ && place != family_place_ && !family_tabbed_)
            show = false;
        family_ring_shown_ = show;
        family_tabbed_ = false;
        if (show) {
            family_place_ = place;
            family_place_known_ = true;
        }
        if (!show)
            return;
        const AutomationControl* focused = family_ring_target(*this, controls);
        if (focused == nullptr)
            return;
        int32_t left = 0;
        int32_t top = 0;
        int32_t width = 0;
        int32_t height = 0;
        automation::WindowPlacement placed;
        if (engine_.window_placement == nullptr ||
            !engine_.window_placement(engine_.context, placed))
            return;
        if (!control_window_rect(
                control_box(*focused), window_map(placed), left, top, width, height
            ))
            return;
        const int32_t percent = screen_scale_percent();
        const std::vector<FamilyRingPixel> pixels =
            family_ring_pixels(left, top, width, height, percent, *game_.tones);
        if (pixels.empty())
            return;
        const bool crisp = percent > 0 && percent % 100 == 0;
        const paint::Rgba ink = kit::colour::focus.in(*game_.tones);
        const RenderState kept(renderer);
        kept.use_window_pixels();
        if (!paint_family_ring(renderer, pixels, ink, crisp))
            blend_family_blocks(renderer, pixels, ink, crisp);
    } catch (const std::exception&) {
        // A ring that cannot be placed is left undrawn. The frame stays as it was.
    }
}

void OaLayer::note_family_opened() noexcept {
    // A Tab in this same key already asked for the ring. The in-game menu's
    // Tab is also the console's options key, which opens that menu again and
    // notes the open after the Tab. The ask stands. Any other open hides the
    // ring unless Always show focus is on.
    if (!family_tabbed_) {
        family_ring_shown_ = always_show_focus();
        family_walked_ = false;
    }
    family_pointer_known_ = true;
    const layout::Point pointer =
        engine_.pointer != nullptr ? engine_.pointer(engine_.context) : layout::Point{};
    family_pointer_x_ = pointer.x;
    family_pointer_y_ = pointer.y;
}

void OaLayer::note_family_tab() noexcept {
    family_ring_shown_ = true;
    family_tabbed_ = true;
    family_walked_ = true;
}

void OaLayer::note_family_return() noexcept {
    family_ring_shown_ = false;
}

void OaLayer::note_menu_keyboard_stop(std::string_view screen) {
    menu_keyboard_stop_.assign(screen.begin(), screen.end());
}

bool OaLayer::menu_keyboard_stop_is(std::string_view screen) const noexcept {
    return menu_keyboard_stop_ == screen;
}

void OaLayer::note_family_pointer(float x, float y) noexcept {
    const int32_t column = family_pixel(x);
    const int32_t row = family_pixel(y);
    if (!family_pointer_known_) {
        family_pointer_known_ = true;
        family_pointer_x_ = column;
        family_pointer_y_ = row;
        return;
    }
    if (column == family_pointer_x_ && row == family_pointer_y_)
        return;
    family_pointer_x_ = column;
    family_pointer_y_ = row;
    family_ring_shown_ = false;
    family_walked_ = false;
}

void OaLayer::present_mcp_badge() noexcept {
    if (engine_.connection_badge == nullptr)
        return;
    const std::string_view label = engine_.connection_badge(
        engine_.context, game_says(game_.match_running), game_says(game_.clock_held)
    );
    SDL_Renderer* renderer = host_renderer();
    if (label.empty() || renderer == nullptr)
        return;
    int output_w = 0;
    int output_h = 0;
    if (!SDL_GetRenderOutputSize(renderer, &output_w, &output_h) || output_w <= 0 || output_h <= 0)
        return;
    int scale = output_h / 240;
    if (scale < 1)
        scale = 1;
    if (scale > 6)
        scale = 6;
    const int margin = 4 * scale;
    const int pad = 3 * scale;
    const int lamp = 4 * scale;
    const int gap = 3 * scale;
    const int text_w = badge_text_width(label) * scale;
    const int text_h = 7 * scale;
    const int badge_w = pad + lamp + gap + text_w + pad;
    const int badge_h = pad + text_h + pad;
    if (badge_w + margin > output_w || badge_h + margin > output_h)
        return;
    const int origin_x = output_w - margin - badge_w;
    const int origin_y = margin;
    const RenderState kept(renderer);
    kept.use_window_pixels();
    std::ignore = SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    std::ignore = SDL_SetRenderDrawColor(renderer, 0xF0, 0xA4, 0x43, SDL_ALPHA_OPAQUE);
    fill_badge(renderer, origin_x, origin_y, badge_w, badge_h);
    std::ignore = SDL_SetRenderDrawColor(renderer, 0x3A, 0x2A, 0x10, SDL_ALPHA_OPAQUE);
    fill_badge(
        renderer, origin_x + scale, origin_y + scale, badge_w - 2 * scale, badge_h - 2 * scale
    );
    std::ignore = SDL_SetRenderDrawColor(renderer, 0xF0, 0xA4, 0x43, SDL_ALPHA_OPAQUE);
    const int lamp_y = origin_y + (badge_h - lamp) / 2;
    fill_badge(renderer, origin_x + pad, lamp_y, lamp, lamp);
    std::ignore = SDL_SetRenderDrawColor(renderer, 0xF6, 0xDC, 0xAE, SDL_ALPHA_OPAQUE);
    draw_badge_text(renderer, label, origin_x + pad + lamp + gap, origin_y + pad, scale);
}

void OaLayer::present(const SDL_FRect* picture_area) {
    if (host_renderer() == nullptr)
        return;
    // A match presented as one frame shows no layer, as its composed frame
    // is the picture of its layers.
    if (in_match()) {
        if (picture_area == nullptr)
            present_match();
        return;
    }
    if (picture_area != nullptr)
        present_front_end(*picture_area);
}

bool OaLayer::draws_presence_badges() noexcept {
    return host_renderer() != nullptr && !in_match() && artless::picture_drawable(app_icon());
}

void OaLayer::present_presence_badges(const LayerView& seen, int output_width, int output_height) {
    if (!draws_presence_badges() || output_width <= 0 || output_height <= 0 ||
        seen.picture_size.x <= 0 || seen.picture_size.y <= 0 || seen.picture.width <= 0 ||
        seen.picture.height <= 0)
        return;
    // The same list the frame uses, so a dialog that hides the frame's badge
    // hides this one too.
    std::vector<PresenceBadge> shown_badges;
    if (game_.presence_badges != nullptr)
        game_.presence_badges(game_.context, shown_badges);
    if (shown_badges.empty())
        return;
    const artless::RgbaPicture icon = app_icon();
    const Gamma shown_gamma = gamma();
    const bool unchanged =
        badges_uploaded_ && same_badges(shown_badges, badges_drawn_) &&
        same_rect(badges_picture_, seen.picture) && badges_picture_size_.x == seen.picture_size.x &&
        badges_picture_size_.y == seen.picture_size.y && badges_icon_width_ == icon.width &&
        badges_icon_height_ == icon.height && badges_gamma_ == shown_gamma.levels;
    if (!unchanged) {
        const auto window_x = [&seen](int32_t column) -> int32_t {
            const int64_t mapped =
                static_cast<int64_t>(seen.picture.x) +
                static_cast<int64_t>(column) * seen.picture.width / seen.picture_size.x;
            return static_cast<int32_t>(mapped);
        };
        const auto window_y = [&seen](int32_t row) -> int32_t {
            const int64_t mapped =
                static_cast<int64_t>(seen.picture.y) +
                static_cast<int64_t>(row) * seen.picture.height / seen.picture_size.y;
            return static_cast<int32_t>(mapped);
        };
        const int32_t window_width = static_cast<int32_t>(output_width);
        const int32_t window_height = static_cast<int32_t>(output_height);
        layout::Rect bounds{};
        const auto cover = [&bounds, window_width, window_height](
                               int32_t left, int32_t top, int32_t right, int32_t bottom
                           ) {
            left = std::max(left, int32_t{0});
            top = std::max(top, int32_t{0});
            right = std::min(right, window_width);
            bottom = std::min(bottom, window_height);
            if (right <= left || bottom <= top)
                return;
            bounds = union_rect(bounds, {left, top, right - left, bottom - top});
        };
        const auto cover_picture = [&](const kit::Rect& part) {
            if (part.width > 0 && part.height > 0)
                cover(
                    window_x(part.x),
                    window_y(part.y),
                    window_x(part.x + part.width),
                    window_y(part.y + part.height)
                );
        };
        for (const PresenceBadge& badge : shown_badges) {
            cover_picture(badge.icon);
            cover_picture(badge.rules_dot);
        }
        if (empty_rect(bounds)) {
            badges_uploaded_ = false;
            return;
        }
        std::vector<uint8_t> rgba(
            static_cast<std::size_t>(bounds.width) * static_cast<std::size_t>(bounds.height) * 4U, 0
        );
        const auto pixel_at = [&rgba, &bounds](int32_t x, int32_t y) -> uint8_t* {
            if (x < bounds.x || y < bounds.y || x >= bounds.x + bounds.width ||
                y >= bounds.y + bounds.height)
                return nullptr;
            return rgba.data() + (static_cast<std::size_t>(y - bounds.y) *
                                      static_cast<std::size_t>(bounds.width) +
                                  static_cast<std::size_t>(x - bounds.x)) *
                                     4U;
        };
        for (const PresenceBadge& badge : shown_badges) {
            const int32_t left = window_x(badge.icon.x);
            const int32_t top = window_y(badge.icon.y);
            const int32_t right = window_x(badge.icon.x + badge.icon.width);
            const int32_t bottom = window_y(badge.icon.y + badge.icon.height);
            const int32_t badge_width = right - left;
            const int32_t badge_height = bottom - top;
            if (badge_width <= 0 || badge_height <= 0)
                continue;
            paint::Canvas logo = paint::make_canvas(badge_width, badge_height);
            paint::Painter painter(logo);
            painter.draw_rgba(
                icon.pixels,
                static_cast<int>(icon.width),
                static_cast<int>(icon.height),
                paint::Box{0, 0, badge_width, badge_height}
            );
            for (int32_t logo_row = 0; logo_row < badge_height; ++logo_row) {
                for (int32_t logo_column = 0; logo_column < badge_width; ++logo_column) {
                    uint8_t* dest = pixel_at(left + logo_column, top + logo_row);
                    if (dest == nullptr)
                        continue;
                    const uint8_t* from =
                        logo.rgba.data() + (static_cast<std::size_t>(logo_row) *
                                                static_cast<std::size_t>(badge_width) +
                                            static_cast<std::size_t>(logo_column)) *
                                               4U;
                    dest[0] = from[0];
                    dest[1] = from[1];
                    dest[2] = from[2];
                    dest[3] = from[3];
                }
            }
        }
        // Each canvas pixel of the dot fills the window pixels it maps to,
        // nearest, so the ring stays a hard edge at any window size. The
        // four corners of the ring, and of the face inside it, are left out.
        constexpr uint8_t ring_red = 0x0d;
        constexpr uint8_t ring_green = 0x10;
        constexpr uint8_t ring_blue = 0x0e;
        constexpr uint8_t face_red = 0xe2;
        constexpr uint8_t face_green = 0xb2;
        constexpr uint8_t face_blue = 0x3d;
        const auto corner = [](int32_t at, int32_t size) { return at == 0 || at == size - 1; };
        const auto stamp =
            [&](int32_t column, int32_t row, uint8_t red, uint8_t green, uint8_t blue) {
                const int32_t left = window_x(column);
                const int32_t right = window_x(column + 1);
                const int32_t top = window_y(row);
                const int32_t bottom = window_y(row + 1);
                for (int32_t pixel_row = top; pixel_row < bottom; ++pixel_row) {
                    for (int32_t pixel_column = left; pixel_column < right; ++pixel_column) {
                        uint8_t* dest = pixel_at(pixel_column, pixel_row);
                        if (dest == nullptr)
                            continue;
                        dest[0] = red;
                        dest[1] = green;
                        dest[2] = blue;
                        dest[3] = 255U;
                    }
                }
            };
        for (const PresenceBadge& badge : shown_badges) {
            const kit::Rect& ring = badge.rules_dot;
            for (int32_t dot_row = 0; dot_row < ring.height; ++dot_row) {
                for (int32_t dot_column = 0; dot_column < ring.width; ++dot_column) {
                    if (corner(dot_column, ring.width) && corner(dot_row, ring.height))
                        continue;
                    stamp(ring.x + dot_column, ring.y + dot_row, ring_red, ring_green, ring_blue);
                }
            }
            const int32_t face_width = ring.width - 2;
            const int32_t face_height = ring.height - 2;
            for (int32_t dot_row = 0; dot_row < face_height; ++dot_row) {
                for (int32_t dot_column = 0; dot_column < face_width; ++dot_column) {
                    if (corner(dot_column, face_width) && corner(dot_row, face_height))
                        continue;
                    stamp(
                        ring.x + 1 + dot_column,
                        ring.y + 1 + dot_row,
                        face_red,
                        face_green,
                        face_blue
                    );
                }
            }
        }
        correct_gamma(rgba.data(), rgba.size() / 4U, 4);
        const auto limit = texture_limit();
        badge_texture_.ensure(
            host_renderer(),
            SDL_PIXELFORMAT_RGBA32,
            bounds.width,
            bounds.height,
            limit,
            SDL_BLENDMODE_BLEND
        );
        badge_texture_.update(rgba.data(), bounds.width * 4, 4);
        badges_drawn_ = std::move(shown_badges);
        badges_picture_ = seen.picture;
        badges_picture_size_ = seen.picture_size;
        badges_icon_width_ = icon.width;
        badges_icon_height_ = icon.height;
        badges_gamma_ = shown_gamma.levels;
        badge_bounds_ = bounds;
        badges_uploaded_ = true;
    }
    const SDL_FRect at{
        static_cast<float>(badge_bounds_.x),
        static_cast<float>(badge_bounds_.y),
        static_cast<float>(badge_bounds_.width),
        static_cast<float>(badge_bounds_.height)
    };
    badge_texture_.draw(host_renderer(), nullptr, &at);
}

void OaLayer::present_front_end(const SDL_FRect& area) {
    SDL_Renderer* sdl_renderer = host_renderer();
    lay_out_screens();
    const LayerView seen = view();
    if (seen.match)
        front_drawings_.clear();
    if (seen.match || !(area.w > 0.0F) || !(area.h > 0.0F))
        return;
    int output_width = 0;
    int output_height = 0;
    if (!SDL_GetRenderOutputSize(sdl_renderer, &output_width, &output_height) ||
        output_width <= 0 || output_height <= 0)
        return;
    const layout::Rect output{0, 0, output_width, output_height};
    FrontLook look{};
    look.picture_width = seen.picture_size.x;
    look.picture_height = seen.picture_size.y;
    look.area = {area.x, area.y, area.w, area.h};
    layout::Rect bounds{};
    const std::vector<uint32_t> above = backdrops_above(seen);
    uint32_t darkenings = 0;
    // What every screen is drawn in, besides its place and scale.
    const DrawingInputs common = common_drawing_inputs();
    std::vector<KeptDrawing> kept_drawings;
    for (std::size_t index = 0; index < screens_.size(); ++index) {
        const auto& screen = *screens_[index];
        const LayerPlacement placed = shown_placement(screen, seen);
        if (empty_rect(placed.shown) || placed.points_width <= 0 || placed.points_height <= 0)
            continue;
        if (darkens(screen))
            ++darkenings;
        // The part of its place the window shows.
        const layout::Rect window = intersection(placed.shown, output);
        if (empty_rect(window))
            continue;
        // Drawn at its own scale, as large as its place: the view's, or the
        // setup's.
        const int32_t scale_percent = front_scale_of(placed, seen);
        const DrawingInputs inputs =
            screen_drawing_inputs(common, screen, placed, scale_percent, above[index]);
        // A screen whose revision covers what it draws keeps its drawing
        // while the revision and everything else it is drawn from hold;
        // every other screen is drawn again.
        const bool keeps = screen.revision_covers_drawing();
        const uint64_t revision = keeps ? screen.revision() : 0;
        const auto held =
            std::find_if(front_drawings_.begin(), front_drawings_.end(), [&](const auto& drawing) {
                return keeps && drawing.screen == screen.identity() &&
                       drawing.revision == revision && drawing.inputs == inputs;
            });
        KeptDrawing drawing{};
        if (held != front_drawings_.end()) {
            drawing = *held;
        } else {
            LayerDrawing drawn = draw_screen(screen, placed, scale_percent);
            // Of a screen that is not opaque, only the part that holds what
            // it drew: the rest is clear.
            drawing.drawn_part = drawn_bounds(drawn);
            darken(drawn.picture, game_.tones->backdrop, above[index], kit::menu_backdrop_opacity);
            drawing.screen = screen.identity();
            drawing.revision = revision;
            drawing.inputs = inputs;
            drawing.drawn = std::make_shared<const LayerDrawing>(std::move(drawn));
            drawing.drawing = ++front_drawing_count_;
        }
        if (keeps)
            kept_drawings.push_back(drawing);
        FrontPiece piece{};
        piece.shown = placed.shown;
        piece.window = intersection(
            window,
            {placed.shown.x + drawing.drawn_part.x,
             placed.shown.y + drawing.drawn_part.y,
             drawing.drawn_part.width,
             drawing.drawn_part.height}
        );
        if (empty_rect(piece.window))
            continue;
        piece.drawn = std::move(drawing.drawn);
        piece.drawing = drawing.drawing;
        bounds = union_rect(bounds, piece.window);
        look.pieces.push_back(std::move(piece));
    }
    front_drawings_ = std::move(kept_drawings);
    // In the window's own pixels, not through the picture's logical
    // presentation; everything is put back for the cursor and the next frame.
    const RenderState kept(sdl_renderer);
    kept.use_window_pixels();
    // Under a modal screen with a backdrop the whole window darkens: the
    // picture is darkened in the frame (darken_front_end), and the window
    // outside it, where SDL clears to black, takes black darkened as often.
    if (darkenings > 0) {
        artless::Surface black;
        black.width = 1;
        black.height = 1;
        black.rgb.assign(3U, 0);
        darken(black, game_.tones->backdrop, darkenings, kit::menu_backdrop_opacity);
        correct_gamma(black.rgb.data(), 1U, 3);
        std::vector<SDL_FRect> bars;
        const auto bar = [&bars](int32_t x, int32_t y, int32_t width, int32_t height) {
            if (width > 0 && height > 0)
                bars.push_back(
                    {static_cast<float>(x),
                     static_cast<float>(y),
                     static_cast<float>(width),
                     static_cast<float>(height)}
                );
        };
        const layout::Rect& picture = seen.picture;
        bar(0, 0, output_width, picture.y);
        bar(
            0, picture.y + picture.height, output_width, output_height - picture.y - picture.height
        );
        bar(0, picture.y, picture.x, picture.height);
        bar(picture.x + picture.width,
            picture.y,
            output_width - picture.x - picture.width,
            picture.height);
        if (!bars.empty()) {
            SDL_SetRenderDrawBlendMode(sdl_renderer, SDL_BLENDMODE_NONE);
            SDL_SetRenderDrawColor(
                sdl_renderer, black.rgb[0], black.rgb[1], black.rgb[2], SDL_ALPHA_OPAQUE
            );
            SDL_RenderFillRects(sdl_renderer, bars.data(), static_cast<int>(bars.size()));
        }
    }
    // Under the screens, so an open card covers the badge it describes.
    present_presence_badges(seen, output_width, output_height);
    if (look.pieces.empty())
        return;
    const auto limit = texture_limit();
    const bool made = texture_.ensure(
        sdl_renderer,
        SDL_PIXELFORMAT_RGBA32,
        bounds.width,
        bounds.height,
        limit,
        SDL_BLENDMODE_BLEND
    );
    const auto same_look = [&look](const FrontLook& held) {
        if (held.picture_width != look.picture_width ||
            held.picture_height != look.picture_height || held.area != look.area ||
            held.pieces.size() != look.pieces.size())
            return false;
        for (std::size_t index = 0; index < held.pieces.size(); ++index) {
            const auto& was = held.pieces[index];
            const auto& now = look.pieces[index];
            if (!same_rect(was.window, now.window) || !same_rect(was.shown, now.shown))
                return false;
            // A drawing kept from before is the one uploaded; one drawn
            // again is compared pixel by pixel.
            if (was.drawing != now.drawing && !same_drawing(*was.drawn, *now.drawn))
                return false;
        }
        return true;
    };
    if (made || !front_uploaded_ || !same_look(*front_uploaded_) ||
        !same_rect(front_bounds_, bounds) || uploaded_gamma_ != gamma().levels) {
        std::vector<uint8_t> rgba(
            static_cast<std::size_t>(bounds.width) * static_cast<std::size_t>(bounds.height) * 4U, 0
        );
        // Each piece's pixels as drawn, one window pixel each, bottom first:
        // an opaque screen's copied, fully opaque; one that is not opaque
        // laid over what is already there (src over, straight colours).
        for (const auto& piece : look.pieces) {
            const artless::Surface& drawn = piece.drawn->picture;
            const bool laid = !piece.drawn->opacity.empty();
            const int32_t first_column = piece.window.x - piece.shown.x;
            for (int32_t row = 0; row < piece.window.height; ++row) {
                const auto source_row =
                    static_cast<std::size_t>(piece.window.y + row - piece.shown.y);
                const std::size_t first =
                    source_row * drawn.width + static_cast<std::size_t>(first_column);
                const auto* from = drawn.rgb.data() + first * 3U;
                auto* to =
                    rgba.data() + (static_cast<std::size_t>(piece.window.y + row - bounds.y) *
                                       static_cast<std::size_t>(bounds.width) +
                                   static_cast<std::size_t>(piece.window.x - bounds.x)) *
                                      4U;
                if (laid) {
                    const uint8_t* opacity = piece.drawn->opacity.data() + first;
                    for (int32_t column = 0; column < piece.window.width; ++column) {
                        lay_over_layer(to, from, opacity[column]);
                        from += 3;
                        to += 4;
                    }
                    continue;
                }
                for (int32_t column = 0; column < piece.window.width; ++column) {
                    to[0] = from[0];
                    to[1] = from[1];
                    to[2] = from[2];
                    to[3] = 255U;
                    from += 3;
                    to += 4;
                }
            }
        }
        // At the display gamma, as the picture under it is uploaded.
        correct_gamma(rgba.data(), rgba.size() / 4U, 4);
        texture_.update(rgba.data(), bounds.width * 4, 4);
        front_uploaded_ = std::move(look);
        front_bounds_ = bounds;
        uploaded_ = false;
        uploaded_gamma_ = gamma().levels;
    }
    const SDL_FRect at{
        static_cast<float>(bounds.x),
        static_cast<float>(bounds.y),
        static_cast<float>(bounds.width),
        static_cast<float>(bounds.height)
    };
    texture_.draw(sdl_renderer, nullptr, &at);
}

bool OaLayer::match_button_shown() const {
    return game_says(game_.game_menu_shown) && shared_fonts() != nullptr &&
           !empty_rect(match_button_rect());
}

bool OaLayer::match_fits_safe_area() const {
    return engine_says(engine_.touch_controls_active) && engine_says(engine_.touch_phone_class);
}

layout::Rect OaLayer::match_safe_area(const layout::MatchLayout& match_layout) noexcept {
    return window_placement::match_safe_area(match_layout);
}

std::string_view OaLayer::match_button_words() {
    return oa::data::languages::interface_text(kMatchButtonWords);
}

layout::Rect OaLayer::match_button_rect() const {
    if (game_.match_button_place == nullptr || !game_says(game_.game_menu_shown))
        return {};
    return game_.match_button_place(game_.context, match_fits_safe_area());
}

LayerDrawing OaLayer::match_button_drawing(settings::ButtonLook look, bool darkened) const {
    const std::string_view caption = match_button_words();
    const bool pressed = look == settings::ButtonLook::pressed;
    LayerDrawing face;
    // Its pixels, and clear where no part of it is drawn.
    const auto take = [&face](uint32_t width, uint32_t height, const std::vector<uint8_t>& rgba) {
        const std::size_t pixels = static_cast<std::size_t>(width) * height;
        face.picture.width = width;
        face.picture.height = height;
        face.picture.rgb.resize(pixels * 3U);
        face.opacity.resize(pixels);
        for (std::size_t pixel = 0; pixel < pixels && pixel * 4U + 3U < rgba.size(); ++pixel) {
            face.picture.rgb[pixel * 3U] = rgba[pixel * 4U];
            face.picture.rgb[pixel * 3U + 1U] = rgba[pixel * 4U + 1U];
            face.picture.rgb[pixel * 3U + 2U] = rgba[pixel * 4U + 2U];
            face.opacity[pixel] = rgba[pixel * 4U + 3U];
        }
    };
    if (game_.match_button_face != nullptr) {
        const MatchButtonFace drawn =
            game_.match_button_face(game_.context, MatchButtonLook{caption, pressed});
        take(drawn.width, drawn.height, drawn.rgba);
    } else if (const layout::Rect square = match_button_rect(); square.width == square.height) {
        // A square place holds the icon alone, as the main menu wears it.
        // Painted on clear, so its soft edge keeps its own colours.
        const int32_t side = square.width;
        paint::Canvas painted = paint::make_canvas(side, side);
        paint::Painter painter(painted);
        kit::Canvas canvas;
        canvas.smooth.painter = &painter;
        canvas.tones = game_.tones;
        if (const oa::app::WindowIcon* shipped = front_buttons_.icons.icon_for(false, side))
            canvas.icon = {shipped->width, shipped->height, shipped->pixels};
        kit::draw_menu_icon_button(
            canvas, side, static_cast<kit::OaButtonState>(look), false, kit::OaButtonMark{}
        );
        take(static_cast<uint32_t>(side), static_cast<uint32_t>(side), painted.rgba);
    } else {
        // The kit's button, at the whole scale that draws it about as high
        // as a button of the kit in the room the menu leaves.
        const layout::Rect room = match_button_rect();
        const int32_t scale =
            std::max(room.height / kit::compact_metrics.button_height, int32_t{1});
        const kit::Rect area{0, 0, room.width / scale, room.height / scale};
        kit::ButtonLook button;
        button.caption = std::string(caption);
        button.hovered = look != settings::ButtonLook::idle;
        button.held = pressed;
        face = clear_drawing(
            area.width,
            area.height,
            scale * 100,
            screen_fonts(),
            nullptr,
            app_icon(),
            *game_.tones,
            [&](const kit::Canvas& canvas) { kit::draw_button(canvas, area, button); }
        );
    }
    if (darkened && !face.picture.rgb.empty())
        artless::blend_source_rect(
            face.picture,
            {0, 0, 1},
            {0,
             0,
             static_cast<int32_t>(face.picture.width),
             static_cast<int32_t>(face.picture.height)},
            kit::rgb(game_.tones->backdrop),
            settings::ingame_backdrop_opacity
        );
    return face;
}

kit::Frame OaLayer::match_gallery(
    const layout::MatchLayout& match_layout, int32_t interface_percent
) noexcept {
    return kit::frame_of(window_placement::match_viewport(match_layout, interface_percent));
}

MatchDialogPlace OaLayer::match_dialog(
    const layout::MatchLayout& match_layout,
    int32_t interface_percent,
    bool fit,
    window_placement::WindowSize size
) noexcept {
    return window_placement::match_window(match_layout, interface_percent, size, fit);
}

void OaLayer::stamp(
    std::vector<uint8_t>& rgba,
    int32_t width,
    int32_t height,
    const artless::Surface& source,
    const layout::Rect& rect,
    std::span<const uint8_t> opacity
) {
    stamp_within(rgba, width, height, source, rect, opacity, {0, 0, width, height});
}

bool OaLayer::refresh_match() {
    const auto button_at = match_button_rect();
    // Settings takes its class from the match's canvas, which a window's
    // new size changes.
    lay_out_screens();
    const LayerView seen = view();
    MatchLook look{};
    if (seen.match_layout != nullptr) {
        look.width = seen.match_layout->width;
        look.height = seen.match_layout->height;
        look.scale = seen.match_layout->scale;
    }
    look.button = {button_at.x, button_at.y, button_at.width, button_at.height};
    // The layer shows while the in-game menu's column shows, the button in it.
    look.button_shown = in_match() && match_button_shown();
    look.button_look = static_cast<uint8_t>(
        button_pressed_ && button_hovered_   ? settings::ButtonLook::pressed
        : button_hovered_ || button_focused_ ? settings::ButtonLook::hovered
                                             : settings::ButtonLook::idle
    );
    look.revision = revision_;
    // A layer that shows nothing lets its screens' drawings go, and is
    // composed whole when it shows again.
    const auto shows_nothing = [this] {
        match_pieces_.clear();
        drawn_.reset();
        return false;
    };
    if (shared_fonts() == nullptr || look.width <= 0 || look.height <= 0 || !seen.match)
        return shows_nothing();

    // Each screen that shows, where, and how many modal screens with a
    // backdrop show above it.
    struct ShownScreen {
        const LayerScreen* screen{};
        LayerPlacement placed{};
        uint32_t darkenings{};
    };

    std::vector<ShownScreen> shown_screens;
    const std::vector<uint32_t> above = backdrops_above(seen);
    for (std::size_t index = 0; index < screens_.size(); ++index) {
        const auto& screen = *screens_[index];
        const LayerPlacement placed = shown_placement(screen, seen);
        if (empty_rect(placed.shown))
            continue;
        shown_screens.push_back({&screen, placed, above[index]});
        look.placed.insert(
            look.placed.end(),
            {placed.shown.x,
             placed.shown.y,
             placed.shown.width,
             placed.shown.height,
             placed.corner_radius}
        );
        look.revisions.push_back(screen.revision());
        look.darkened = look.darkened || darkens(screen);
    }
    // Without the in-game menu's column the layer shows only the screens
    // that are not modal and show over the match as it runs, such as the
    // keys overlay; with neither, it shows nothing.
    if (!look.button_shown && shown_screens.empty())
        return shows_nothing();
    if (drawn_ == look)
        return true;
    const layout::Rect whole{0, 0, look.width, look.height};
    // redraw asks for every screen anew, as a change to a model the screen's
    // revision does not see may change what any of them draws.
    const bool draw_anew = std::exchange(match_redraw_, false);
    // The whole layer is composed the first time, as redraw asks, and at a
    // new size or with the backdrop come or gone, which change every pixel.
    bool composed_whole = draw_anew || !drawn_ || drawn_->width != look.width ||
                          drawn_->height != look.height || drawn_->darkened != look.darkened;

    // Each screen's drawing, at its placement's scale, as large as its place,
    // never drawn at 1x and enlarged: Settings at its own (match_dialog). A
    // screen under a modal screen with a backdrop darkens as the button
    // does. A screen whose revision covers what it draws keeps the drawing
    // it had while that revision and everything else it is drawn from hold.
    const DrawingInputs common = common_drawing_inputs();
    std::vector<MatchPiece> pieces;
    pieces.reserve(shown_screens.size());
    for (const auto& shown : shown_screens) {
        const LayerScreen& screen = *shown.screen;
        const int32_t drawn_percent =
            shown.placed.scale_percent > 0 ? shown.placed.scale_percent : 100;
        MatchPiece piece{};
        piece.screen = screen.identity();
        piece.shown = shown.placed.shown;
        piece.kept = screen.revision_covers_drawing();
        piece.revision = piece.kept ? screen.revision() : 0;
        piece.inputs =
            screen_drawing_inputs(common, screen, shown.placed, drawn_percent, shown.darkenings);
        const auto held =
            std::find_if(match_pieces_.begin(), match_pieces_.end(), [&piece](const auto& was) {
                return was.screen == piece.screen;
            });
        if (!draw_anew && piece.kept && held != match_pieces_.end() && held->kept &&
            held->revision == piece.revision && held->inputs == piece.inputs) {
            piece.drawn = held->drawn;
            piece.drawing = held->drawing;
        } else {
            LayerDrawing drawn = draw_screen(screen, shown.placed, drawn_percent);
            darken(
                drawn.picture,
                game_.tones->backdrop,
                shown.darkenings,
                settings::ingame_backdrop_opacity
            );
            piece.drawn = std::make_shared<const LayerDrawing>(std::move(drawn));
            piece.drawing = ++match_drawing_count_;
        }
        pieces.push_back(std::move(piece));
    }
    // The OA Settings button under Resume, in the in-game menu's own art, at
    // its source size: small enough to draw each time and compare.
    LayerDrawing button_face;
    if (look.button_shown)
        button_face = match_button_drawing(
            static_cast<settings::ButtonLook>(look.button_look), look.darkened
        );
    const layout::Rect button_shown_at = look.button_shown ? button_at : layout::Rect{};

    // What changed since rgba_ was composed: the button, and each screen that
    // came, went, moved or draws something else. The screens both hold must
    // keep their order, or every pixel two of them share may change.
    layout::Rect changed{};
    if (!composed_whole) {
        if (!same_rect(button_shown_at, match_button_at_) ||
            !same_drawing(button_face, match_button_face_))
            changed = union_rect(match_button_at_, button_shown_at);
        const auto find_piece = [](const std::vector<MatchPiece>& among, uint64_t screen) {
            return std::find_if(among.begin(), among.end(), [screen](const auto& piece) {
                return piece.screen == screen;
            });
        };
        std::vector<uint64_t> kept_order;
        for (const MatchPiece& was : match_pieces_)
            if (find_piece(pieces, was.screen) != pieces.end())
                kept_order.push_back(was.screen);
            else
                changed = union_rect(changed, was.shown);
        std::size_t next_kept = 0;
        for (const MatchPiece& now : pieces) {
            const auto was = find_piece(match_pieces_, now.screen);
            if (was == match_pieces_.end()) {
                changed = union_rect(changed, now.shown);
                continue;
            }
            if (next_kept >= kept_order.size() || kept_order[next_kept] != now.screen)
                composed_whole = true;
            ++next_kept;
            if (!same_rect(was->shown, now.shown)) {
                changed = union_rect(changed, union_rect(was->shown, now.shown));
                continue;
            }
            if (was->drawing == now.drawing)
                continue;
            // A drawing as large as its place changes only where its pixels
            // do; one fitted to its place, wherever it shows.
            const bool copied = static_cast<int32_t>(now.drawn->picture.width) == now.shown.width &&
                                static_cast<int32_t>(now.drawn->picture.height) == now.shown.height;
            const layout::Rect part = copied
                                          ? changed_part(*was->drawn, *now.drawn)
                                          : layout::Rect{0, 0, now.shown.width, now.shown.height};
            if (!empty_rect(part))
                changed = union_rect(
                    changed, {now.shown.x + part.x, now.shown.y + part.y, part.width, part.height}
                );
        }
    }
    const auto pixels =
        static_cast<std::size_t>(look.width) * static_cast<std::size_t>(look.height);
    if (rgba_.size() != pixels * 4U) {
        rgba_.assign(pixels * 4U, 0);
        composed_whole = true;
    }
    match_pieces_ = std::move(pieces);
    match_button_face_ = std::move(button_face);
    match_button_at_ = button_shown_at;
    drawn_ = look;
    const layout::Rect part = composed_whole ? whole : intersection(changed, whole);
    if (!empty_rect(part)) {
        compose_match_part(part);
        unuploaded_ = union_rect(unuploaded_, part);
    }
    // The part that is not clear: the whole layer under the backdrop, else
    // the button and the screens.
    bounds_ = look.darkened ? whole : button_shown_at;
    for (const MatchPiece& piece : match_pieces_)
        bounds_ = union_rect(bounds_, piece.shown);
    return true;
}

void OaLayer::compose_match_part(const layout::Rect& part) {
    if (!drawn_)
        return;
    const int32_t width = drawn_->width;
    const int32_t height = drawn_->height;
    const layout::Rect within = intersection(part, {0, 0, width, height});
    if (empty_rect(within))
        return;
    // Under a modal screen with a backdrop the whole layer darkens, the
    // button with it, and the screens go over; otherwise it is clear but for
    // what it shows.
    std::array<uint8_t, 4> ground{};
    if (drawn_->darkened)
        ground = {
            game_.tones->backdrop.r,
            game_.tones->backdrop.g,
            game_.tones->backdrop.b,
            static_cast<uint8_t>(kBackdropAlpha)
        };
    fill_layer_part(rgba_, width, within, ground);
    // The button's face, at its source size, fitted to its place.
    if (!empty_rect(match_button_at_))
        stamp_within(
            rgba_,
            width,
            height,
            match_button_face_.picture,
            match_button_at_,
            match_button_face_.opacity,
            within
        );
    for (const MatchPiece& piece : match_pieces_) {
        // Copied pixel for pixel, one that is not opaque laid over what is
        // already there by its opacity.
        const LayerDrawing& drawn = *piece.drawn;
        const auto& place = piece.shown;
        if (static_cast<int32_t>(drawn.picture.width) == place.width &&
            static_cast<int32_t>(drawn.picture.height) == place.height) {
            copy_onto_layer(rgba_, width, height, drawn, place.x, place.y, within);
        } else {
            // A screen with no scale of its own for a place of another size,
            // as the phone's fitted Settings: drawn at 1x, fitted to it.
            stamp_within(rgba_, width, height, drawn.picture, place, drawn.opacity, within);
        }
    }
}

void OaLayer::compose_match(artless::Surface& frame) {
    if (!refresh_match())
        return;
    const auto width = static_cast<int32_t>(frame.width);
    const auto height = static_cast<int32_t>(frame.height);
    if (!drawn_ || drawn_->width != width || drawn_->height != height)
        return;
    const int32_t first_row = std::max(bounds_.y, 0);
    const int32_t bottom = std::min(bounds_.y + bounds_.height, height);
    const int32_t left = std::max(bounds_.x, 0);
    const int32_t right = std::min(bounds_.x + bounds_.width, width);
    const Gamma shown_gamma = gamma();
    // The icon's soft edge is blended as the main menu's icon is, to the
    // nearest level.
    const layout::Rect icon =
        game_.match_button_face == nullptr ? match_button_at_ : layout::Rect{};
    // As the frontend dialogs' layer goes over the composed frame.
    for (int32_t row = first_row; row < bottom; ++row)
        for (int32_t column = left; column < right; ++column) {
            const unsigned half =
                rect_contains(icon, static_cast<float>(column), static_cast<float>(row)) ? 127U
                                                                                         : 0U;
            const auto pixel = static_cast<std::size_t>(row) * static_cast<std::size_t>(width) +
                               static_cast<std::size_t>(column);
            const auto* source = rgba_.data() + pixel * 4U;
            const unsigned alpha = source[3];
            if (alpha == 0)
                continue;
            auto* target = frame.rgb.data() + pixel * 3U;
            for (std::size_t channel = 0; channel < 3; ++channel) {
                const unsigned shown =
                    shown_gamma.identity ? source[channel] : shown_gamma.levels[source[channel]];
                target[channel] = static_cast<uint8_t>(
                    (shown * alpha + target[channel] * (255U - alpha) + half) / 255U
                );
            }
        }
}

void OaLayer::upload_match_part(const layout::Rect& part) {
    const int32_t width = drawn_->width;
    const render_policy::TexelRect texels{
        static_cast<uint32_t>(part.x),
        static_cast<uint32_t>(part.y),
        static_cast<uint32_t>(part.width),
        static_cast<uint32_t>(part.height)
    };
    const uint8_t* first =
        rgba_.data() + (static_cast<std::size_t>(part.y) * static_cast<std::size_t>(width) +
                        static_cast<std::size_t>(part.x)) *
                           4U;
    if (gamma().identity) {
        texture_.update_rect(first, width * 4, 4, texels);
        return;
    }
    // At the display gamma, as the picture under it is uploaded: the part's
    // rows alone.
    const std::size_t row_bytes = static_cast<std::size_t>(part.width) * 4U;
    std::vector<uint8_t> corrected(row_bytes * static_cast<std::size_t>(part.height));
    for (int32_t row = 0; row < part.height; ++row)
        std::memcpy(
            corrected.data() + static_cast<std::size_t>(row) * row_bytes,
            first + static_cast<std::size_t>(row) * static_cast<std::size_t>(width) * 4U,
            row_bytes
        );
    correct_gamma(corrected.data(), corrected.size() / 4U, 4);
    texture_.update_rect(corrected.data(), static_cast<int>(row_bytes), 4, texels);
}

void OaLayer::present_match() {
    SDL_Renderer* sdl_renderer = host_renderer();
    if (sdl_renderer == nullptr || !refresh_match())
        return;
    const int width = drawn_->width;
    const int height = drawn_->height;
    if (texture_.ensure(
            sdl_renderer,
            SDL_PIXELFORMAT_RGBA32,
            width,
            height,
            texture_limit(),
            SDL_BLENDMODE_BLEND
        ))
        uploaded_ = false;
    // A texture that held the front end's screens holds nothing of the match's.
    if (front_uploaded_) {
        front_uploaded_.reset();
        uploaded_ = false;
    }
    // A new texture or a new gamma takes the whole layer; otherwise only the
    // part composed again since the last upload goes up.
    const layout::Rect whole{0, 0, width, height};
    const Gamma shown_gamma = gamma();
    const layout::Rect part = !uploaded_ || uploaded_gamma_ != shown_gamma.levels
                                  ? whole
                                  : intersection(unuploaded_, whole);
    if (!empty_rect(part))
        upload_match_part(part);
    uploaded_ = true;
    unuploaded_ = {};
    uploaded_gamma_ = shown_gamma.levels;
    const SDL_FRect bounds{
        static_cast<float>(bounds_.x),
        static_cast<float>(bounds_.y),
        static_cast<float>(bounds_.width),
        static_cast<float>(bounds_.height)
    };
    // At the display's pixels with the match's other layers laid out 1:1.
    const SDL_ScaleMode scale_mode = engine_.one_to_one_scale_mode != nullptr
                                         ? engine_.one_to_one_scale_mode(engine_.context)
                                         : SDL_SCALEMODE_NEAREST;
    draw_one_to_one(sdl_renderer, texture_, &bounds, &bounds, scale_mode);
}

void OaLayer::destroy_textures() noexcept {
    front_buttons_.release_textures();
    const bool screens = texture_.tile_count() != 0;
    const bool badges = badge_texture_.tile_count() != 0;
    if (!screens && !badges)
        return;
    if (screens)
        texture_.reset();
    if (badges)
        badge_texture_.reset();
    badges_uploaded_ = false;
    uploaded_ = false;
    front_uploaded_.reset();
}

// ---------------------------------------------------------------------------------------------
// What automation lists of the layer

AutomationControlKind automation_kind(const kit::AutomationEntry& entry) noexcept {
    if (entry.part)
        return entry.kind == kit::ControlKind::buttons ? AutomationControlKind::button
                                                       : AutomationControlKind::check_box;
    switch (entry.kind) {
    case kit::ControlKind::button:
    case kit::ControlKind::link:
    case kit::ControlKind::choice:
        return AutomationControlKind::button;
    case kit::ControlKind::toggle:
    case kit::ControlKind::levels:
    case kit::ControlKind::buttons:
        return AutomationControlKind::label;
    case kit::ControlKind::slider:
    case kit::ControlKind::scroll_bar:
        return AutomationControlKind::slider;
    case kit::ControlKind::tab:
    case kit::ControlKind::list_item:
        return AutomationControlKind::check_box;
    case kit::ControlKind::text_field:
        return AutomationControlKind::text_field;
    case kit::ControlKind::list:
        return AutomationControlKind::list;
    case kit::ControlKind::area:
        // An area that takes nothing is a line a journey reads.
        return entry.enabled || entry.focusable ? AutomationControlKind::area
                                                : AutomationControlKind::label;
    }
    return AutomationControlKind::area;
}

/// Returns the automation role for a kit role the kit chose.
///
/// @param role the kit's role
/// @return the same role on an automation control
AutomationControlRole automation_role(kit::AccessRole role) noexcept {
    switch (role) {
    case kit::AccessRole::unset:
    case kit::AccessRole::none:
        return AutomationControlRole::none;
    case kit::AccessRole::button:
        return AutomationControlRole::button;
    case kit::AccessRole::check_box:
        return AutomationControlRole::check_box;
    case kit::AccessRole::switch_control:
        return AutomationControlRole::switch_control;
    case kit::AccessRole::radio_group:
        return AutomationControlRole::radio_group;
    case kit::AccessRole::radio:
        return AutomationControlRole::radio;
    case kit::AccessRole::tab_list:
        return AutomationControlRole::tab_list;
    case kit::AccessRole::tab:
        return AutomationControlRole::tab;
    case kit::AccessRole::list:
        return AutomationControlRole::list;
    case kit::AccessRole::list_item:
        return AutomationControlRole::list_item;
    case kit::AccessRole::text_field:
        return AutomationControlRole::text_field;
    case kit::AccessRole::search:
        return AutomationControlRole::search;
    case kit::AccessRole::slider:
        return AutomationControlRole::slider;
    case kit::AccessRole::link:
        return AutomationControlRole::link;
    case kit::AccessRole::label:
        return AutomationControlRole::label;
    case kit::AccessRole::group:
        return AutomationControlRole::group;
    }
    return AutomationControlRole::none;
}

OaLayer::MenuButtonWindows OaLayer::menu_button_windows() const {
    const LayerView seen = view();
    const FrontPictureSize picture = front_picture();
    const WindowPlace place =
        window_place(host_renderer(), seen.match, picture.width, picture.height, menu_scaling());
    const auto window_of = [&](const artless::SourceRect& at) {
        return window_rect_of(
            place,
            {static_cast<double>(at.x),
             static_cast<double>(at.y),
             static_cast<double>(at.x) + static_cast<double>(at.width),
             static_cast<double>(at.y) + static_cast<double>(at.height)}
        );
    };
    const FrontButtonPlaces places = front_button_places();
    return {window_of(places.library), window_of(places.settings)};
}

void OaLayer::automation_controls(std::vector<AutomationControl>& controls) const {
    const LayerView seen = view();
    const LayerScreen* modal = top_modal(seen);
    const FrontPictureSize picture = front_picture();
    const WindowPlace place =
        window_place(host_renderer(), seen.match, picture.width, picture.height, menu_scaling());
    // A button of the main menu's picture or the in-game menu's column, with
    // no dialog. Under a modal screen it takes no press.
    const auto add_button = [&](std::string name, std::string text, const layout::Rect& at) {
        AutomationControl button;
        button.name = std::move(name);
        button.kind = AutomationControlKind::button;
        button.text = std::move(text);
        button.visible = true;
        button.enabled = modal == nullptr;
        button.hidden = modal != nullptr;
        place_control(
            button,
            place,
            window_rect_of(
                place,
                {static_cast<double>(at.x),
                 static_cast<double>(at.y),
                 static_cast<double>(at.x + at.width),
                 static_cast<double>(at.y + at.height)}
            )
        );
        controls.push_back(std::move(button));
    };
    // The OA button, on the main menu's picture or in the in-game menu's
    // column. On the main menu it opens the Library, and says how many
    // packages the player has added (mods, map packs, language packs and
    // downloaded expansions) and how many updates wait; the Settings button
    // beside it opens Settings. In the in-game menu the OA Settings button
    // opens Settings, its text its words.
    const std::string button_name = std::string(automation_prefix) + "button";
    if (seen.match) {
        if (match_button_shown())
            add_button(button_name, std::string(match_button_words()), match_button_rect());
    } else if (game_says(game_.front_buttons_shown)) {
        const FrontButtonPlaces places = front_button_places();
        const auto add_front_button =
            [&add_button](std::string name, std::string text, const artless::SourceRect& at) {
                if (at.width > 0 && at.height > 0)
                    add_button(std::move(name), std::move(text), {at.x, at.y, at.width, at.height});
            };
        const kit::OaButtonMark library = engine_.library_mark != nullptr
                                              ? engine_.library_mark(engine_.library_host)
                                              : kit::OaButtonMark{};
        const std::size_t updates = engine_.library_update_count != nullptr
                                        ? engine_.library_update_count(engine_.library_host)
                                        : 0;
        add_front_button(
            button_name,
            library_button_text(
                updates, library.corner == kit::OaButtonCorner::count, library.count
            ),
            places.library
        );
        add_front_button(
            std::string(settings_button_name), std::string(kSettingsButtonText), places.settings
        );
    }
    // The screens that show, from the top, down to the first that takes
    // every input: nothing under it takes any.
    for (auto it = screens_.rbegin(); it != screens_.rend(); ++it) {
        const LayerScreen& screen = **it;
        const LayerPlacement placed = shown_placement(screen, seen);
        if (empty_rect(placed.shown) || placed.points_width <= 0 || placed.points_height <= 0)
            continue;
        const std::string dialog = screen.name() == kGetMapScreen ? std::string()
                                                                  : std::string(automation_prefix) +
                                                                        std::string(screen.name());
        const kit::DisplayList list = screen.display_list();
        const bool covering = screen.modal();
        std::string header_title;
        for (const kit::Item& item : list.items) {
            if (item.role != kit::Role::header)
                continue;
            const auto* header = std::get_if<kit::HeaderLook>(&item.look);
            if (header == nullptr)
                continue;
            // The title the player reads is the header's words and the word
            // after them: OPEN ANNIHILATION SETTINGS, not OPEN ANNIHILATION.
            std::string words = header->title;
            if (!header->second.empty()) {
                if (!words.empty())
                    words += ' ';
                words += header->second;
            }
            if (!words.empty()) {
                header_title = std::move(words);
                break;
            }
        }
        // A composite is one stop. Its name takes that stop's index, and its
        // parts take 1, 2, 3 in the order the composite lists them. A part's
        // dotted name is not in this map, so it is ordered by where it sits.
        std::map<std::string, int32_t> tab_of;
        int32_t next_tab = 1;
        for (const kit::ControlId id : list.tab_order) {
            const kit::Composite* composite = nullptr;
            for (const kit::Composite& candidate : list.composites) {
                if (candidate.id == id)
                    composite = &candidate;
            }
            if (composite != nullptr) {
                if (!composite->name.empty())
                    tab_of.emplace(composite->name, next_tab);
                int32_t part_at = 1;
                for (const kit::ControlId part : composite->parts) {
                    const kit::Control* part_control = kit::control_of(list, part);
                    if (part_control != nullptr && !part_control->name.empty())
                        tab_of.emplace(part_control->name, part_at);
                    ++part_at;
                }
                ++next_tab;
                continue;
            }
            const kit::Control* ordered = kit::control_of(list, id);
            if (ordered != nullptr && !ordered->name.empty())
                tab_of.emplace(ordered->name, next_tab);
            ++next_tab;
        }
        for (const kit::AutomationEntry& entry :
             kit::automation_parts(list, screen.interaction())) {
            AutomationControl control;
            control.name = std::string(automation_prefix) + entry.name;
            control.kind = automation_kind(entry);
            control.dialog = dialog;
            control.visible = entry.shown;
            control.enabled = entry.enabled;
            control.focused = entry.focused;
            control.focus_shown = entry.focused && kit::focus_ring_visible(screen.interaction());
            control.checked = entry.checked;
            control.text = entry.text;
            if (entry.role != kit::AccessRole::unset) {
                control.role = automation_role(entry.role);
                control.role_set = true;
            }
            control.label = entry.label;
            control.description = entry.description;
            control.value_text = entry.value_text;
            control.has_value = entry.has_value;
            control.value = entry.value;
            control.has_range = entry.has_range;
            control.range_least = entry.least;
            control.range_most = entry.most;
            control.step = entry.step;
            control.place = entry.place;
            control.set_size = entry.set_size;
            control.title = header_title;
            if (const auto found = tab_of.find(entry.name); found != tab_of.end())
                control.tab_index = found->second;
            control.chosen = entry.chosen;
            control.pressed = entry.pressed;
            control.expanded = entry.expanded;
            if (entry.live == 1)
                control.live = AutomationLive::polite;
            else if (entry.live == 2)
                control.live = AutomationLive::assertive;
            control.modal = covering;
            // A front-end screen is drawn in the window's own pixels at its
            // place; a match's on its canvas, the in-match Settings at its
            // own scale.
            const Edges edges = screen_edges(
                placed,
                entry.rect,
                placed.scale_percent > 0 ? placed.scale_percent : seen.frame.scale_percent
            );
            place_control(
                control,
                place,
                place.front_end ? window_rect_at(place, edges) : window_rect_of(place, edges)
            );
            controls.push_back(std::move(control));
        }
        if (covering)
            break;
    }
}

std::optional<float> OaLayer::nearest_control(float x, float y, float radius) const {
    if (!(radius >= 0.0F))
        return std::nullopt;
    const LayerView seen = view();
    const LayerScreen* modal = top_modal(seen);
    const FrontPictureSize picture = front_picture();
    const WindowPlace place =
        window_place(host_renderer(), seen.match, picture.width, picture.height, menu_scaling());
    float best = radius;
    bool found = false;
    const auto consider = [&](const LayerScreen& screen) {
        const LayerPlacement placed = shown_placement(screen, seen);
        if (empty_rect(placed.shown) || placed.points_width <= 0 || placed.points_height <= 0)
            return;
        const kit::DisplayList list = screen.display_list();
        const int32_t scale =
            placed.scale_percent > 0 ? placed.scale_percent : seen.frame.scale_percent;
        for (const kit::AutomationEntry& entry :
             kit::automation_parts(list, screen.interaction())) {
            if (!entry.enabled || !entry.shown || entry.rect.width <= 0 || entry.rect.height <= 0)
                continue;
            const Edges edges = screen_edges(placed, entry.rect, scale);
            const layout::Rect window =
                place.front_end ? window_rect_at(place, edges) : window_rect_of(place, edges);
            const float distance = distance_to_edges(x, y, canvas_edges_of(place, window));
            if (distance <= best) {
                best = distance;
                found = true;
            }
        }
    };
    // A modal screen answers for itself alone. Otherwise every screen that
    // shows does, and one that does not show adds nothing.
    if (modal != nullptr)
        consider(*modal);
    else
        for (auto it = screens_.rbegin(); it != screens_.rend(); ++it)
            consider(**it);
    return found ? std::optional<float>{best} : std::nullopt;
}

} // namespace oa::ui::oa_layer
