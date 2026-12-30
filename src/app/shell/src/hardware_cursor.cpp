// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/hardware_cursor.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <iostream>

namespace oa::app {

HardwareCursorCache::~HardwareCursorCache() {
    clear();
}

bool HardwareCursorCache::holds(uint64_t identity) const noexcept {
    return made_.contains(identity);
}

SDL_Cursor* HardwareCursorCache::kept(uint64_t identity) const noexcept {
    const auto found = made_.find(identity);
    return found == made_.end() ? nullptr : found->second;
}

void HardwareCursorCache::keep(uint64_t identity, SDL_Cursor* cursor) {
    made_.emplace(identity, cursor);
}

void HardwareCursorCache::clear() noexcept {
    // SDL restores its default cursor when the active cursor is freed, and
    // ignores a cursor its mouse no longer lists.
    for (const auto& [identity, cursor] : made_)
        SDL_DestroyCursor(cursor);
    made_.clear();
}

bool set_hardware_cursor(
    HardwareCursorCache& cache, uint64_t identity, const HardwareCursorPicture* picture
) {
    if (picture == nullptr) {
        SDL_HideCursor();
        return false;
    }
    bool made = false;
    SDL_Cursor* cursor = cache.kept(identity);
    if (cursor == nullptr) {
        if (picture->width <= 0 || picture->height <= 0 ||
            picture->argb.size() < static_cast<std::size_t>(picture->width) *
                                       static_cast<std::size_t>(picture->height))
            return false;
        // SDL copies the pixels into the cursor; the surface only lends them.
        SDL_Surface* surface = SDL_CreateSurfaceFrom(
            picture->width,
            picture->height,
            SDL_PIXELFORMAT_ARGB8888,
            const_cast<uint32_t*>(picture->argb.data()),
            picture->width * static_cast<int>(sizeof(uint32_t))
        );
        if (surface == nullptr)
            return false;
        cursor = SDL_CreateColorCursor(surface, picture->hot_x, picture->hot_y);
        SDL_DestroySurface(surface);
        if (cursor == nullptr)
            return false;
        cache.keep(identity, cursor);
        made = true;
    }
    if (SDL_GetCursor() != cursor) {
        if (!SDL_SetCursor(cursor))
            return false;
        std::cout << "SDL cursor set: picture " << identity << (made ? ", made" : ", kept") << '\n'
                  << std::flush;
    }
    return SDL_ShowCursor();
}

} // namespace oa::app
