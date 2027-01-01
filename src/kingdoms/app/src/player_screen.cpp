// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A player's frames drawn on the graphics device with no window.

#include "player_screen.hpp"

#include "over_card.hpp"

#include "oa/app/shell/render_host.hpp"
#include "oa/app/shell/scaled_world.hpp"
#include "oa/base/fnv1a.hpp"
#include "oa/kingdoms/present/surface.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <utility>

namespace oa::kingdoms::app {
namespace {

struct Release {
    void operator()(SDL_Texture* texture) const noexcept { SDL_DestroyTexture(texture); }

    void operator()(SDL_Surface* surface) const noexcept { SDL_DestroySurface(surface); }
};

class DeviceScreen final : public PlayerScreen {
  public:

    DeviceScreen() = default;

    ~DeviceScreen() override {
        card_.close();
        over_.reset();
        whole_.reset();
        shown_.reset();
        idle_.reset();
        host_.close();
        if (video_)
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }

    bool open(std::string& error) {
        // A run with no window takes no place among the system's applications.
        std::ignore = SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
        video_ = SDL_InitSubSystem(SDL_INIT_VIDEO);
        if (!video_) {
            error = std::string("SDL's video did not start: ") + SDL_GetError();
            return false;
        }
        if (!host_.create_windowless(error))
            return false;
        // Nothing is shown, so nothing is remembered of this card.
        host_.tier_inputs().virtual_video_driver = true;
        const auto opened = card_.open(host_.renderer(), host_.texture_limit(), false, {});
        error = opened.reason;
        if (opened.stop != CardStop::none)
            return false;
        idle_.reset(SDL_CreateTexture(
            host_.renderer(), SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET, 1, 1
        ));
        if (idle_ && SDL_SetRenderTarget(host_.renderer(), idle_.get()))
            return true;
        error = std::string("the screen's resting picture: ") + SDL_GetError();
        return false;
    }

    CardPort card() override {
        CardPort port{};
        port.context = this;
        port.ready = [](void*) { return true; };
        port.follow = [](void* context, bool on_card) {
            static_cast<DeviceScreen*>(context)->on_card_ = on_card;
        };
        port.draw = [](void* context, const CardView& view, CardCounts& counts) {
            auto& own = static_cast<DeviceScreen*>(context)->card_;
            auto result = own.draw(view);
            counts = own.counts();
            return result;
        };
        port.read_back = [](void* context, std::span<uint32_t> pixels) {
            return static_cast<DeviceScreen*>(context)->card_.read_back(pixels).empty();
        };
        // Where the window presents through another renderer, the live
        // picture has a device of its own and is read back from it.
        port.host = [](void* context) {
            auto& own = *static_cast<DeviceScreen*>(context);
            return own.on_card_ ? &own.host_ : nullptr;
        };
        port.name = "graphics device";
        port.drop_models = [](void* context) {
            static_cast<DeviceScreen*>(context)->card_.drop_model_frames();
        };
        return port;
    }

    void present(const present::surface::Frame& frame, const BattleShown& battle) override {
        SDL_Renderer* renderer = host_.renderer();
        if (!shown_ || shown_->w != frame.width() || shown_->h != frame.height())
            shown_.reset(SDL_CreateTexture(
                renderer,
                SDL_PIXELFORMAT_XRGB8888,
                SDL_TEXTUREACCESS_TARGET,
                frame.width(),
                frame.height()
            ));
        if (!shown_ || !SDL_SetRenderTarget(renderer, shown_.get()) ||
            !SDL_SetRenderDrawColor(renderer, 0, 0, 0, SDL_ALPHA_OPAQUE) ||
            !SDL_RenderClear(renderer))
            oa::app::throw_present_error("the screen's picture");
        if (battle.card_width > 0) {
            draw_over_card(
                {renderer, card_.picture(), &over_, host_.texture_limit()},
                frame,
                battle,
                SDL_SCALEMODE_NEAREST
            );
        } else {
            std::ignore = whole_.ensure(
                renderer,
                SDL_PIXELFORMAT_XRGB8888,
                frame.width(),
                frame.height(),
                host_.texture_limit(),
                SDL_BLENDMODE_NONE
            );
            whole_.upload([&](const SDL_Rect& part, uint8_t* pixels, int pitch) {
                fill_frame_part(frame, SDL_PIXELFORMAT_XRGB8888, part, pixels, pitch);
            });
            oa::app::draw_frame(renderer, whole_, SDL_SCALEMODE_NEAREST);
        }
        if (!SDL_SetRenderTarget(renderer, nullptr) || !SDL_RenderPresent(renderer))
            oa::app::throw_present_error("SDL_RenderPresent");
        rest();
    }

    void finish() override { oa::app::wait_for_card(host_.card_device()); }

    uint64_t digest() override {
        SDL_Renderer* renderer = host_.renderer();
        if (!shown_ || !SDL_SetRenderTarget(renderer, shown_.get()))
            oa::app::throw_present_error("the screen's picture");
        const std::unique_ptr<SDL_Surface, Release> read{SDL_RenderReadPixels(renderer, nullptr)};
        rest();
        if (!read)
            oa::app::throw_present_error("SDL_RenderReadPixels");
        const std::unique_ptr<SDL_Surface, Release> words{
            SDL_ConvertSurface(read.get(), SDL_PIXELFORMAT_XRGB8888)
        };
        if (!words)
            oa::app::throw_present_error("SDL_ConvertSurface");
        constexpr int channels = 3;
        uint64_t number = oa::base::fnv1a::basis64;
        for (int y = 0; y < words->h; ++y) {
            const auto* row = static_cast<const uint8_t*>(words->pixels) +
                              static_cast<std::ptrdiff_t>(y) * words->pitch;
            for (int x = 0; x < words->w; ++x)
                for (int channel = 0; channel < channels; ++channel)
                    number = oa::base::fnv1a::fold64(
                        number, row[static_cast<std::ptrdiff_t>(x) * 4 + channel]
                    );
        }
        return number;
    }

  private:

    /// Leaves the renderer on a picture. With no window it has nothing else to
    /// draw on, and the card fills its pages between frames.
    void rest() {
        if (!SDL_SetRenderTarget(host_.renderer(), idle_.get()))
            oa::app::throw_present_error("the screen's resting picture");
    }

    bool video_{};
    bool on_card_{}; ///< the window would present through the card
    oa::app::RendererHost host_{};
    BattleCard card_{};
    OverCard over_{};
    oa::app::TiledTexture whole_{};
    std::unique_ptr<SDL_Texture, Release> shown_{};
    std::unique_ptr<SDL_Texture, Release> idle_{};
};

} // namespace

std::unique_ptr<PlayerScreen> open_player_screen(std::string& error) {
    auto screen = std::make_unique<DeviceScreen>();
    if (!screen->open(error))
        return nullptr;
    return screen;
}

} // namespace oa::kingdoms::app
