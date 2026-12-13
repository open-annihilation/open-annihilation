// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms window, through the shell's renderer host.

#include "window.hpp"

#include "oa/app/shell/render_host.hpp"
#include "oa/app/shell/render_policy.hpp"
#include "oa/app/shell/scaled_world.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/platform/machine.hpp"
#include "oa/platform/render_probe.hpp"
#include "oa/ui/engine_settings.hpp"

#include <SDL3/SDL.h>

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>

namespace oa::kingdoms::app {
namespace {

namespace policy = oa::app::render_policy;
namespace output = oa::kingdoms::present::output;

/// The SDL format of a layer's texture. The frame's colours fill 32-bit
/// words or 5-6-5 samples; a three-byte layer, which the host gives only the
/// other game's front end, takes the 32-bit words too.
[[nodiscard]] SDL_PixelFormat texture_format(policy::LayerFormat format) noexcept {
    switch (format) {
    case policy::LayerFormat::rgb565:
        return SDL_PIXELFORMAT_RGB565;
    case policy::LayerFormat::argb8888:
        return SDL_PIXELFORMAT_ARGB8888;
    case policy::LayerFormat::rgb24:
    case policy::LayerFormat::xrgb8888:
        break;
    }
    return SDL_PIXELFORMAT_XRGB8888;
}

/// Reads back what the renderer drew over the whole window and writes it as
/// a binary PPM.
void write_read_back(SDL_Renderer* renderer, const std::filesystem::path& path) {
    // The whole window, in its own pixels: the logical presentation is set
    // aside for the read, and the next present sets it again.
    if (!SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED))
        throw std::runtime_error(std::string("SDL logical presentation: ") + SDL_GetError());
    SDL_Surface* drawn = SDL_RenderReadPixels(renderer, nullptr);
    if (drawn == nullptr)
        throw std::runtime_error(std::string("SDL_RenderReadPixels: ") + SDL_GetError());
    SDL_Surface* words = SDL_ConvertSurface(drawn, SDL_PIXELFORMAT_XRGB8888);
    SDL_DestroySurface(drawn);
    if (words == nullptr)
        throw std::runtime_error(std::string("SDL_ConvertSurface: ") + SDL_GetError());
    const bool written = output::write_picture(
        path,
        words->w,
        words->h,
        static_cast<const uint8_t*>(words->pixels),
        static_cast<std::size_t>(words->pitch)
    );
    SDL_DestroySurface(words);
    if (!written)
        throw std::runtime_error("The snapshot could not be written.");
}

} // namespace

struct Window::Parts {
    SDL_Window* window{};
    oa::app::RendererHost host{};
    oa::app::TiledTexture texture{};
    bool video{};
    bool uploaded{};
    /// Whether the renderer's pixel-art scale mode works, once probed.
    std::optional<bool> pixelart{};
    /// The Menu scaling setting's default: the start reads no settings.
    oa::ui::engine_settings::MenuScaling scaling{
        oa::ui::engine_settings::EngineSettings{}.menu_scaling
    };

    /// Whether the pixel-art scale mode works, probed once on a renderer
    /// that is not SDL's software renderer.
    bool pixelart_works();

    /// Makes the renderer again after a lost device, with a new texture.
    void remake();
};

Window::Window() : parts_(std::make_unique<Parts>()) {
}

Window::~Window() {
    close();
}

void Window::open(const char* title, int32_t width, int32_t height) {
    Parts& parts = *parts_;
    if (!SDL_Init(SDL_INIT_VIDEO))
        throw std::runtime_error(std::string("SDL_Init: ") + SDL_GetError());
    parts.video = true;
    parts.window = SDL_CreateWindow(title, width, height, 0);
    if (parts.window == nullptr)
        throw std::runtime_error(std::string("SDL_CreateWindow: ") + SDL_GetError());
    parts.host.create(parts.window);
}

bool Window::pump(uint32_t wait_ms) {
    bool open = true;
    SDL_Event event{};
    bool waiting = SDL_WaitEventTimeout(&event, static_cast<Sint32>(wait_ms));
    while (waiting) {
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            open = false;
        else if (parts_->host.take_event(event))
            parts_->remake();
        waiting = SDL_PollEvent(&event);
    }
    return open;
}

void Window::Parts::remake() {
    // The texture goes before the renderer is made again; the next present
    // makes it again and fills it.
    texture.reset();
    host.service();
    pixelart.reset();
}

bool Window::Parts::pixelart_works() {
    if (pixelart)
        return *pixelart;
    SDL_Renderer* renderer = host.renderer();
    const char* name = renderer != nullptr ? SDL_GetRendererName(renderer) : nullptr;
    // The probe draws into a render target of its own: not on SDL's software
    // renderer, and not on Windows before Vista, whose drivers the other
    // game keeps to the plainest draws too.
    const bool software =
        name == nullptr || std::string_view(name) == oa::platform::render_probe::software_renderer;
    pixelart = !software && !oa::platform::running_on_windows_before_vista() &&
               oa::app::probe_pixelart(renderer, nullptr);
    return *pixelart;
}

void Window::present(
    const oa::kingdoms::present::surface::Frame& frame,
    bool changed,
    const std::filesystem::path* snapshot
) {
    Parts& parts = *parts_;
    SDL_Renderer* renderer = parts.host.renderer();
    const int width = frame.width();
    const int height = frame.height();
    const SDL_PixelFormat format = texture_format(parts.host.opaque_format());
    if (parts.texture.ensure(
            renderer, format, width, height, parts.host.texture_limit(), SDL_BLENDMODE_NONE
        ))
        parts.uploaded = false;
    if (changed || !parts.uploaded) {
        parts.texture.upload([&](const SDL_Rect& part, uint8_t* pixels, int pitch) {
            if (format == SDL_PIXELFORMAT_RGB565)
                output::convert_rgb565(
                    frame, part.x, part.y, part.w, part.h, pixels, static_cast<std::size_t>(pitch)
                );
            else
                output::convert_xrgb(
                    frame, part.x, part.y, part.w, part.h, pixels, static_cast<std::size_t>(pitch)
                );
        });
        parts.uploaded = true;
    }

    if (!oa::app::set_frame_presentation(renderer, parts.scaling, width, height))
        oa::app::throw_present_error("SDL logical presentation");
    // The filter is found from the presentation's scale before the frame
    // begins: the first look at the pixel-art mode draws into a target of
    // its own.
    SDL_ScaleMode scale_mode = SDL_SCALEMODE_NEAREST;
    SDL_FRect placed{};
    if (SDL_GetRenderLogicalPresentationRect(renderer, &placed) && placed.w > 0.0F) {
        const double scale = static_cast<double>(placed.w) / static_cast<double>(width);
        const bool pixelart =
            policy::frame_wants_pixelart(parts.scaling, scale) && parts.pixelart_works();
        scale_mode = oa::app::direct_scale_mode(
            policy::frame_filter(parts.scaling, nullptr, pixelart, scale)
        );
    }
    // The bars beside the frame are black.
    if (!SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255) || !SDL_RenderClear(renderer))
        oa::app::throw_present_error("SDL render");
    oa::app::draw_frame(renderer, parts.texture, scale_mode);
    if (snapshot != nullptr)
        write_read_back(renderer, *snapshot);
    if (!SDL_RenderPresent(renderer))
        oa::app::throw_present_error("SDL_RenderPresent");
}

void Window::close() noexcept {
    Parts& parts = *parts_;
    parts.texture.reset();
    parts.host.close();
    if (parts.window != nullptr) {
        SDL_DestroyWindow(parts.window);
        parts.window = nullptr;
    }
    if (parts.video) {
        SDL_Quit();
        parts.video = false;
    }
}

} // namespace oa::kingdoms::app
