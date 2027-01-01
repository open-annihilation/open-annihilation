// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The packed frame over the card's picture. Only the rows that changed are
// sent again, and the picture is the one a texture filled whole gives.

#include "match_card.hpp"
#include "over_card.hpp"

#include "oa/kingdoms/present/surface.hpp"
#include "oa/test/check.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

namespace {

namespace app = oa::kingdoms::app;
using oa::kingdoms::present::surface::Frame;

constexpr int width = 16;
constexpr int height = 12;
constexpr int field_width = 12;
constexpr int field_height = 9;
constexpr uint16_t white = 0x7fff;
constexpr uint16_t red = 0x7c00;

/// A renderer on memory, with a blue picture for the battle's.
struct Screen {
    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface{
        SDL_CreateSurface(width, height, SDL_PIXELFORMAT_XRGB8888), SDL_DestroySurface
    };
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer{
        SDL_CreateSoftwareRenderer(surface.get()), SDL_DestroyRenderer
    };
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> battle{
        SDL_CreateTexture(
            renderer.get(), SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STATIC, width, height
        ),
        SDL_DestroyTexture
    };

    Screen() {
        const std::vector<uint32_t> blue(std::size_t{width} * height, 0xff);
        OA_CHECK(SDL_UpdateTexture(battle.get(), nullptr, blue.data(), width * 4));
    }

    std::vector<uint32_t>
    draw(app::OverCard& over, const Frame& frame, const app::BattleShown& how) {
        app::draw_over_card(
            {renderer.get(), battle.get(), &over, 0}, frame, how, SDL_SCALEMODE_NEAREST
        );
        OA_CHECK(SDL_RenderPresent(renderer.get()));
        std::vector<uint32_t> drawn(std::size_t{width} * height);
        for (int y = 0; y < height; ++y)
            std::memcpy(
                drawn.data() + std::size_t{width} * static_cast<std::size_t>(y),
                static_cast<const uint8_t*>(surface->pixels) +
                    static_cast<std::ptrdiff_t>(y) * surface->pitch,
                std::size_t{width} * 4
            );
        for (auto& pixel : drawn)
            pixel &= 0xffffff;
        return drawn;
    }
};

uint16_t& at(Frame& frame, int x, int y) {
    return frame.pixels()[static_cast<std::ptrdiff_t>(y) * frame.stride() + x];
}

} // namespace

int main() {
    Screen screen;
    app::OverCard kept;
    Frame frame(width, height);
    app::BattleShown how{};
    how.card_width = field_width;
    how.card_height = field_height;
    const auto same_as_whole = [&] {
        app::OverCard whole;
        const auto expected = screen.draw(whole, frame, how);
        const auto drawn = screen.draw(kept, frame, how);
        OA_CHECK(drawn == expected);
        return drawn;
    };

    // The battle shows through the field's clear samples and not past it.
    at(frame, 2, 3) = white;
    auto drawn = same_as_whole();
    OA_CHECK(drawn[0] == 0xff);
    OA_CHECK(drawn[3 * width + 2] == 0xffffff);
    OA_CHECK(drawn[width - 1] == 0);

    // A frame that changed nowhere, then in two runs of rows, the last one too.
    same_as_whole();
    at(frame, 2, 3) = 0;
    at(frame, 5, 7) = red;
    at(frame, width - 1, height - 1) = white;
    drawn = same_as_whole();
    OA_CHECK(drawn[3 * width + 2] == 0xff);
    OA_CHECK(drawn[width * height - 1] == 0xffffff);

    // A picture that fades lies over the card and leaves with its last frame.
    app::CardFade fade{};
    fade.x = 1;
    fade.y = 1;
    fade.width = fade.height = 2;
    fade.samples.assign(4, white);
    how.fades.push_back(fade);
    drawn = same_as_whole();
    OA_CHECK(drawn[width + 1] != 0xff);
    how.fades.clear();
    drawn = same_as_whole();
    OA_CHECK(drawn[width + 1] == 0xff);

    // A smaller battlefield covers what it showed before.
    how.card_width = field_width - 4;
    drawn = same_as_whole();
    OA_CHECK(drawn[field_width - 1] == 0);
    return oa::test::check_exit_status();
}
