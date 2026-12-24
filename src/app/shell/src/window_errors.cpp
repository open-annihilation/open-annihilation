// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// X11 errors about a window that is gone (window_errors.hpp).

#include "oa/app/shell/window_errors.hpp"

#include <SDL3/SDL.h>

#if defined(SDL_PLATFORM_LINUX) || defined(SDL_PLATFORM_UNIX)
#include <iostream>
#endif

namespace oa::app {

#if defined(SDL_PLATFORM_LINUX) || defined(SDL_PLATFORM_UNIX)

namespace {

// The X library's own declarations, as its binary interface fixes them. SDL
// loads that library as the game runs, so a build needs none of its headers.
struct XDisplay;

struct XError {
    int type{};
    XDisplay* display{};
    unsigned long resource{};
    unsigned long serial{};
    unsigned char error_code{};
    unsigned char request_code{};
    unsigned char minor_code{};
};

using XErrorHandler = int (*)(XDisplay*, XError*);
using SetXErrorHandler = XErrorHandler (*)(XErrorHandler);

constexpr const char* kXLibrary = "libX11.so.6";
// The two errors X answers with when a request names a window that is gone:
// the second is for a request that takes a window or a pixmap.
constexpr unsigned char kBadWindow = 3;
constexpr unsigned char kBadDrawable = 9;

XErrorHandler previous_handler = nullptr;

int log_gone_window(XDisplay* display, XError* error) {
    if (error->error_code != kBadWindow && error->error_code != kBadDrawable)
        return previous_handler != nullptr ? previous_handler(display, error) : 0;
    std::cerr << "open-annihilation: X11 request " << static_cast<int>(error->request_code)
              << " named a window that is gone (" << error->resource << "); the game goes on\n";
    return 0;
}

} // namespace

bool survive_gone_windows(std::string_view video_driver) {
    static bool in_place = false;
    if (in_place || video_driver != "x11")
        return in_place;
    // The library stays loaded, so SDL finds the same one, with the handler in
    // it, each time its video starts again.
    SDL_SharedObject* const library = SDL_LoadObject(kXLibrary);
    if (library == nullptr)
        return false;
    const auto set_handler =
        reinterpret_cast<SetXErrorHandler>(SDL_LoadFunction(library, "XSetErrorHandler"));
    if (set_handler == nullptr) {
        SDL_UnloadObject(library);
        return false;
    }
    previous_handler = set_handler(&log_gone_window);
    in_place = true;
    return true;
}

#else

bool survive_gone_windows(std::string_view) {
    return false;
}

#endif

} // namespace oa::app
