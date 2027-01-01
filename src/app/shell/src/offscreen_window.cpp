// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A bench with no window on the screen (offscreen_window.hpp).
#include "oa/app/shell/offscreen_window.hpp"

#include <SDL3/SDL.h>

#include <tuple>

namespace oa::app {
namespace {

/// Whether the process's windows stay off the screen.
bool offscreen{};

} // namespace

void keep_windows_offscreen() {
    offscreen = true;
    // No place in the Dock, and the program in front stays there.
    std::ignore = SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
}

bool windows_offscreen() noexcept {
    return offscreen;
}

bool finish_window_frame(SDL_Renderer* renderer) {
    if (!offscreen)
        return SDL_RenderPresent(renderer);
    // The middle of the frame: a letterboxed one does not reach the corner.
    SDL_FRect placed{};
    if (!SDL_GetRenderLogicalPresentationRect(renderer, &placed))
        return false;
    const SDL_Rect pixel{
        static_cast<int>(placed.x + placed.w / 2), static_cast<int>(placed.y + placed.h / 2), 1, 1
    };
    SDL_Surface* const read = SDL_RenderReadPixels(renderer, &pixel);
    if (read == nullptr)
        return false;
    SDL_DestroySurface(read);
    // SDL frees what a frame used only when it finds the frame done as it
    // sends another. Frames that are each waited for share one mark of being
    // done, which the newest keeps busy, so none would ever be freed. The
    // card has no work left here: nothing more is waited for.
    auto* const device = static_cast<SDL_GPUDevice*>(SDL_GetPointerProperty(
        SDL_GetRendererProperties(renderer), SDL_PROP_RENDERER_GPU_DEVICE_POINTER, nullptr
    ));
    return device == nullptr || SDL_WaitForGPUIdle(device);
}

} // namespace oa::app
