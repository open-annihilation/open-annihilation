// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The touch layer: the controls, the radial order menu, the sheets, the
// phone's build drawer and MORE sheet frames, the banner, the status pill,
// the tip and the placement bar, and with a gamepad the slim pad HUD, the
// button badges, the rings' aim and hints, the build ring with its 3.1c
// pictures, the group ring and the hold's progress, painted into a layer of
// their own at the display's pixels, composed over the CPU frame and
// presented in every tier (docs/touch-controls.md). The layer is drawn again
// only when the HUD state's revision, the layout of the controls, the
// window's size or its density changes, and only its painted rows are
// uploaded.
#include "oa/app/runtime.hpp"
#include "oa/app/touch_hud_colour.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/kit/theme.hpp"
#include "render_run.hpp"
#include "oa/ui/paint/painter.hpp"
#include "oa/ui/touch_hud/touch_hud_paint.hpp"
#include "touch_state.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <string_view>
#include <vector>

namespace oa::app {

namespace {

namespace hud = oa::ui::touch_hud;
namespace paint = oa::ui::paint;
namespace text_font = oa::platform::text_font;
namespace kit = oa::ui::kit;

using Translate = std::function<std::string(std::string_view)>;

/// The tones the layer reads now, in the order the shared painter stores them.
hud::Tones touch_tones() {
    const auto take = [](TouchHudColour colour) { return static_cast<paint::Rgba>(colour); };
    return {
        take(touch_hud_colour(kit::hud_colour::panel)),
        take(touch_hud_colour(kit::hud_colour::sheet)),
        take(touch_hud_colour(kit::hud_colour::cell)),
        take(touch_hud_colour(kit::hud_colour::pressed)),
        take(touch_hud_colour(kit::hud_colour::edge)),
        take(touch_hud_colour(kit::hud_colour::lit)),
        take(touch_hud_colour(kit::hud_colour::lit_pressed)),
        take(touch_hud_colour(kit::hud_colour::ink)),
        take(touch_hud_colour(kit::hud_colour::label)),
        take(touch_hud_colour(kit::hud_colour::quiet)),
        take(touch_hud_colour(kit::hud_colour::danger)),
        take(touch_hud_colour(kit::hud_colour::danger_panel)),
        take(touch_hud_colour(kit::hud_colour::danger_label)),
        take(touch_hud_colour(kit::hud_colour::wedge_gap)),
        paint::Rgba{
            kit::colour::on_accent.r,
            kit::colour::on_accent.g,
            kit::colour::on_accent.b,
            kit::colour::on_accent.a
        },
    };
}

/// Returns the translation the controls' texts are drawn in: a text 3.1c's tables translate,
/// else one of the HUD's own words in the interface catalogue.
///
/// @param runtime the runtime, kept by the translation
/// @return the translation
Translate interface_translation(Runtime& runtime) {
    return [&runtime](std::string_view text) {
        std::string translated = runtime.translate_ui(text);
        if (translated == text)
            translated = std::string(oa::data::languages::interface_text(text));
        return translated;
    };
}

/// Returns whether two layouts of the controls are the same.
///
/// @param a a frame
/// @param b another frame
/// @return true when every control and region matches
bool same_frame(const hud::Frame& a, const hud::Frame& b) {
    const auto same = [](const hud::Rect& x, const hud::Rect& y) {
        return x.x == y.x && x.y == y.y && x.width == y.width && x.height == y.height;
    };
    if (a.control_count != b.control_count || a.drawer_cell_count != b.drawer_cell_count ||
        a.more_cell_count != b.more_cell_count)
        return false;
    for (std::size_t i = 0; i < std::min<std::size_t>(a.control_count, a.controls.size()); ++i) {
        const auto& x = a.controls[i];
        const auto& y = b.controls[i];
        if (x.control != y.control || x.index != y.index || !same(x.rect, y.rect))
            return false;
    }
    for (std::size_t i = 0; i < a.drawer_cells.size(); ++i)
        if (!same(a.drawer_cells[i], b.drawer_cells[i]))
            return false;
    for (std::size_t i = 0; i < a.more_cells.size(); ++i)
        if (!same(a.more_cells[i], b.more_cells[i]))
            return false;
    return same(a.minimap, b.minimap) && same(a.resources, b.resources) &&
           same(a.status, b.status) && same(a.banner, b.banner) && same(a.tip, b.tip) &&
           same(a.sheet, b.sheet) && same(a.drawer_grid, b.drawer_grid) &&
           same(a.more_grid, b.more_grid) && same(a.placement_bar, b.placement_bar) &&
           same(a.panel_sheet, b.panel_sheet) && same(a.clear, b.clear);
}

} // namespace

bool TouchDrawAccess::refresh_layer(Runtime& runtime) {
    // The touch controls, the pad HUD a gamepad brought, or a wheel a mouse button opened.
    // With neither the controls nor the pad HUD on, that wheel is the only thing drawn.
    // Photo mode shows the battlefield alone.
    if (runtime.photo_mode())
        return false;
    if (runtime.touch_ == nullptr || runtime.screen_ != Screen::match)
        return false;
    const bool controls = runtime.touch_controls_active() || runtime.touch_->hud.pad.hud;
    const bool mouse_wheel =
        runtime.order_wheel_mouse_open() && runtime.touch_->hud.radial.has_value();
    if (!controls && !mouse_wheel)
        return false;
    auto& state = *runtime.touch_;
    auto& layer = state.layer;
    const auto& match = runtime.match_layout_;
    if (match.width <= 0 || match.height <= 0)
        return false;
    // The full controls need a laid-out frame. The wheel alone does not.
    if (controls && !state.frame_ready)
        return false;
    double density = runtime.match_display_density();
    if (!std::isfinite(density) || density <= 0.0)
        density = 1.0;
    TouchLayer::Look look{};
    look.revision = state.hud.revision;
    look.width = match.width;
    look.height = match.height;
    look.layer_width = std::max(1, static_cast<int32_t>(std::lround(match.width * density)));
    look.layer_height = std::max(1, static_cast<int32_t>(std::lround(match.height * density)));
    look.px_per_point = state.viewport.px_per_point > 0.0F ? state.viewport.px_per_point : 1.0F;
    if (layer.drawn == look && same_frame(layer.drawn_frame, state.frame))
        return !layer.bounds.empty();

    if (!layer.fonts_tried) {
        layer.fonts_tried = true;
        try {
            layer.fonts = text_font::FontStack::open(text_font::bundled_font_directory());
        } catch (const std::exception&) {
            layer.fonts.reset();
        }
    }
    if (layer.canvas.width != look.layer_width || layer.canvas.height != look.layer_height) {
        layer.canvas = paint::make_canvas(look.layer_width, look.layer_height);
        layer.bounds = {};
    }
    paint::Painter painter(layer.canvas);
    painter.clear_box(layer.bounds);
    const Translate translate = interface_translation(runtime);
    const float scale_x = static_cast<float>(look.layer_width) / static_cast<float>(look.width);
    const float scale_y = static_cast<float>(look.layer_height) / static_cast<float>(look.height);
    // The build ring's pictures, from the HUD layer as the phone drawer's regions show them.
    std::array<hud::WedgeArt, hud::build_ring_slot_count> pictures{};
    hud::RgbLayer rgb{};
    if (state.hud.build_ring) {
        const auto ring = PhoneHudAccess::build_ring_pictures(runtime, *state.hud.build_ring);
        for (std::size_t slot = 0; slot < pictures.size(); ++slot) {
            pictures[slot].source = ring[slot].source;
            pictures[slot].canvas = ring[slot].canvas;
        }
        rgb.rgb = std::span<const uint8_t>(runtime.match_hud_cpu_.rgb);
        rgb.width = static_cast<int>(runtime.match_hud_cpu_.width);
        rgb.height = static_cast<int>(runtime.match_hud_cpu_.height);
    }
    const hud::Tones tones = touch_tones();
    const hud::PaintContext context{
        painter,
        layer.fonts.get(),
        scale_x,
        scale_y,
        look.px_per_point * scale_x,
        translate,
        state.hud,
        state.frame,
        tones,
        state.hud.build_ring ? &rgb : nullptr,
        state.hud.build_ring ? &pictures : nullptr,
        runtime.order_wheel_mouse_aim(),
        true
    };
    if (controls)
        hud::paint_controls(context);
    else
        hud::paint_radial(context);
    layer.bounds = painter.painted();
    layer.drawn = look;
    layer.drawn_frame = state.frame;
    layer.drawn_revision = look.revision;
    layer.uploaded.reset();
    return !layer.bounds.empty();
}

std::string TouchDrawAccess::banner_title(Runtime& runtime) {
    if (runtime.touch_ == nullptr)
        return {};
    return hud::banner_title(runtime.touch_->hud, interface_translation(runtime));
}

void TouchDrawAccess::forget_textures(Runtime& runtime) noexcept {
    if (runtime.touch_ == nullptr)
        return;
    auto& layer = runtime.touch_->layer;
    layer.texture.reset();
    layer.uploaded.reset();
    layer.texture_renderer = nullptr;
}

uint32_t TouchDrawAccess::device_resets(const Runtime& runtime) noexcept {
    return runtime.render_run_ ? runtime.render_run_->resets_handled : 0U;
}

void Runtime::compose_touch_layer(renderer::Surface& frame) {
    if (!TouchDrawAccess::refresh_layer(*this))
        return;
    const auto& layer = touch_->layer;
    const auto width = static_cast<int32_t>(frame.width);
    const auto height = static_cast<int32_t>(frame.height);
    if (!layer.drawn || layer.drawn->width != width || layer.drawn->height != height ||
        frame.rgb.size() < static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3U)
        return;
    const auto& canvas = layer.canvas;
    const auto& bounds = layer.bounds;
    const bool one_to_one = canvas.width == width && canvas.height == height;
    const double across = static_cast<double>(canvas.width) / width;
    const double down = static_cast<double>(canvas.height) / height;
    // The frame's pixels the painted box reaches.
    const int32_t left = std::max(0, static_cast<int32_t>(std::floor(bounds.x / across)));
    const int32_t top = std::max(0, static_cast<int32_t>(std::floor(bounds.y / down)));
    const int32_t right =
        std::min(width, static_cast<int32_t>(std::ceil((bounds.x + bounds.width) / across)));
    const int32_t bottom =
        std::min(height, static_cast<int32_t>(std::ceil((bounds.y + bounds.height) / down)));
    for (int32_t row = top; row < bottom; ++row)
        for (int32_t column = left; column < right; ++column) {
            // The layer pixel, or the average of the layer pixels, under this frame pixel,
            // its colour counted by its opacity.
            uint32_t alpha = 0;
            std::array<uint32_t, 3> colour{};
            if (one_to_one) {
                const auto* source = canvas.rgba.data() +
                                     (static_cast<std::size_t>(row) * canvas.width + column) * 4U;
                alpha = source[3];
                for (std::size_t channel = 0; channel < 3; ++channel)
                    colour[channel] = source[channel];
            } else {
                const int32_t x0 = static_cast<int32_t>(std::floor(column * across));
                const int32_t y0 = static_cast<int32_t>(std::floor(row * down));
                const int32_t x1 = std::min(
                    canvas.width,
                    std::max(x0 + 1, static_cast<int32_t>(std::floor((column + 1) * across)))
                );
                const int32_t y1 = std::min(
                    canvas.height,
                    std::max(y0 + 1, static_cast<int32_t>(std::floor((row + 1) * down)))
                );
                uint64_t weighted_alpha = 0;
                std::array<uint64_t, 3> weighted{};
                for (int32_t y = y0; y < y1; ++y)
                    for (int32_t x = x0; x < x1; ++x) {
                        const auto* source = canvas.rgba.data() +
                                             (static_cast<std::size_t>(y) * canvas.width + x) * 4U;
                        weighted_alpha += source[3];
                        for (std::size_t channel = 0; channel < 3; ++channel)
                            weighted[channel] += static_cast<uint64_t>(source[channel]) * source[3];
                    }
                const auto samples =
                    static_cast<uint64_t>(x1 - x0) * static_cast<uint64_t>(y1 - y0);
                alpha = static_cast<uint32_t>((weighted_alpha + samples / 2U) / samples);
                if (weighted_alpha != 0)
                    for (std::size_t channel = 0; channel < 3; ++channel)
                        colour[channel] = static_cast<uint32_t>(
                            (weighted[channel] + weighted_alpha / 2U) / weighted_alpha
                        );
            }
            if (alpha == 0)
                continue;
            auto* target = frame.rgb.data() +
                           (static_cast<std::size_t>(row) * static_cast<std::size_t>(width) +
                            static_cast<std::size_t>(column)) *
                               3U;
            // As the settings layer goes over the composed frame.
            for (std::size_t channel = 0; channel < 3; ++channel) {
                const unsigned shown =
                    gamma_identity_ ? colour[channel] : gamma_table_[colour[channel]];
                target[channel] =
                    static_cast<uint8_t>((shown * alpha + target[channel] * (255U - alpha)) / 255U);
            }
        }
}

void Runtime::present_touch_layer() {
    if (sdl_.renderer == nullptr || !TouchDrawAccess::refresh_layer(*this))
        return;
    auto& layer = touch_->layer;
    const auto& drawn = *layer.drawn;
    if (layer.texture_renderer != sdl_.renderer) {
        // Made on a renderer since replaced: its textures went with it.
        layer.texture.reset();
        layer.uploaded.reset();
        layer.texture_renderer = sdl_.renderer;
    }
    if (layer.texture.ensure(
            sdl_.renderer,
            SDL_PIXELFORMAT_RGBA32,
            drawn.layer_width,
            drawn.layer_height,
            render_texture_limit(),
            SDL_BLENDMODE_BLEND
        ))
        layer.uploaded.reset();
    const uint32_t resets = TouchDrawAccess::device_resets(*this);
    const auto& bounds = layer.bounds;
    if (layer.uploaded != layer.drawn || layer.uploaded_gamma != gamma_table_ ||
        layer.texture_resets != resets) {
        // Only the painted rows: the draw below reads no other.
        const auto first_row = static_cast<uint32_t>(bounds.y);
        const auto end_row = static_cast<uint32_t>(bounds.y + bounds.height);
        const std::size_t pitch = static_cast<std::size_t>(drawn.layer_width) * 4U;
        const uint8_t* pixels = layer.canvas.rgba.data();
        if (!gamma_identity_) {
            layer.corrected.resize(layer.canvas.rgba.size());
            const std::size_t from = first_row * pitch;
            const std::size_t bytes = (end_row - first_row) * pitch;
            std::copy_n(layer.canvas.rgba.data() + from, bytes, layer.corrected.data() + from);
            apply_gamma_rgb(layer.corrected.data() + from, bytes / 4U, 4);
            pixels = layer.corrected.data();
        }
        layer.texture.update(pixels, static_cast<int>(pitch), 4, first_row, end_row);
        layer.uploaded = layer.drawn;
        layer.uploaded_gamma = gamma_table_;
        layer.texture_resets = resets;
    }
    const float across = static_cast<float>(drawn.layer_width) / static_cast<float>(drawn.width);
    const float down = static_cast<float>(drawn.layer_height) / static_cast<float>(drawn.height);
    const SDL_FRect source{
        static_cast<float>(bounds.x),
        static_cast<float>(bounds.y),
        static_cast<float>(bounds.width),
        static_cast<float>(bounds.height)
    };
    const SDL_FRect destination{
        source.x / across, source.y / down, source.w / across, source.h / down
    };
    // The layer holds the display's pixels, laid over the layout's.
    draw_one_to_one(sdl_.renderer, layer.texture, &source, &destination, one_to_one_scale_mode());
}

} // namespace oa::app
