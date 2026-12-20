// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu's OA buttons (front_buttons.hpp): the Library button, which
// wears a dot while updates wait there, the Settings button beside it, and
// the button that switches the game.

#include "oa/ui/oa_layer/front_buttons.hpp"

#include "oa/ui/oa_layer.hpp"

#include "oa/present/renderer/render_state.hpp"
#include "oa/app/shell/window_icon.hpp"
#include "oa/ui/engine_settings/dialog.hpp"
#include "oa/ui/frontend_renderer/artless.hpp"
#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/paint/painter.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace oa::ui::oa_layer {

using oa::app::decode_rgba_icon;
using oa::app::decode_window_icon;
using oa::app::FrontButtonPlaces;
using oa::app::menu_icon_large_size;
using oa::app::mods_icon_512_png;
using oa::app::mods_icon_png;
using oa::app::RenderState;
using oa::app::ScreenInput;
using oa::app::ScreenInputKind;
using oa::app::settings_icon_512_png;
using oa::app::settings_icon_png;
using oa::app::visible_part;
using oa::app::window_icon_size;
using oa::app::WindowIcon;

namespace settings = oa::ui::engine_settings;
namespace artless = oa::ui::frontend_renderer;
namespace kit = oa::ui::kit;
namespace paint = oa::ui::paint;

namespace {

/// Returns how a main-menu button looks: lit under the pointer, sunk while
/// a press on it is held there, and at rest under a modal screen.
///
/// @param hovered the pointer is over the button
/// @param pressed a press on the button is held
/// @param covered a modal screen of the OA layer shows
/// @return the look
settings::ButtonLook button_look(bool hovered, bool pressed, bool covered) noexcept {
    if (covered || !hovered)
        return settings::ButtonLook::idle;
    return pressed ? settings::ButtonLook::pressed : settings::ButtonLook::hovered;
}

/// Tells whether a point lies in a rectangle.
///
/// @param rect the rectangle, in source pixels
/// @param x the point's column
/// @param y the point's row
/// @return true inside it
bool contains(const artless::SourceRect& rect, int32_t x, int32_t y) {
    return x >= rect.x && y >= rect.y && x < rect.x + rect.width && y < rect.y + rect.height;
}

/// Returns the source pixel an input's pointer is over: on the main menu
/// the pointer is in the picture's pixels.
///
/// @param input the input
/// @param[out] x the pixel's column
/// @param[out] y the pixel's row
void pointer_pixel(const ScreenInput& input, int32_t& x, int32_t& y) {
    x = static_cast<int32_t>(std::floor(input.x));
    y = static_cast<int32_t>(std::floor(input.y));
}

/// One blend of the menu's backdrop, in 256ths, as the picture is darkened.
constexpr uint32_t kBlendOpaque = 256;

/// Copies a rectangle of a picture's red, green and blue.
///
/// @param surface the picture
/// @param rect the rectangle, in the picture's pixels
/// @param[out] out the copy, three bytes a pixel
/// @return false when the rectangle does not lie on the picture
bool copy_rgb(
    const artless::Surface& surface, const artless::SourceRect& rect, std::vector<uint8_t>& out
) {
    if (rect.width <= 0 || rect.height <= 0 || rect.x < 0 || rect.y < 0)
        return false;
    const int64_t columns = surface.width;
    const int64_t rows = surface.height;
    if (int64_t{rect.x} + rect.width > columns || int64_t{rect.y} + rect.height > rows)
        return false;
    if (surface.rgb.size() < static_cast<std::size_t>(columns * rows) * 3U)
        return false;
    out.resize(static_cast<std::size_t>(rect.width) * static_cast<std::size_t>(rect.height) * 3U);
    for (int32_t row = 0; row < rect.height; ++row) {
        const uint8_t* from =
            surface.rgb.data() + (static_cast<std::size_t>(rect.y + row) * surface.width +
                                  static_cast<std::size_t>(rect.x)) *
                                     3U;
        std::memcpy(
            out.data() + static_cast<std::size_t>(row) * static_cast<std::size_t>(rect.width) * 3U,
            from,
            static_cast<std::size_t>(rect.width) * 3U
        );
    }
    return true;
}

/// Darkens one pixel as many times as the menu's picture is darkened.
///
/// @param[in,out] rgb red, green and blue
/// @param passes how many times
void darken_channels(uint8_t* rgb, uint32_t passes) noexcept {
    const auto backdrop = kit::rgb(kit::colour::backdrop);
    const uint32_t share = std::min(kit::menu_backdrop_opacity, kBlendOpaque);
    const uint32_t keep = kBlendOpaque - share;
    constexpr uint32_t half = kBlendOpaque / 2;
    std::array<uint32_t, 3> painted{};
    for (std::size_t channel = 0; channel < painted.size(); ++channel)
        painted[channel] = uint32_t{backdrop[channel]} * share + half;
    for (uint32_t pass = 0; pass < passes; ++pass) {
        for (std::size_t channel = 0; channel < painted.size(); ++channel)
            rgb[channel] = static_cast<uint8_t>(
                (uint32_t{rgb[channel]} * keep + painted[channel]) / kBlendOpaque
            );
    }
}

/// Tells whether two badges are the same.
///
/// @param first a badge
/// @param second another
/// @return true when every field matches
bool same_mark(const kit::OaButtonMark& first, const kit::OaButtonMark& second) noexcept {
    return first.dot == second.dot && first.corner == second.corner &&
           first.count == second.count && first.turn == second.turn;
}

/// Folds the display gamma's table, so a texture built for another gamma is
/// built again.
///
/// @param table the table
/// @return the fold
uint32_t gamma_fold(const std::array<uint8_t, 256>& table) noexcept {
    uint32_t fold = 2166136261u;
    for (const uint8_t channel : table)
        fold = (fold ^ channel) * 16777619u;
    return fold;
}

/// Tells whether the frame still holds the button that was drawn, darkened
/// as the menu is.
///
/// @param frame the frame's red, green and blue
/// @param frame_width the frame's width
/// @param frame_height the frame's height
/// @param at where the button was drawn, in source pixels
/// @param drawn the button's pixels, before the darkening
/// @param passes how many times the frame was darkened
/// @return true when every pixel still matches
bool frame_holds_button(
    const std::vector<uint8_t>& frame,
    uint32_t frame_width,
    uint32_t frame_height,
    const artless::SourceRect& at,
    const std::vector<uint8_t>& drawn,
    uint32_t passes
) {
    if (at.width <= 0 || at.height <= 0 || at.x < 0 || at.y < 0)
        return false;
    if (static_cast<uint32_t>(at.x) + static_cast<uint32_t>(at.width) > frame_width ||
        static_cast<uint32_t>(at.y) + static_cast<uint32_t>(at.height) > frame_height)
        return false;
    const std::size_t count =
        static_cast<std::size_t>(at.width) * static_cast<std::size_t>(at.height);
    if (drawn.size() != count * 3U ||
        frame.size() < static_cast<std::size_t>(frame_width) * frame_height * 3U)
        return false;
    for (int32_t row = 0; row < at.height; ++row) {
        for (int32_t column = 0; column < at.width; ++column) {
            const std::size_t kept_at =
                (static_cast<std::size_t>(row) * static_cast<std::size_t>(at.width) +
                 static_cast<std::size_t>(column)) *
                3U;
            uint8_t expected[3] = {drawn[kept_at], drawn[kept_at + 1], drawn[kept_at + 2]};
            darken_channels(expected, passes);
            const uint8_t* pixel =
                frame.data() + (static_cast<std::size_t>(at.y + row) * frame_width +
                                static_cast<std::size_t>(at.x + column)) *
                                   3U;
            if (pixel[0] != expected[0] || pixel[1] != expected[1] || pixel[2] != expected[2])
                return false;
        }
    }
    return true;
}

/// Puts the menu back where a button was drawn.
///
/// @param[in,out] frame the frame's red, green and blue
/// @param frame_width the frame's width
/// @param at where the button was drawn, in source pixels
/// @param under the menu under the button, before the darkening
/// @param passes how many times the frame was darkened
void restore_under_button(
    std::vector<uint8_t>& frame,
    uint32_t frame_width,
    const artless::SourceRect& at,
    const std::vector<uint8_t>& under,
    uint32_t passes
) {
    for (int32_t row = 0; row < at.height; ++row) {
        for (int32_t column = 0; column < at.width; ++column) {
            const std::size_t kept_at =
                (static_cast<std::size_t>(row) * static_cast<std::size_t>(at.width) +
                 static_cast<std::size_t>(column)) *
                3U;
            uint8_t restored[3] = {under[kept_at], under[kept_at + 1], under[kept_at + 2]};
            darken_channels(restored, passes);
            uint8_t* pixel = frame.data() + (static_cast<std::size_t>(at.y + row) * frame_width +
                                             static_cast<std::size_t>(at.x + column)) *
                                                3U;
            pixel[0] = restored[0];
            pixel[1] = restored[1];
            pixel[2] = restored[2];
        }
    }
}

} // namespace

FrontButtons::~FrontButtons() {
    release_textures();
}

const WindowIcon* FrontButtons::icon_for(bool mods, int32_t side) {
    std::optional<WindowIcon>& large = mods ? mods_large : settings_large;
    bool& large_missing = mods ? mods_large_missing : settings_large_missing;
    if (side > static_cast<int32_t>(window_icon_size) && !large_missing) {
        if (!large) {
            WindowIcon decoded;
            std::string error;
            const std::span<const uint8_t> png =
                mods ? mods_icon_512_png() : settings_icon_512_png();
            if (!decode_rgba_icon(png, decoded, error) || decoded.width < menu_icon_large_size ||
                decoded.height < menu_icon_large_size || decoded.pixels.empty()) {
                large.reset();
                large_missing = true;
                std::cerr << "open-annihilation: the " << (mods ? "mods" : "settings")
                          << " icon at 512 pixels is missing"
                          << (error.empty() ? std::string{} : ": " + error) << '\n';
            } else {
                large = std::move(decoded);
            }
        }
        if (large)
            return &*large;
    }
    std::optional<WindowIcon>& square = mods ? mods_square : settings_square;
    bool& square_missing = mods ? mods_square_missing : settings_square_missing;
    if (!square && !square_missing) {
        WindowIcon decoded;
        std::string error;
        const std::span<const uint8_t> png = mods ? mods_icon_png() : settings_icon_png();
        if (!decode_window_icon(png, decoded, error) || decoded.pixels.empty()) {
            square.reset();
            square_missing = true;
            std::cerr << "open-annihilation: the " << (mods ? "mods" : "settings")
                      << " icon is missing" << (error.empty() ? std::string{} : ": " + error)
                      << '\n';
        } else {
            square = std::move(decoded);
        }
    }
    return square ? &*square : nullptr;
}

bool FrontButtons::shown() const {
    return layer_.game_says(layer_.game_.front_buttons_shown);
}

artless::RgbaPicture FrontButtons::mods_icon() {
    if (!mods_picture && !mods_picture_missing) {
        WindowIcon decoded;
        std::string error;
        if (decode_window_icon(mods_icon_png(), decoded, error))
            mods_picture = visible_part(decoded);
        if (!mods_picture || mods_picture->pixels.empty()) {
            mods_picture.reset();
            mods_picture_missing = true;
            std::cerr << "open-annihilation: the mods icon is missing"
                      << (error.empty() ? std::string{} : ": " + error) << '\n';
        }
    }
    if (!mods_picture)
        return {};
    return {mods_picture->width, mods_picture->height, mods_picture->pixels};
}

FrontButtonAnswer FrontButtons::take_input(const ScreenInput& input) {
    // Under a modal screen of the OA layer the buttons see no input: the
    // layer takes it first.
    if (layer_.modal_shown(false) || !shown()) {
        button_hovered = false;
        button_pressed = false;
        settings_hovered = false;
        settings_pressed = false;
        switch_hovered = false;
        switch_pressed = false;
        return FrontButtonAnswer::none;
    }
    if (input.kind == ScreenInputKind::key_down) {
        const auto* settings_action =
            oa::ui::key_bindings::fired_action(layer_.action_events(), "ui.settings");
        if (settings_action != nullptr &&
            settings_action->phase == oa::ui::key_bindings::Phase::pressed)
            return FrontButtonAnswer::open_settings;
    }
    int32_t x = 0;
    int32_t y = 0;
    pointer_pixel(input, x, y);
    const FrontButtonPlaces places = layer_.front_button_places();
    const bool over_library = contains(places.library, x, y);
    const bool over_settings = contains(places.settings, x, y);
    const bool over_switch = contains(places.game_switch, x, y);
    switch (input.kind) {
    case ScreenInputKind::pointer_move:
        button_hovered = over_library;
        settings_hovered = over_settings;
        switch_hovered = over_switch;
        return FrontButtonAnswer::none;
    case ScreenInputKind::pointer_down:
        button_hovered = over_library;
        settings_hovered = over_settings;
        switch_hovered = over_switch;
        if (input.button != SDL_BUTTON_LEFT || (!over_library && !over_settings && !over_switch))
            return FrontButtonAnswer::none;
        button_pressed = over_library;
        settings_pressed = over_settings;
        switch_pressed = over_switch;
        return FrontButtonAnswer::taken;
    case ScreenInputKind::pointer_up: {
        button_hovered = over_library;
        settings_hovered = over_settings;
        switch_hovered = over_switch;
        if (input.button != SDL_BUTTON_LEFT ||
            (!button_pressed && !settings_pressed && !switch_pressed))
            return FrontButtonAnswer::none;
        // Both medallions open Games, but the release must land on the
        // same one that received the press.
        const bool opens_library =
            (button_pressed && over_library) || (switch_pressed && over_switch);
        const bool opens_settings = settings_pressed && over_settings;
        switch_pressed = false;
        button_pressed = false;
        settings_pressed = false;
        if (opens_library)
            return FrontButtonAnswer::open_library;
        return opens_settings ? FrontButtonAnswer::open_settings : FrontButtonAnswer::taken;
    }
    default:
        return FrontButtonAnswer::none;
    }
}

void FrontButtons::draw(artless::Surface* surface) {
    if (surface == nullptr || !shown()) {
        forget_button_pixels();
        return;
    }
    artless::Surface& picture = *surface;
    const FrontButtonPlaces places = layer_.front_button_places();
    const artless::SourceRect& rect = places.library;
    const artless::SourceRect& beside = places.settings;
    keep_button_under(picture, rect, beside);
    const kit::OaButtonMark library_badge =
        layer_.engine_.library_mark != nullptr ? layer_.engine_.library_mark(layer_.engine_.context)
                                               : kit::OaButtonMark{};
    const bool covered = layer_.modal_shown(false);
    const auto library_state =
        static_cast<kit::OaButtonState>(button_look(button_hovered, button_pressed, covered));
    const auto settings_state =
        static_cast<kit::OaButtonState>(button_look(settings_hovered, settings_pressed, covered));
    // The dot stays in the top right while updates can be installed. The
    // bottom right is the package count, or the spinner while it is not final.
    // The icon itself, from the shipped square, at this picture's size: no
    // panel and no bevel, clear corners left as the menu. A larger window
    // draws that icon again from a source at least that large
    // (replace_scaled). A window the size of this picture shows this
    // draw, so nothing is painted over it.
    const auto draw_icon = [&](const artless::SourceRect& at,
                               bool mods,
                               kit::OaButtonState state,
                               const kit::OaButtonMark& mark) {
        artless::RgbaPicture shape;
        if (const WindowIcon* icon = icon_for(mods, at.width))
            shape = {icon->width, icon->height, icon->pixels};
        kit::draw_menu_icon_button(
            {&picture, {at.x, at.y, 1}, layer_.shared_fonts(), shape}, at.width, state, false, mark
        );
    };
    draw_icon(rect, true, library_state, library_badge);
    // The Settings button wears neither the dot nor the package count.
    draw_icon(beside, false, settings_state, {});
    const artless::SourceRect& game = places.game_switch;
    if (game.width > 0) {
        const kit::Canvas canvas{&picture, {game.x, game.y, 1}, layer_.shared_fonts(), {}};
        const kit::Rect face{0, 0, game.width, game.height};
        const bool hovered = switch_hovered && !covered;
        const auto colour =
            hovered ? (switch_pressed ? kit::colour::accent_held : kit::colour::accent_light)
                    : kit::colour::accent;
        kit::fill_round_rect(canvas, face, game.width / 2, colour);
        if (layer_.engine_.game_switch_label != nullptr)
            kit::box_text(
                canvas,
                kit::FontRole::regular,
                layer_.engine_.game_switch_label(layer_.engine_.context),
                face,
                kit::Align::centre,
                kit::colour::on_accent
            );
    }
    keep_button_drawn(picture, library_state, library_badge, settings_state);
}

void FrontButtons::forget_button_pixels() noexcept {
    library_pixels.kept = false;
    settings_pixels.kept = false;
    library_pixels.under.clear();
    library_pixels.drawn.clear();
    settings_pixels.under.clear();
    settings_pixels.drawn.clear();
}

void FrontButtons::keep_button_under(
    const artless::Surface& surface, artless::SourceRect library, artless::SourceRect settings
) {
    library_pixels.kept = false;
    settings_pixels.kept = false;
    library_pixels.at = library;
    settings_pixels.at = settings;
    if (!copy_rgb(surface, library, library_pixels.under))
        library_pixels.under.clear();
    if (!copy_rgb(surface, settings, settings_pixels.under))
        settings_pixels.under.clear();
}

void FrontButtons::keep_button_drawn(
    const artless::Surface& surface,
    kit::OaButtonState library_state,
    const kit::OaButtonMark& library_badge,
    kit::OaButtonState settings_state
) {
    library_pixels.state = library_state;
    library_pixels.mark = library_badge;
    settings_pixels.state = settings_state;
    settings_pixels.mark = {};
    const bool library_copied = copy_rgb(surface, library_pixels.at, library_pixels.drawn);
    const bool settings_copied = copy_rgb(surface, settings_pixels.at, settings_pixels.drawn);
    library_pixels.kept =
        library_copied && library_pixels.under.size() == library_pixels.drawn.size();
    settings_pixels.kept =
        settings_copied && settings_pixels.under.size() == settings_pixels.drawn.size();
    if (!library_pixels.kept)
        library_pixels.drawn.clear();
    if (!settings_pixels.kept)
        settings_pixels.drawn.clear();
}

bool FrontButtons::prepare_sharp_button(
    const artless::Surface& picture,
    std::vector<uint8_t>& frame,
    const ButtonPixels& kept,
    int32_t window_x,
    int32_t window_y,
    int32_t window_width,
    int32_t window_height,
    SharpButton& sharp,
    bool mods,
    uint32_t passes
) {
    sharp.show = false;
    // The picture already holds the icon at this size. A window whose
    // rectangle is that same square shows the picture, and the presented
    // frame matches it after gamma. A larger rectangle draws the icon again.
    if (window_width <= 0 || window_height <= 0 ||
        (window_width == kept.at.width && window_height == kept.at.height))
        return false;
    if (!kept.kept || kept.under.size() != kept.drawn.size())
        return false;
    if (!frame_holds_button(frame, picture.width, picture.height, kept.at, kept.drawn, passes))
        return false;
    const int32_t longer = std::max(window_width, window_height);
    const WindowIcon* icon = icon_for(mods, longer);
    if (icon == nullptr)
        return false;
    const int32_t point_side = settings::menu_button_side;
    const int32_t percent = static_cast<int32_t>(
        std::lround(static_cast<double>(window_width) * 100.0 / static_cast<double>(point_side))
    );
    const kit::Rect mapped = kit::to_canvas({0, 0, point_side, point_side}, percent);
    if (mapped.width <= 0 || mapped.height <= 0)
        return false;
    const OaLayer::Gamma gamma = layer_.gamma();
    const uint32_t fold = gamma_fold(gamma.levels);
    const bool identity = gamma.identity;
    const bool reuse =
        sharp.texture != nullptr && sharp.width == mapped.width && sharp.height == mapped.height &&
        sharp.point_side == point_side && sharp.state == kept.state && !sharp.focused &&
        same_mark(sharp.mark, kept.mark) && sharp.icon == icon->pixels.data() &&
        sharp.icon_width == icon->width && sharp.icon_height == icon->height &&
        sharp.darkenings == passes && sharp.gamma_fold == fold && sharp.identity_gamma == identity;
    if (!reuse) {
        paint::Canvas pixels = paint::make_canvas(mapped.width, mapped.height);
        paint::Painter painter(pixels);
        kit::Canvas canvas;
        canvas.smooth.painter = &painter;
        canvas.smooth.fonts = layer_.smooth_fonts();
        canvas.smooth.scale_percent = percent;
        canvas.icon = {icon->width, icon->height, icon->pixels};
        // These buttons have no keyboard focus of their own. The ring follows
        // the pointer, as the picture's outline does.
        kit::draw_menu_icon_button(canvas, point_side, kept.state, false, kept.mark);
        for (std::size_t pixel = 0; pixel < pixels.rgba.size(); pixel += 4)
            darken_channels(pixels.rgba.data() + pixel, passes);
        if (!identity)
            layer_.correct_gamma(pixels.rgba.data(), pixels.rgba.size() / 4U, 4);
        if (sharp.texture != nullptr) {
            SDL_DestroyTexture(sharp.texture);
            sharp.texture = nullptr;
        }
        SDL_Texture* made = SDL_CreateTexture(
            layer_.host_renderer(),
            SDL_PIXELFORMAT_RGBA32,
            SDL_TEXTUREACCESS_STATIC,
            mapped.width,
            mapped.height
        );
        if (made == nullptr)
            return false;
        if (!SDL_SetTextureBlendMode(made, SDL_BLENDMODE_BLEND) ||
            !SDL_SetTextureScaleMode(made, SDL_SCALEMODE_NEAREST) ||
            !SDL_UpdateTexture(made, nullptr, pixels.rgba.data(), mapped.width * 4)) {
            SDL_DestroyTexture(made);
            return false;
        }
        sharp.texture = made;
        sharp.width = mapped.width;
        sharp.height = mapped.height;
        sharp.point_side = point_side;
        sharp.state = kept.state;
        sharp.focused = false;
        sharp.mark = kept.mark;
        sharp.icon = icon->pixels.data();
        sharp.icon_width = icon->width;
        sharp.icon_height = icon->height;
        sharp.darkenings = passes;
        sharp.gamma_fold = fold;
        sharp.identity_gamma = identity;
    }
    restore_under_button(frame, picture.width, kept.at, kept.under, passes);
    sharp.x = window_x;
    sharp.y = window_y;
    sharp.show = true;
    sharp.place_width = window_width;
    sharp.place_height = window_height;
    return true;
}

void FrontButtons::copy_presented(
    const artless::Surface& presented, artless::Surface& reference, artless::SourceRect covered
) const {
    SDL_Renderer* renderer = layer_.host_renderer();
    if (renderer == nullptr || !shown())
        return;
    if (presented.width == 0 || presented.height == 0 || presented.width != reference.width ||
        presented.height != reference.height || presented.rgb.size() != reference.rgb.size())
        return;
    const std::size_t pixels =
        static_cast<std::size_t>(presented.width) * static_cast<std::size_t>(presented.height);
    if (presented.rgb.size() < pixels * 3U)
        return;
    int output_width = 0;
    int output_height = 0;
    if (!SDL_GetRenderOutputSize(renderer, &output_width, &output_height) || output_width <= 0 ||
        output_height <= 0)
        return;
    // A whole-window read is already in the window's pixels. A letterbox
    // read starts at the picture's origin in that window.
    int origin_x = 0;
    int origin_y = 0;
    if (presented.width != static_cast<uint32_t>(output_width) ||
        presented.height != static_cast<uint32_t>(output_height)) {
        SDL_FRect letterbox{};
        if (!SDL_GetRenderLogicalPresentationRect(renderer, &letterbox))
            return;
        const int picture_width = static_cast<int>(letterbox.w);
        const int picture_height = static_cast<int>(letterbox.h);
        if (picture_width <= 0 || picture_height <= 0 ||
            presented.width != static_cast<uint32_t>(picture_width) ||
            presented.height != static_cast<uint32_t>(picture_height))
            return;
        origin_x = static_cast<int>(letterbox.x);
        origin_y = static_cast<int>(letterbox.y);
    }
    const auto copy_one = [&](const oa::ui::display_layout::Rect& window, int32_t source_side) {
        if (window.width <= 0 || window.height <= 0)
            return;
        if (window.width == source_side && window.height == source_side)
            return;
        for (int button_row = window.y; button_row < window.y + window.height; ++button_row) {
            for (int button_column = window.x; button_column < window.x + window.width;
                 ++button_column) {
                const int frame_column = button_column - origin_x;
                const int frame_row = button_row - origin_y;
                if (frame_column < 0 || frame_row < 0 ||
                    static_cast<uint32_t>(frame_column) >= reference.width ||
                    static_cast<uint32_t>(frame_row) >= reference.height)
                    continue;
                if (covered.width > 0 && covered.height > 0 && frame_column >= covered.x &&
                    frame_row >= covered.y && frame_column < covered.x + covered.width &&
                    frame_row < covered.y + covered.height)
                    continue;
                const std::size_t at_pixel =
                    (static_cast<std::size_t>(frame_row) * reference.width +
                     static_cast<std::size_t>(frame_column)) *
                    3U;
                reference.rgb[at_pixel] = presented.rgb[at_pixel];
                reference.rgb[at_pixel + 1U] = presented.rgb[at_pixel + 1U];
                reference.rgb[at_pixel + 2U] = presented.rgb[at_pixel + 2U];
            }
        }
    };
    const auto windows = layer_.menu_button_windows();
    const FrontButtonPlaces places = layer_.front_button_places();
    copy_one(windows.library, places.library.width);
    copy_one(windows.settings, places.settings.width);
}

bool FrontButtons::replace_scaled(const artless::Surface& picture, std::vector<uint8_t>& frame) {
    library_sharp.show = false;
    settings_sharp.show = false;
    if (layer_.host_renderer() == nullptr || !shown() || !library_pixels.kept ||
        !settings_pixels.kept)
        return false;
    const auto windows = layer_.menu_button_windows();
    const bool library_scaled = windows.library.width != library_pixels.at.width ||
                                windows.library.height != library_pixels.at.height;
    const bool settings_scaled = windows.settings.width != settings_pixels.at.width ||
                                 windows.settings.height != settings_pixels.at.height;
    if (!library_scaled && !settings_scaled)
        return false;
    if (picture.rgb.size() < static_cast<std::size_t>(picture.width) * picture.height * 3U)
        return false;
    frame = picture.rgb;
    const uint32_t passes = layer_.front_darkenings();
    const bool library_ready = library_scaled && prepare_sharp_button(
                                                     picture,
                                                     frame,
                                                     library_pixels,
                                                     windows.library.x,
                                                     windows.library.y,
                                                     windows.library.width,
                                                     windows.library.height,
                                                     library_sharp,
                                                     true,
                                                     passes
                                                 );
    const bool settings_ready = settings_scaled && prepare_sharp_button(
                                                       picture,
                                                       frame,
                                                       settings_pixels,
                                                       windows.settings.x,
                                                       windows.settings.y,
                                                       windows.settings.width,
                                                       windows.settings.height,
                                                       settings_sharp,
                                                       false,
                                                       passes
                                                   );
    return library_ready || settings_ready;
}

void FrontButtons::draw_sharp() const {
    SDL_Renderer* renderer = layer_.host_renderer();
    if (renderer == nullptr)
        return;
    const RenderState kept(renderer);
    kept.use_window_pixels();
    const auto draw_one = [renderer](const SharpButton& sharp) {
        if (!sharp.show || sharp.texture == nullptr || sharp.place_width <= 0 ||
            sharp.place_height <= 0)
            return;
        const SDL_FRect at{
            static_cast<float>(sharp.x),
            static_cast<float>(sharp.y),
            static_cast<float>(sharp.place_width),
            static_cast<float>(sharp.place_height)
        };
        SDL_RenderTexture(renderer, sharp.texture, nullptr, &at);
    };
    draw_one(library_sharp);
    draw_one(settings_sharp);
}

void FrontButtons::release_textures() noexcept {
    if (library_sharp.texture != nullptr)
        SDL_DestroyTexture(library_sharp.texture);
    if (settings_sharp.texture != nullptr)
        SDL_DestroyTexture(settings_sharp.texture);
    library_sharp.texture = nullptr;
    settings_sharp.texture = nullptr;
    library_sharp.show = false;
    settings_sharp.show = false;
    library_sharp.width = 0;
    library_sharp.height = 0;
    settings_sharp.width = 0;
    settings_sharp.height = 0;
}

bool FrontButtons::hold_cursor(const artless::SourceRect& cursor) {
    const FrontButtonPlaces places = layer_.front_button_places();
    const artless::SourceRect& library_at = places.library;
    const artless::SourceRect& settings_at = places.settings;
    const auto overlaps = [](const artless::SourceRect& first, const artless::SourceRect& second) {
        return first.width > 0 && first.height > 0 && second.width > 0 && second.height > 0 &&
               first.x < second.x + second.width && second.x < first.x + first.width &&
               first.y < second.y + second.height && second.y < first.y + first.height;
    };
    const bool over_library = overlaps(cursor, library_at);
    const bool over_settings = overlaps(cursor, settings_at);
    if (!over_library && !over_settings)
        return false;
    const OaLayer::MenuButtonWindows windows = layer_.menu_button_windows();
    const bool library_scaled = over_library && (windows.library.width != library_at.width ||
                                                 windows.library.height != library_at.height);
    const bool settings_scaled = over_settings && (windows.settings.width != settings_at.width ||
                                                   windows.settings.height != settings_at.height);
    if (!library_scaled && !settings_scaled)
        return false;
    cursor_above = true;
    return true;
}

} // namespace oa::ui::oa_layer
