// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle card's way with a turned picture that stays on the graphics
// card: it is drawn from there with nothing read back, it is right again
// after the size or the renderer changes, and where the renderer cannot draw
// it, it is read back once and says why.
//
// SDL's software renderer stands for the window's, and textures made on it
// for the pictures of the turned view.

#include "match_card.hpp"

#include "oa/app/shell/live_picture.hpp"
#include "oa/test/check.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace {

using oa::kingdoms::app::BattleCard;
using oa::kingdoms::app::CardResult;
using oa::kingdoms::app::CardStop;
using oa::kingdoms::app::CardView;

constexpr uint32_t opaque = 0xff000000U;

struct Release {
    void operator()(SDL_Surface* surface) const noexcept { SDL_DestroySurface(surface); }

    void operator()(SDL_Renderer* renderer) const noexcept { SDL_DestroyRenderer(renderer); }

    void operator()(SDL_Texture* texture) const noexcept { SDL_DestroyTexture(texture); }
};

/// A renderer over memory.
struct Canvas {
    std::unique_ptr<SDL_Surface, Release> surface{
        SDL_CreateSurface(64, 64, SDL_PIXELFORMAT_ARGB8888)
    };
    std::unique_ptr<SDL_Renderer, Release> renderer{SDL_CreateSoftwareRenderer(surface.get())};
};

/// Stands for the turned view, whose last picture stays on the card.
struct TurnedView {
    int width{};
    int height{};
    std::vector<uint32_t> picture{};
    std::string refusal{};    ///< why no renderer can draw it; empty when one can
    std::string lost{};       ///< why it cannot be read back; empty when it can
    SDL_Renderer* asked_by{}; ///< the renderer that asked for it last
    int reads{};              ///< how often it was read back
    std::unique_ptr<SDL_Texture, Release> texture{};
    oa::app::LivePictureHooks table{};

    TurnedView() {
        table.context = this;
        table.texture = [](void* context, SDL_Renderer* renderer, std::string& error) {
            auto& self = *static_cast<TurnedView*>(context);
            self.asked_by = renderer;
            if (!self.refusal.empty()) {
                error = self.refusal;
                return static_cast<SDL_Texture*>(nullptr);
            }
            self.texture.reset(SDL_CreateTexture(
                renderer,
                SDL_PIXELFORMAT_ARGB8888,
                SDL_TEXTUREACCESS_STATIC,
                self.width,
                self.height
            ));
            OA_CHECK(
                SDL_UpdateTexture(self.texture.get(), nullptr, self.picture.data(), self.width * 4)
            );
            return self.texture.get();
        };
        table.read_back = [](void* context, std::span<uint32_t> pixels, std::string& error) {
            auto& self = *static_cast<TurnedView*>(context);
            ++self.reads;
            if (!self.lost.empty()) {
                error = self.lost;
                return false;
            }
            OA_CHECK(pixels.size() == self.picture.size());
            std::ranges::copy(self.picture, pixels.begin());
            return true;
        };
    }

    /// Draws another picture, no two of whose pixels are alike.
    void draw(int across, int down, uint32_t seed) {
        width = across;
        height = down;
        picture.resize(static_cast<std::size_t>(across) * static_cast<std::size_t>(down));
        for (std::size_t at = 0; at < picture.size(); ++at)
            picture[at] = opaque | (static_cast<uint32_t>(at) * 2654435U + seed) % 0xffffffU;
    }
};

/// The panels' share of the frame, right of and under the battlefield.
constexpr int panel_width = 7;
constexpr int panel_height = 5;

/// Asks for the picture the turned view left on the card.
CardView asked_for(const TurnedView& turned) {
    CardView view{};
    view.match = 1;
    view.width = turned.width + panel_width;
    view.height = turned.height + panel_height;
    view.view_width = turned.width;
    view.view_height = turned.height;
    view.kept = &turned.table;
    view.drawn_supersample = 2;
    return view;
}

/// Tells whether the battle's picture is the turned one, black beside it.
bool shows(BattleCard& card, const TurnedView& turned) {
    const auto across = static_cast<std::size_t>(turned.width + panel_width);
    const auto down = static_cast<std::size_t>(turned.height + panel_height);
    std::vector<uint32_t> expected(across * down, opaque);
    for (std::size_t row = 0; row < static_cast<std::size_t>(turned.height); ++row)
        std::copy_n(
            turned.picture.begin() +
                static_cast<std::ptrdiff_t>(row * static_cast<std::size_t>(turned.width)),
            turned.width,
            expected.begin() + static_cast<std::ptrdiff_t>(row * across)
        );
    std::vector<uint32_t> read(expected.size());
    return card.read_back(read).empty() && read == expected;
}

/// A picture on the card is drawn from there, at each size it comes in.
void drawn_from_the_card() {
    Canvas canvas;
    TurnedView turned;
    BattleCard card;
    OA_CHECK(card.open(canvas.renderer.get(), 0, true, {}).stop == CardStop::none);
    turned.draw(40, 24, 11);
    for (const uint32_t seed : {11U, 977U}) {
        turned.draw(40, 24, seed);
        const auto result = card.draw(asked_for(turned));
        OA_CHECK(result.stop == CardStop::none && result.read_back.empty());
        OA_CHECK(shows(card, turned));
    }
    OA_CHECK(card.counts().supersample == 2);
    // The window grew, then shrank.
    for (const int across : {72, 19}) {
        turned.draw(across, across / 2, 5);
        OA_CHECK(card.draw(asked_for(turned)).stop == CardStop::none);
        OA_CHECK(shows(card, turned));
    }
    OA_CHECK(turned.reads == 0);
}

/// The window's renderer is made again, as at each turn and after a lost
/// device: the card holds no picture until it draws one on the new renderer.
void another_renderer() {
    Canvas first;
    Canvas second;
    TurnedView turned;
    BattleCard card;
    turned.draw(33, 21, 3);
    OA_CHECK(card.open(first.renderer.get(), 0, true, {}).stop == CardStop::none);
    OA_CHECK(card.draw(asked_for(turned)).stop == CardStop::none);
    OA_CHECK(turned.asked_by == first.renderer.get());
    card.close();
    turned.texture.reset();
    first.renderer.reset();
    OA_CHECK(card.picture() == nullptr);
    OA_CHECK(card.open(second.renderer.get(), 0, true, {}).stop == CardStop::none);
    OA_CHECK(card.picture() == nullptr);
    OA_CHECK(card.draw(asked_for(turned)).stop == CardStop::none);
    OA_CHECK(turned.asked_by == second.renderer.get());
    OA_CHECK(shows(card, turned));
    OA_CHECK(turned.reads == 0);
}

/// Where the renderer cannot draw the card's picture it is read back once,
/// and the reason reaches the window. A picture that cannot be read either
/// is a failed call, after which one in memory is drawn as ever.
void read_back_where_it_must_be() {
    Canvas canvas;
    TurnedView turned;
    BattleCard card;
    turned.draw(28, 30, 71);
    OA_CHECK(card.open(canvas.renderer.get(), 0, true, {}).stop == CardStop::none);
    turned.refusal = "another device";
    auto result = card.draw(asked_for(turned));
    OA_CHECK(result.stop == CardStop::none && result.read_back == "another device");
    OA_CHECK(turned.reads == 1);
    OA_CHECK(shows(card, turned));

    turned.lost = "the device is gone";
    result = card.draw(asked_for(turned));
    OA_CHECK(result.stop == CardStop::call && result.reason == "the device is gone");
    OA_CHECK(card.picture() == nullptr);

    auto in_memory = asked_for(turned);
    in_memory.kept = nullptr;
    in_memory.drawn = turned.picture;
    result = card.draw(in_memory);
    OA_CHECK(result.stop == CardStop::none && result.read_back.empty());
    OA_CHECK(turned.reads == 2);
    OA_CHECK(shows(card, turned));
}

} // namespace

int main() {
    drawn_from_the_card();
    another_renderer();
    read_back_where_it_must_be();
    return oa::test::check_exit_status();
}
