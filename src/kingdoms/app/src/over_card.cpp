// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The card's picture of a battle with the packed frame over it.

#include "over_card.hpp"
#include "match_card.hpp"

#include "oa/app/shell/xrgb_conversion.hpp"
#include "oa/kingdoms/present/output.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <tuple>

namespace oa::kingdoms::app {
namespace {

namespace output = oa::kingdoms::present::output;

/// Writes a kept picture into a part of a premultiplied ARGB texture at half
/// strength, where the frame lets the card's picture show.
///
/// @param frame the frame over the card's picture
/// @param fade the kept picture
/// @param part the part's rectangle in the texture, inside the frame
/// @param[in,out] pixels the part's first row
/// @param pitch bytes from one row of `pixels` to the next
void fill_faded(
    const oa::kingdoms::present::surface::Frame& frame,
    const CardFade& fade,
    const SDL_Rect& part,
    uint8_t* pixels,
    int pitch
) {
    constexpr uint32_t channel = 0xff, half_opaque = 0x80000000;
    constexpr uint32_t red_shift = 16, green_shift = 8, blue_shift = 0;
    const int right = std::min(part.x + part.w, fade.x + fade.width);
    const int bottom = std::min(part.y + part.h, fade.y + fade.height);
    for (int y = std::max(part.y, fade.y); y < bottom; ++y) {
        const auto* under = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
        const auto* from =
            fade.samples.data() + static_cast<std::ptrdiff_t>(y - fade.y) * fade.width;
        auto* row = pixels + static_cast<std::ptrdiff_t>(y - part.y) * pitch;
        for (int x = std::max(part.x, fade.x); x < right; ++x) {
            const uint16_t sample = from[x - fade.x];
            if (under[x] != 0 || sample == 0)
                continue;
            const uint32_t colour = output::display_colour(sample);
            uint32_t mixed = half_opaque;
            for (const uint32_t shift : {red_shift, green_shift, blue_shift})
                mixed |= ((colour >> shift & channel) / 2) << shift;
            std::memcpy(
                row + static_cast<std::ptrdiff_t>(x - part.x) *
                          static_cast<std::ptrdiff_t>(sizeof mixed),
                &mixed,
                sizeof mixed
            );
        }
    }
}

/// Sends the packed frame to its texture, a run of changed rows at a time.
///
/// @param[in,out] over the texture and the samples it holds
/// @param frame the packed frame
/// @param known `over.sent` is what the texture holds; all is sent otherwise
/// @param fill TiledTexture::upload's
template <typename Fill>
void send_changed(
    OverCard& over, const oa::kingdoms::present::surface::Frame& frame, bool known, const Fill& fill
) {
    const int32_t width = frame.width();
    const int32_t height = frame.height();
    const auto across = static_cast<std::size_t>(width);
    over.sent.resize(static_cast<std::size_t>(frame.pixel_count()));
    int32_t first = -1; // the first row of a run that changed
    for (int32_t y = 0; y <= height; ++y) {
        bool changed = false;
        if (y < height) {
            const auto* row = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
            auto* held = over.sent.data() + static_cast<std::size_t>(y) * across;
            changed = !known || std::memcmp(held, row, across * sizeof(uint16_t)) != 0;
            if (changed)
                std::copy_n(row, across, held);
        }
        if (changed && first < 0)
            first = y;
        if (changed || first < 0)
            continue;
        over.texture.upload_part({0, first, width, y - first}, fill);
        first = -1;
    }
}

} // namespace

void fill_frame_part(
    const oa::kingdoms::present::surface::Frame& frame,
    SDL_PixelFormat format,
    const SDL_Rect& part,
    uint8_t* pixels,
    int pitch
) {
    const bool narrow = format == SDL_PIXELFORMAT_RGB565;
    const auto convert =
        narrow ? oa::app::convert_frame_rgb565_rect : oa::app::convert_frame_xrgb_rect;
    convert(
        reinterpret_cast<const uint8_t*>(frame.pixels()),
        static_cast<std::size_t>(frame.stride()) * sizeof(uint16_t),
        narrow ? oa::app::FramePixelFormat::rgb1555_rgb565
               : oa::app::FramePixelFormat::rgb1555_display,
        {},
        static_cast<uint32_t>(part.x),
        static_cast<uint32_t>(part.y),
        static_cast<uint32_t>(part.w),
        static_cast<uint32_t>(part.h),
        pixels,
        static_cast<std::size_t>(pitch),
        nullptr,
        nullptr
    );
}

void draw_over_card(
    const CardLayers& layers,
    const present::surface::Frame& frame,
    const BattleShown& battle,
    SDL_ScaleMode scale_mode
) {
    SDL_Renderer* renderer = layers.renderer;
    SDL_Texture* picture = layers.picture;
    auto& over_card = *layers.over;
    const float light = battle.dimmed ? 0.5F : 1.0F;
    if (!SDL_SetTextureScaleMode(picture, scale_mode) ||
        !SDL_SetTextureColorModFloat(picture, light, light, light))
        oa::app::throw_present_error("SDL battle texture");
    if (!battle.past.any()) {
        // No margin: the picture fills the frame, and nothing else is drawn here.
        if (!SDL_RenderTexture(renderer, picture, nullptr, nullptr))
            oa::app::throw_present_error("SDL battle texture");
    } else {
        // The side that was asked past the map is black. The picture moves by
        // the same margin the snapshot uses, and the clip stops it at the
        // battlefield so a panel drawn next is not cut.
        const SDL_FRect field{
            0.0F,
            0.0F,
            static_cast<float>(battle.card_width),
            static_cast<float>(battle.card_height)
        };
        const SDL_Rect clip{0, 0, battle.card_width, battle.card_height};
        float texture_width = 0.0F;
        float texture_height = 0.0F;
        if (!SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE) ||
            !SDL_SetRenderDrawColor(renderer, 0, 0, 0, SDL_ALPHA_OPAQUE) ||
            !SDL_RenderFillRect(renderer, &field) || !SDL_SetRenderClipRect(renderer, &clip) ||
            !SDL_GetTextureSize(picture, &texture_width, &texture_height))
            oa::app::throw_present_error("SDL battle texture");
        if (texture_width > 0.0F && texture_height > 0.0F && frame.width() > 0 &&
            frame.height() > 0) {
            const float scale_x = texture_width / static_cast<float>(frame.width());
            const float scale_y = texture_height / static_cast<float>(frame.height());
            const SDL_FRect source{0.0F, 0.0F, field.w * scale_x, field.h * scale_y};
            const SDL_FRect placed{
                static_cast<float>(battle.past.across()),
                static_cast<float>(battle.past.down()),
                field.w,
                field.h
            };
            if (!SDL_RenderTexture(renderer, picture, &source, &placed))
                oa::app::throw_present_error("SDL battle texture");
        }
        if (!SDL_SetRenderClipRect(renderer, nullptr))
            oa::app::throw_present_error("SDL battle texture");
    }
    // The panels' blends darken the battlefield here, under what they hide of it.
    if (!battle.shades.empty()) {
        if (!SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND))
            oa::app::throw_present_error("SDL battle shade");
        constexpr float full = 255.0F;
        for (const auto& part : battle.shades) {
            const SDL_FRect place{
                static_cast<float>(part.x),
                static_cast<float>(part.y),
                static_cast<float>(part.width),
                static_cast<float>(part.height)
            };
            if (!SDL_SetRenderDrawColorFloat(
                    renderer,
                    static_cast<float>(part.colour[0]) / full * light,
                    static_cast<float>(part.colour[1]) / full * light,
                    static_cast<float>(part.colour[2]) / full * light,
                    static_cast<float>(part.opacity) / full
                ) ||
                !SDL_RenderFillRect(renderer, &place))
                oa::app::throw_present_error("SDL battle shade");
        }
        if (!SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE))
            oa::app::throw_present_error("SDL battle shade");
    }
    // Premultiplied, so that no edge of the panels takes black from the
    // clear samples beside it when the frame is scaled.
    const bool anew = over_card.texture.ensure(
        renderer,
        SDL_PIXELFORMAT_ARGB8888,
        frame.width(),
        frame.height(),
        layers.texture_limit,
        SDL_BLENDMODE_BLEND_PREMULTIPLIED
    );
    const auto fill = [&](const SDL_Rect& part, uint8_t* pixels, int pitch) {
        fill_frame_part(frame, SDL_PIXELFORMAT_ARGB8888, part, pixels, pitch);
        const int right = std::min(part.x + part.w, battle.card_width);
        const int bottom = std::min(part.y + part.h, battle.card_height);
        for (int y = part.y; y < bottom; ++y) {
            const auto* samples = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
            auto* row = pixels + static_cast<std::ptrdiff_t>(y - part.y) * pitch;
            constexpr std::ptrdiff_t pixel_bytes = 4;
            for (int x = part.x; x < right; ++x)
                if (samples[x] == 0)
                    std::fill_n(row + (x - part.x) * pixel_bytes, pixel_bytes, uint8_t{});
        }
        for (const auto& fade : battle.fades)
            fill_faded(frame, fade, part, pixels, pitch);
    };
    const bool known = !anew && battle.fades.empty() && over_card.card_width == battle.card_width &&
                       over_card.card_height == battle.card_height &&
                       over_card.sent.size() == static_cast<std::size_t>(frame.pixel_count());
    send_changed(over_card, frame, known, fill);
    over_card.card_width = battle.card_width;
    over_card.card_height = battle.card_height;
    // A fading picture lies in the texture and not in the frame's samples.
    if (!battle.fades.empty())
        over_card.sent.clear();
    oa::app::draw_frame(renderer, over_card.texture, scale_mode);
}

} // namespace oa::kingdoms::app
