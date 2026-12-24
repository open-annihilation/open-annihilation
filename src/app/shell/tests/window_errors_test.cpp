// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The X library's error handler: what it does with an error about a window or
// a drawable that is gone, and with any other. Where there is a display, the
// errors are the server's own too: a second window plays the window manager's
// frame and is destroyed before the test asks where it stands, as SDL asks
// when the game's window closes. The handler of the test stands where the X
// library's own would end the program. It is skipped without the X library.
#include "oa/app/shell/window_errors.hpp"

#include "oa/test/check.hpp"

#include <SDL3/SDL.h>

#include <cstdio>

namespace {

constexpr int kSkipped = 77;

struct Display;

// The X library's record of an error, as its binary interface fixes it.
struct ErrorEvent {
    int type{};
    Display* display{};
    unsigned long resource{};
    unsigned long serial{};
    unsigned char error_code{};
    unsigned char request_code{};
    unsigned char minor_code{};
};

constexpr unsigned char kBadWindow = 3;
constexpr unsigned char kBadPixmap = 4;
constexpr unsigned char kBadDrawable = 9;

using Handler = int (*)(Display*, ErrorEvent*);

int others = 0;

int count_other(Display*, ErrorEvent*) {
    ++others;
    return 0;
}

template <typename Function>
Function* find(SDL_SharedObject* library, const char* name) {
    return reinterpret_cast<Function*>(SDL_LoadFunction(library, name));
}

void test_answers(Handler handler) {
    ErrorEvent error{};
    for (const unsigned char gone : {kBadWindow, kBadDrawable}) {
        error.error_code = gone;
        OA_CHECK(handler(nullptr, &error) == 0);
        OA_CHECK(others == 0);
    }
    error.error_code = kBadPixmap;
    handler(nullptr, &error);
    OA_CHECK(others == 1);
    others = 0;
}

void test_display(SDL_SharedObject* library, Display* display) {
    auto* const root_of = find<unsigned long(Display*)>(library, "XDefaultRootWindow");
    auto* const create = find<unsigned long(
        Display*,
        unsigned long,
        int,
        int,
        unsigned,
        unsigned,
        unsigned,
        unsigned long,
        unsigned long
    )>(library, "XCreateSimpleWindow");
    auto* const destroy = find<int(Display*, unsigned long)>(library, "XDestroyWindow");
    auto* const translate =
        find<int(Display*, unsigned long, unsigned long, int, int, int*, int*, unsigned long*)>(
            library, "XTranslateCoordinates"
        );
    auto* const free_pixmap = find<int(Display*, unsigned long)>(library, "XFreePixmap");
    auto* const sync = find<int(Display*, int)>(library, "XSync");

    const unsigned long root = root_of(display);
    const unsigned long frame = create(display, root, 0, 0, 64, 48, 0, 0, 0);
    int x = 0;
    int y = 0;
    unsigned long child = 0;
    OA_CHECK(translate(display, frame, root, 5, 6, &x, &y, &child) != 0);
    destroy(display, frame);
    OA_CHECK(translate(display, frame, root, 5, 6, &x, &y, &child) == 0);
    OA_CHECK(others == 0);

    // An error about anything but a window still reaches the other handler.
    free_pixmap(display, frame);
    sync(display, 0);
    OA_CHECK(others == 1);
}

} // namespace

int main() {
    OA_CHECK(!oa::app::survive_gone_windows("wayland"));
    SDL_SharedObject* const library = SDL_LoadObject("libX11.so.6");
    if (library == nullptr) {
        std::fprintf(stderr, "SKIP: no X library\n");
        return kSkipped;
    }
    auto* const set_handler = find<Handler(Handler)>(library, "XSetErrorHandler");
    set_handler(&count_other);
    OA_CHECK(oa::app::survive_gone_windows("x11"));
    const Handler placed = set_handler(&count_other);
    OA_CHECK(placed != &count_other);
    set_handler(placed);
    test_answers(placed);
    // A second window opened in the same run leaves the handler as it is.
    OA_CHECK(oa::app::survive_gone_windows("x11"));

    auto* const open = find<Display*(const char*)>(library, "XOpenDisplay");
    if (Display* const display = open(nullptr); display != nullptr)
        test_display(library, display);
    else
        std::printf("no X display: the server's own errors are left out\n");
    return oa::test::check_exit_status();
}
